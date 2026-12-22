"""Check the real catalogue before compiling and exercise packaging failures."""
from pathlib import Path
import sys
import tempfile

KIT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(KIT))
from verify_locales import verify

catalogue = KIT / 'source/sailfish/data/atlasfish_strings.txt'
selector = KIT / 'source/sailfish/qml/pages/InterfaceLanguagePage.qml'


def check(path):
    return verify(KIT / 'locale-list.json', path, selector, KIT / 'voice-catalogue.json')


_, data = check(catalogue)
original = catalogue.read_text(encoding='utf-8')
with tempfile.TemporaryDirectory() as directory:
    sample = Path(directory) / 'strings.txt'

    def reject(key, code, replacement, reason):
        prefix, heading, rest = original.partition('[' + key + ']')
        line = code + ' = ' + data[key][code]
        assert heading and line in rest.split('[', 1)[0]
        sample.write_text(prefix + heading + rest.replace(line, replacement, 1), encoding='utf-8')
        try:
            check(sample)
        except ValueError as error:
            assert reason in str(error) and key in str(error), error
        else:
            raise AssertionError('Accepted broken catalogue for ' + key)

    reject('cmf_repeat_turn', 'en', '', 'Missing translations')
    reject('cmf_review_turn', 'pt', '', 'Missing translations')
    reject('cmf_review_turn', 'fr', 'fr = %1', 'Placeholder mismatch')
    reject('cmf_swap_endpoints_label', 'de', '', 'Incomplete translations')

print('Locale preflight and rejection checks passed.')
