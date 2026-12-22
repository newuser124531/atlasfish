#!/usr/bin/env python3
"""Compare positions on the phone. Output contains no coordinates or raw logs."""
import json
import math
import os
from pathlib import Path
import re
import select
import shlex
import socket
import stat
import subprocess
import sys
import time

# Only this read-only, fixed command runs as the device administrator.
SNAPSHOTS = """
n=0
while [ "$n" -lt 30 ]; do
  read -r up rest < /proc/uptime
  printf '@snapshot %s %s\\n' "$(date +%s)" "$up" || exit 1
  appsupport-attach /system/bin/dumpsys -t 3 location 2>/dev/null || echo @failed
  n=$((n+1))
  sleep 2
done
"""
HERE = re.compile(r'(?<![\w.])com\.here\.app\.maps(?![\w.])')
POINT = re.compile(r'Location\[(gps|network|passive|fused)\s+([-+\d.]+),\s*([-+\d.]+)\s')
SOURCES = {'Network', 'GeoClue', 'GNSS', 'HERE API', 'beaconDB'}


def elapsed(text):
    m = re.fullmatch(r'\+(?:(\d+)d)?(?:(\d+)h)?(?:(\d+)m)?(?:(\d+)s)?(?:(\d+)ms)?', text)
    if m and any(m.groups()):
        return sum(float(n or 0) * s for n, s in zip(m.groups(), (86400, 3600, 60, 1, .001)))
    return None


def distance(a, b):
    lat1, lon1, lat2, lon2 = map(math.radians, (*a, *b))
    d = math.sin((lat1-lat2)/2)**2 + math.cos(lat1)*math.cos(lat2)*math.sin((lon1-lon2)/2)**2
    return 12742000 * math.asin(math.sqrt(min(1, max(0, d))))


class Trial:
    def __init__(self, now, log):
        self.start = now
        self.log = log
        self.boot = self.when = None
        self.events = set()
        self.samples = {}
        self.last = {}
        self.pairs = {}
        self.snapshots = self.here_points = 0

    def add(self, name, stamp, acc, lat, lon, received):
        if not all(math.isfinite(n) for n in (stamp, acc, lat, lon, received)):
            return
        if not (-90 <= lat <= 90 and -180 <= lon <= 180 and acc > 0 and stamp > 0):
            return
        if self.last.get(name, 0) >= stamp or stamp > received + 1:
            return
        self.last[name] = stamp
        age = received - stamp
        self.log('%+.1fs %s age=%.1fs reported=%.1fm' % (received-self.start, name, age, acc))
        if stamp < self.start or age < 0 or age >= 20:
            return
        self.samples.setdefault(name, []).append((stamp, (lat, lon), acc, received))
        if name.startswith('HERE delivery/'):
            self.here_points += 1

    def atlas(self, text):
        try:
            r = json.loads(text)
            if r['source'] in SOURCES:
                self.add('AtlasFish/'+r['source'], r['stamp']/1000, r['accuracy'], r['lat'], r['lon'], r['received']/1000)
        except (KeyError, ValueError, TypeError, OverflowError):
            return

    def android(self, text):
        m = re.fullmatch(r'@snapshot (\d+) (\d+(?:\.\d+)?)', text)
        if m:
            # Use a single uptime-to-wall-clock offset to avoid rounding each second.
            up = float(m[2])
            if self.boot is None:
                self.boot = time.time() - up
            self.when = self.boot + up
            self.snapshots += 1
            return
        if self.when is None:
            return
        delivery = re.match(r'\s*(\d\d-\d\d \d\d:\d\d:\d\d\.\d{3}):.*?\b(gps|network|fused|passive) provider delivered location\[(\d+)\]', text)
        if delivery and HERE.search(text):
            key = delivery.groups()
            try:
                local = str(time.localtime(self.when).tm_year) + '-' + key[0][:14]
                sent = time.mktime(time.strptime(local, '%Y-%m-%d %H:%M:%S')) + float(key[0][14:])
            except (ValueError, OverflowError):
                return
            if key in self.events or not self.start <= sent <= self.when + 5:
                return
            self.events.add(key)
            kind = 'HERE delivery/'
        elif re.match(r'\s*last location[=:]\s*Location\[', text):
            kind = 'Android snapshot/'
        else:
            return
        # A delivery count cannot be associated with an unrelated last fix.
        p = POINT.search(text)
        tick = re.search(r'\bet=([+][0-9dhms]+)', text)
        acc = re.search(r'\bhAcc=(\d+(?:\.\d+)?)', text)
        if p and tick and acc:
            stamp = elapsed(tick[1])
            try:
                if stamp is not None:
                    self.add(kind+p[1], self.boot+stamp, float(acc[1]), float(p[2]), float(p[3]), self.when)
            except (ValueError, OverflowError):
                pass

    def summary(self):
        self.log('Android snapshots %d, distinct HERE delivery events %d, fresh HERE delivery positions %d' %
                 (self.snapshots, len(self.events), self.here_points))
        if not self.here_points:
            self.log('HERE coordinates unavailable. Android system snapshots cannot establish HERE accuracy.')
        native = sorted(x for k, rows in self.samples.items() if k.startswith('AtlasFish/') for x in rows)
        if not native:
            self.log('No new AtlasFish positions observed in this comparison window.')
        for name, rows in sorted(self.samples.items()):
            good = [x for x in rows if x[2] <= 100]
            self.log('%s new=%d within 100m=%d' % (name, len(rows), len(good)))
            if name.startswith('AtlasFish/') or not native:
                continue
            for stamp, coords, accuracy, received in rows:
                nearest = min(native, key=lambda x: abs(x[0]-stamp))
                delta = abs(nearest[0]-stamp)
                if delta <= 2:
                    self.log('AtlasFish vs %s dt=%.1fs separation=%.1fm radii=%.1f/%.1fm' %
                             (name, delta, distance(coords, nearest[1]), nearest[2], accuracy))
        self.log('Separation measures agreement, not distance from the true position.')


def connect():
    cache = Path.home()/'.cache'
    limit = time.monotonic() + 90
    while time.monotonic() < limit:
        for folder, dirs, files in os.walk(str(cache)):
            if 'fix' not in files or 'atlasfish' not in folder.lower() or not Path(folder).name.startswith('af-'):
                continue
            try:
                meta = os.lstat(folder)
                path = os.path.join(folder, 'fix')
                item = os.lstat(path)
                if (meta.st_uid != os.getuid() or meta.st_mode & 0o077 or
                        item.st_uid != os.getuid() or not stat.S_ISSOCK(item.st_mode)):
                    continue
                client = socket.socket(socket.AF_UNIX)
                client.settimeout(1)
                client.connect(path)
                return client
            except OSError:
                continue
        time.sleep(1)
    raise RuntimeError('No comparison session')


def phone():
    if os.getuid() == 0:
        sys.exit('Run as your regular Sailfish account.')
    os.umask(0o077)
    print('Keep HERE guiding. In AtlasFish tap My position, then Settings → About AtlasFish → Diagnostics → Start comparison.', flush=True)
    with connect() as client:
        print('Connected. Enter the developer password for read-only Android location snapshots.', flush=True)
        path = Path.home()/'Downloads'/time.strftime('atlasfish-compare-%Y%m%d-%H%M%S.txt')
        with path.open('x') as out:
            def log(msg):
                print(msg, file=out, flush=True)
                print(msg, flush=True)
            trial = Trial(time.time(), log)
            proc = subprocess.Popen(['devel-su', '/bin/sh', '-c', SNAPSHOTS], stdout=subprocess.PIPE)
            try:
                sources = {proc.stdout.fileno(): trial.android, client.fileno(): trial.atlas}
                tails = {k: b'' for k in sources}
                end = time.monotonic()+105
                while sources and time.monotonic() < end and proc.poll() is None:
                    for fd in select.select(list(sources), [], [], 1)[0]:
                        data = os.read(fd, 65536)
                        if not data:
                            sources.pop(fd)
                            continue
                        parts = (tails[fd]+data).split(b'\n')
                        tails[fd] = parts.pop()[:65536]
                        for part in parts:
                            sources[fd](part.decode('ascii', 'ignore'))
                if proc.poll() != 0 or trial.snapshots < 30:
                    log('Comparison interrupted or Android snapshots incomplete.')
                trial.summary()
                log('Report saved in Downloads/' + path.name)
            finally:
                proc.stdout.close()
                if proc.poll() is None:
                    proc.terminate()


if __name__ == '__main__':
    if len(sys.argv) == 2 and sys.argv[1] == '--phone':
        try:
            phone()
        except (RuntimeError, OSError):
            sys.exit('Could not complete the local comparison. Check the session and developer mode.')
    else:
        address = sys.argv[1] if len(sys.argv) > 1 else input('Jolla SSH address (defaultuser@IP): ').strip()
        if not re.fullmatch(r'[A-Za-z0-9_]+@[A-Za-z0-9.:-]+', address):
            sys.exit('Enter user@host.')
        code = Path(__file__).read_text()
        sys.exit(subprocess.call(['ssh', '-tt', '-o', 'ConnectTimeout=12', address,
                                  'python3 -IBu -c ' + shlex.quote(code) + ' --phone']))
