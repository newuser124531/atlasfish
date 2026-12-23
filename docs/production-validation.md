# AtlasFish validation

## AtlasFish 1.0.4

On the affected Jolla, the 1.0.3 generated launcher timed out on D-Bus. Running
the same sandboxed invoker command without its single-instance flag opened the
map. The 1.0.4 desktop entry uses Jolla's supported opt-out and retains AtlasFish's
D-Bus single-instance guard. Test the installed RPM by opening from the home
screen, closing the app, opening it again, and checking that links activate it.

## AtlasFish 1.0.3

The restart regression checks recovery of a bound Mangrove session with missing
link settings, recovery of the alternate Secrets entry when the slot setting is
missing, and refusal to restore a signed-out or differently bound session.
Verify the packaged build by completely closing and reopening AtlasFish and
checking that **My reviews** loads the same published reviews.

## AtlasFish 1.0.2

Host fixtures cover saving a HERE key when the inactive entry cannot be removed,
restoring the saved key after restarting AtlasFish, and preserving an existing
key. The release script runs the native build and Jolla Harbour validator on the
final 1.0.2 RPM. On-device results below apply to the package named in each record.

## AtlasFish 1.0.1 Harbour validation

| Check | Result |
|---|---|
| Package | `harbour-atlasfish-1.0.1-1.aarch64.rpm` |
| Native ARM64 build and Jolla Harbour RPM validator | Passed |
| Download, extraction, and synthesis | Passed for English, Portuguese, Spanish, Japanese, and Korean |
| Voice navigation on a Jolla | Confirmed by the maintainer |
| Music pause and resume during voice guidance | Confirmed by the maintainer |
| Outdoor positioning follow-up | Direct receiver showed **No connection**, and the map position stayed missing or stale. GPS power was on. The GeoClue Hybris provider timed out over SSH. Restarting it restored the provider response and the maintainer confirmed that positioning worked again. |
| HERE key and journey planning | Confirmed after retrying the save with the cleared credential slot |

The [published build](https://github.com/newuser124531/atlasfish/releases/tag/v1.0.1)
is the package used for these tests.

## 1.0.0 release preparation

The maintainer reported on 23 December 2026 that the preceding 0.6.0-13 build
worked on their Jolla. Record the 1.0.0 package checksum and upgrade checks
against that package when available. The [regression checklist](../TESTING.md)
covers maps, saved places, navigation, and account data. The
[device measurement procedure](battery-testing.md) covers resource use.

## Historical 0.5.4 package

The public release retains the device-tested ARM64 package. Documentation and
build maintenance do not change its application code or package bytes.

## Package and native build

| Item | Recorded result |
|---|---|
| Package | `atlasfish-0.5.4-1.aarch64.rpm` |
| SHA-256 | `2c41c1fad6b2b5665389605cda9088997cf3ef90ae42086c98a155aa81e532df` |
| Native build | Passed; GCC 13.4.0, Release configuration |
| Native API checks | Expat, FreeType, and HarfBuzz passed against the linked static archives |
| RPM headers | Expected application identity; no unresolved privacy findings |
| RPM payload | 1,320 entries; 189,457,704 file bytes scanned; no unresolved findings or nested archives |
| Package scripts | None |
| Source | Managed source export and dependency revisions bound to the package review |

The exact RPM was rescanned during public release preparation. Place-name and
third-party attribution matches were reviewed; the maintainer explicitly retained
the public Transitous project contact. No private account data or credentials
were identified by these checks.

The original build reports were collected with the exact package. The public
source preserves the managed application files used by that build. Historical
integration metadata records how that source was assembled; current validation
status is recorded here.

## Build of the cleaned public source

The public repository was built independently on 13 December 2026 in
[native build run 49060685282](https://github.com/newuser124531/atlasfish/actions/runs/49060685282).

| Item | Recorded result |
|---|---|
| Source commit | `95a4b39cb7e85704a6bdcd9b00786f0df0efd352` |
| Environment | Native ARM64 runner; Sailfish SDK 5.2.0.15; GCC 13.4.0 |
| Compilation and RPM packaging | Passed |
| Build-helper regression checks | Passed |
| Linked dependency API checks | Expat 2.11.0, FreeType 2.15.0 and HarfBuzz 15.2.0 passed |
| Final RPM header and payload audits | Passed; no unresolved findings |
| Selected dependency advisory queries | No returned advisories for the reviewed revisions |
| Rebuilt RPM SHA-256 | `5ea3b9cdf8a695399cfdcccae576f0c93d9cc5b685c6e695160d3ae5c493293e` |
| Output | `atlasfish-0.5.4-aarch64` workflow artifact; seven-day retention |

The workflow completed with `NATIVE RPM BUILD AND FINAL CHECKS: PASS`. Its
application code was compiled from the cleaned public tree. Speech runtime and
generated map resources used the verified binary inputs described in
[Building](../BUILDING.md).

This build did not replace the published release assets. The rebuilt package
includes the additional speech notices and has not been tested on a phone;
device results below apply to the original published RPM. Nonfatal compiler
diagnostics, including deprecated APIs, ignored return values, indentation and
possible uninitialised-value warnings, remain. SDK package installation also
reported missing signing-key warnings. A successful build does not resolve those
diagnostics or establish a warning-free build.

## Device validation

| Item | Result |
|---|---|
| Device | Jolla Phone (2026) |
| Sailfish OS | 5.2.0.22 |
| Application | AtlasFish 0.5.4 ARM64 |
| Installation and launch | Reported working |
| Maps, routing, and voice | Reported working |
| Confirmation | User confirmed all listed features working on 13 December 2026 |

This is a user-reported functional check. It does not record separate results for
every provider, voice model, language, interruption scenario, or import format.
Battery consumption and long-session performance have not been measured for
this record. Use the [regression checklist](../TESTING.md) for subsequent releases.

## Dependency review

The package contains Expat 2.11.0 with the five upstream fixes listed in
[dependency maintenance](dependencies.md), FreeType 2.15.0 and HarfBuzz 15.2.0.
The package-bound advisory query on 13 December 2026 returned no advisories for
the selected revisions and FreeType's dlg revision. Build evidence verifies
linked archive hashes and fix ancestry.

The speech source-and-notice companion accompanies this RPM; see
[third-party notices](../THIRD_PARTY_NOTICES.md). Future builds also install those
notices in the package and About page. The retained 0.5.4 package bytes are unchanged.

System libraries and the prebuilt speech runtime have a separate maintenance
scope. Empty advisory results do not establish that every dependency or runtime
path is free of vulnerabilities. See [known limitations](../KNOWN_ISSUES.md).
