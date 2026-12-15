"""Exercise the bundled map series and reject mixed map resources and core builds."""
from pathlib import Path
import shutil
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from map_resources import KIT, install, load_lock, verify_installed


def expect_rejected(operation, message):
    try:
        operation()
    except ValueError as error:
        assert message in str(error), error
    else:
        raise AssertionError('Accepted an invalid map bundle')


lock = load_lock()
with tempfile.TemporaryDirectory(prefix='atlasfish-map-data-') as temporary:
    source = Path(temporary)
    header = source/'private.h'
    header.write_text('#define MAP_SERIES "2026.06.28"\n')
    expect_rejected(lambda: install(source, lock), 'different series')
    assert not (source/'data').exists()

    shutil.copyfile(KIT/'source/private.h', header)
    data = source/'data'
    data.mkdir()
    old = source/'old-types.txt'
    old.write_text('legacy types\n')
    tables = data/'types.txt'
    tables.symlink_to(old)
    install(source, lock)
    verify_installed(data, lock)
    assert not tables.is_symlink() and old.read_text() == 'legacy types\n'

    tables.write_bytes(old.read_bytes())
    expect_rejected(lambda: verify_installed(data, lock), 'types.txt')
    install(source, lock)
    verify_installed(data, lock)

print('Matching map data, symlink replacement and staged resource checks: PASS')
