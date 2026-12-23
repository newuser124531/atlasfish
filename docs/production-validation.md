# AtlasFish validation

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
