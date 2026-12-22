"""Simulate app and Android events without any access to a phone."""
import runpy
import time
from pathlib import Path

module = runpy.run_path(str(Path(__file__).resolve().parents[1] / 'compare-indoor.py'))
out = []
now = int(time.time())
trial = module['Trial'](now-5, out.append)
trial.android('@snapshot %d 300' % now)
trial.boot = now-300
trial.when = now
trial.atlas('{"stamp":%d,"received":%d,"accuracy":24,"lat":51.123456,"lon":-0.123456,"source":"GNSS"}'
            % ((now-1)*1000,now*1000))
event = time.strftime('%m-%d %H:%M:%S', time.localtime(now))+'.000: gps provider delivered location[1] to com.here.app.maps'
location = 'Location[gps 51.123456,-0.123456 hAcc=18 et=+4m59s]'
trial.android(event)
trial.android(event)
trial.android('last location= '+location)
trial.android('last location= '+location)
trial.summary()
assert len(trial.events) == 1 and not trial.here_points
assert any('HERE coordinates unavailable' in x for x in out)
assert any('Android snapshot/gps dt=0.0s separation=0.0m' in x for x in out)
trial.android(event.replace('gps provider', 'passive provider')+' '+location)
assert trial.here_points == 1
assert all('123456' not in x for x in out)
print('Comparison protocol, delivery attribution, deduplication and coordinate redaction passed.')
