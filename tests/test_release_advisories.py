"""Publication needs complete advisory evidence for the exact linked pins."""
from copy import deepcopy
from pathlib import Path
import runpy

verify = runpy.run_path(str(Path(__file__).resolve().parents[1] / 'ci/verify-rpm-artifact.py'))
linked = {'components': [{'commit': c} for c in 'abc'], 'nested_gitlinks': [{'commit': 'd'}]}
clean = deepcopy(linked)
for rows in clean.values():
    for row in rows:
        row['returned_advisories'] = []
check = verify['check_advisories']
check(linked, clean)
for group in clean:
    for failure in ('missing', 'wrong revision', 'missing result', 'reported advisory'):
        changed = deepcopy(clean)
        rows = changed[group]
        if failure == 'missing':
            rows.pop()
        elif failure == 'wrong revision':
            rows[0]['commit'] = 'unrelated'
        elif failure == 'missing result':
            del rows[0]['returned_advisories']
        else:
            rows[0]['returned_advisories'] = ['TEST-1']
        try:
            check(linked, changed)
        except (KeyError, ValueError):
            continue
        raise AssertionError((group, failure))
print('Advisory coverage, revision matching and release refusal checks passed.')
