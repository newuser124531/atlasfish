# Dependency maintenance

AtlasFish links selected native libraries into its application package and also
uses libraries supplied by Sailfish OS. Review both groups when maintaining a
release.

## Pinned native libraries

The current source kits retain these exact commits:

| Component | Version | Commit |
|---|---|---|
| Expat | 2.11.0 plus upstream fixes | `c878885fe8fbee8b63ab2d7068be70c83cd7f1b4` |
| FreeType | 2.15.0 | `37515cf56ba3349656049edbed89ffc6f6466f2d` |
| HarfBuzz | 15.2.0 | `ed51d202cfd0c29372d3ee056eb0dc715688a410` |
| FreeType's nested dlg | Pinned Git revision | `395ccad2c1e0daae535c4d20bb0a3f2424648e17` |

[dependency-pins.json](dependency-pins.json) records the fetch sources, release
references, original gitlinks, and notice paths. The build checks those inputs
and refuses unexpected or dirty dependency trees. The map-generation-only
`tools/osmctools` checkout is an explicit client-build exclusion.

## Build evidence

`dependency-security.json` records the linked static archives and their hashes,
compiler dependency coverage, native API/version smoke results, and the final RPM
checksum. The smoke program exercises XML parsing, font rendering, and text
shaping against the actual archives used by the application.

The source inventory records intentional dependency overrides separately from the
original upstream gitlinks. The SDK package inventory and ELF requirements cover
additional system dependencies. The bundled speech runtime needs its own review.

## Advisory review

Run `python3 review-updated.py --online --rpm PACKAGE` from the matching source kit to query the
pinned revisions. Results are kept in `updated-advisories.json` beside the package.
The release check requires a result for each of the four linked revisions.
Missing results, mismatched revisions, and reported advisories stop publication
for review. This check covers the listed pins only.

The 12 December 2026 query returned five matches for the 2.11.0 release
revision and no matches for the selected security revision. The replacement is
an upstream commit after the release, not a separately tagged Expat release.
Its version API still reports 2.11.0, so the exact revision and fix ancestry are
checked alongside the native library smoke test.

| Advisory | Upstream fix |
|---|---|
| CVE-2026-137951 | [Wide-character entity handling](https://github.com/libexpat/libexpat/pull/1534) |
| CVE-2026-137992 | [Duplicate attribute declarations](https://github.com/libexpat/libexpat/pull/1537) |
| CVE-2026-139881 | [Short reads from /dev/urandom](https://github.com/libexpat/libexpat/pull/1542) |
| CVE-2026-141595 | [Default-attribute scanning](https://github.com/libexpat/libexpat/pull/1535) |
| CVE-2026-141596 | [Entity CDATA suspension](https://github.com/libexpat/libexpat/pull/1545) |

The build verifies that all five fix commits and the original release are
ancestors of the selected revision. An empty advisory query is not a complete
assessment of the application or its other dependencies.

Determine applicability using the affected version, configured features, actual
linkage and reachable code. Source strings or a library name alone are insufficient.
Check vendor backports separately for system packages and record conclusions with
the release evidence.

## Updating a dependency

Verify the upstream source and exact commit, review nested gitlinks, preserve
local changes, and update the pin plan. Rebuild the native application, rerun the
archive/API checks and test the affected features on a device. Include the actual
notice files and review licence obligations before distribution.

See [release evidence](audit-workflow.md) and [Security](../SECURITY.md).
