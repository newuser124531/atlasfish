# Release evidence

The source kit creates local reports alongside the RPM and binds the final
package checks to its SHA-256. These reports support maintenance and release
review; they are separate from the assets uploaded to the release channel.

## Reports

| File | Purpose |
|---|---|
| `source-privacy.json` | Scan of checksum-verified managed source |
| `payload-privacy.json` | Scan of staged application files |
| `final-rpm-privacy.json` | Final cpio entries, payload findings, permissions, nested archive candidates, and RPM checksum |
| `source-inventory.json` | Tracked files, recursive pins, modifications, untracked names, and licence candidates |
| `dependency-evidence.json` | SDK package inventory, ELF dependencies, and RPM requirements |
| `dependency-security.json` | Actual linked archives, compiler coverage, API smoke results, and package binding |
| `http-identity.json` | Guarded native HTTP source transformation |
| `locale-report.txt` | Interface catalogue, selector, and voice-code agreement |
| `voice-runtime-help.txt` | Actual speech-runtime CLI output and exit status |
| `rpm-scriptlets.txt` | Package scriptlet inventory |
| `atlasfish-managed-source-review.tar.gz` | Deterministic managed-source review snapshot |
| `source-export-review.json` | Review-archive checksum and scan results |

## Inspect a build

Open the JSON reports in the timestamped packaging directory printed by
`build.sh`. Review every finding alongside the exact package checksum. Use
`collect_review.py --rpm PACKAGE --output REVIEW.zip` to collect bounded local
evidence; that archive still needs a privacy and licence review before sharing.

Optional `ATLASFISH_PRIVATE_MARKERS` points to a local file containing private
strings for the scanner to match. Marker values stay out of reports and release
assets. A temporary SDK copy is removed by the build's exit handler.

## Review the results

The final RPM scan checks actual packaged bytes, allowed paths, permissions and
configured secret patterns. It also identifies nested archives for review.
The source inventory covers checked-out tracked files up to its scan limit;
skipped, untracked, and symlinked paths need separate attention.

Findings in upstream test data require provenance review. Preserve legitimate
upstream notices and credits. Pattern matches and compiler/symbol coverage are
evidence for review, not complete guarantees about runtime behaviour.

`privacy_audit.py --mode git` examines reachable Git object contents. Historic
RPMs, remote automation artifacts, and other repository surfaces require separate
review. The managed-source export supports source
inspection; it does not contain the complete standalone build inputs.

## Advisory and runtime checks

`review-updated.py --online --rpm PACKAGE` queries the pinned revisions and records the results
locally. Review applicability as described in [dependency maintenance](dependencies.md).
On the device, validate account storage, upgrades, imported input, voice playback,
network requests and navigation recovery. See [testing](../TESTING.md) and
[battery measurements](battery-testing.md).
