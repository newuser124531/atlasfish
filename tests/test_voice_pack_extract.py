"""Exercise the production voice extractor against real layouts and unsafe archives."""
import argparse
import io
from pathlib import Path
import shlex
import subprocess
import tarfile
import tempfile

KIT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--archive', type=Path, help='Also extract a downloaded Portuguese pack')
args = parser.parse_args()
flags = shlex.split(subprocess.check_output(['pkg-config', '--cflags', '--libs', 'libarchive'], text=True))
pack = 'vits-piper-pt_PT-tugao-medium'
model = 'pt_PT-tugao-medium.onnx'

with tempfile.TemporaryDirectory(prefix='atlasfish-voice-extract-') as temporary:
    root = Path(temporary)
    binary = root/'extract'
    subprocess.run(['c++', '-std=c++17', '-Wall', '-Wextra', '-Werror', '-I'+str(KIT/'source'),
                    str(KIT/'tests/voice_pack_extract_fixture.cpp'), '-o', str(binary), *flags], check=True)
    counter = 0

    def extract(entries, expected=None, error=None, wrapped=True):
        global counter
        counter += 1
        archive = root/f'{counter}.tar.bz2'
        target = root/str(counter)
        target.mkdir()
        with tarfile.open(archive, 'w:bz2') as stream:
            for name, content, kind in entries:
                entry = tarfile.TarInfo((pack+'/' if wrapped else '')+name)
                entry.type = kind
                entry.mode = 0o777
                entry.size = len(content) if kind == tarfile.REGTYPE else 0
                if kind in (tarfile.SYMTYPE, tarfile.LNKTYPE): entry.linkname = '../../outside'
                stream.addfile(entry, io.BytesIO(content) if kind == tarfile.REGTYPE else None)
        result = subprocess.run([str(binary), str(archive), str(target), pack, model, 'tokens.txt'],
                                capture_output=True, text=True)
        if error:
            assert result.returncode != 0 and error in result.stderr, result
        else:
            assert result.returncode == 0, result.stderr
            actual = {p.relative_to(target).as_posix(): p.read_bytes() for p in target.rglob('*') if p.is_file()}
            assert actual == expected, actual
            assert all(p.stat().st_mode & 0o777 == 0o600 for p in target.rglob('*') if p.is_file())
        assert not (root/'outside').exists()

    regular = tarfile.REGTYPE
    required = [(model, b'model', regular), ('tokens.txt', b'tokens', regular)]
    variant = 'espeak-ng-data/voices/!v/Mr serious'
    files = {model: b'model', 'tokens.txt': b'tokens', variant: b'voice',
             'espeak-ng-data/pt_dict': b'dictionary', 'notices/MODEL_CARD': b'licence'}
    entries = required+[(variant, b'voice', regular), ('espeak-ng-data/pt_dict', b'dictionary', regular),
                        ('MODEL_CARD', b'licence', regular), ('unused.py', b'ignored', regular)]
    extract(entries, files)
    extract(entries, files, wrapped=False)
    for unsafe in ('../outside', '/outside', 'espeak-ng-data/../../outside',
                   'espeak-ng-data/./bad', 'espeak-ng-data//bad', 'espeak-ng-data/dir\\bad'):
        extract(required+[(unsafe, b'bad', regular)], error='Unsafe archive path', wrapped=False)
    for kind in (tarfile.SYMTYPE, tarfile.LNKTYPE, tarfile.FIFOTYPE):
        extract(required+[(variant, b'', kind)], error='Unexpected')
    extract(required+[(model, b'other', regular)], error='Duplicate archive member')
    extract(required[:1], error='Required voice data missing: tokens.txt')
    extract([(model, b'', regular), required[1]], error='Required voice data missing: '+model)
    extract(required+[('espeak-ng-data/voices/!v/unexpected name', b'bad', regular)],
            error='Unsafe selected filename')
    if args.archive:
        target = root/'downloaded'
        target.mkdir()
        subprocess.run([str(binary), str(args.archive.resolve()), str(target), pack, model, 'tokens.txt'], check=True)
        assert (target/variant).is_file()
        assert (target/'notices/MODEL_CARD').is_file()
        print('Publisher Portuguese archive: PASS')

print('Voice extraction: upstream spaced filename, wrapped/flat layouts, notices, permissions, links, '
      'traversal, duplicate and missing data: PASS')
