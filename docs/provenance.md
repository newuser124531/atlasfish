# Source provenance

Reviewed on 13 December 2026 against native CoMaps Sailfish port revision
`cf7624006685c2c9bd6c94937939e7267a477c10` (tag `v2026.11.29-2`).
The port includes the CoMaps core and its inherited notices. Sources:
[CoMaps](https://codeberg.org/comaps/comaps) and
[native Sailfish port](https://tangled.org/snatch.dk/comaps-sailfish).

## File-level results

[provenance.tsv](provenance.tsv) inventories all 392 files in `source/`, with
their SHA-256, classification and, where applicable, upstream path and Git blob.

| Classification | Files | Meaning |
|---|---:|---|
| Unchanged upstream | 1 | `LICENSE`, byte-for-byte identical to the pinned port |
| Modified upstream | 82 | Existing upstream files changed for AtlasFish |
| Added by AtlasFish | 309 | Application modules, translations, artwork and build metadata at additional paths |

Each modified upstream file now carries an explicit **Modified by AtlasFish
contributors (2026)** notice. Original source contents were otherwise preserved
by this correction; upstream copyright/licence headers and the complete upstream
NOTICE text remain present. Core changes cover rendering, networking, language
selection and routing. Native application changes cover packaging, settings,
maps, search, saved places, guidance and the QML interface.

Added paths were also checked for identical copies elsewhere in the pinned tree;
none were found. This classification describes the relationship to that tree,
not exclusive authorship of every fragment or a replacement for third-party
terms. Launcher artwork includes Jolla template geometry under CC BY 3.0; see
[artwork attribution](branding/README.md). Application code and AtlasFish code
contributions use Apache-2.0.

## Scope and source distribution

This is a file-level review of the distributed managed source overlay. Source
preparation obtains the remaining CoMaps/native-port files unchanged from the
pinned Git tree. Expat, FreeType and HarfBuzz use the upstream revisions recorded
in [dependency pins](dependency-pins.json); no local source patches are applied
to those dependency checkouts. Other submodules retain the port's gitlinks.

Bundled speech, fonts, map data and downloaded voices have separate terms. Their
existing source and notice records are listed in
[third-party notices](../THIRD_PARTY_NOTICES.md) and
[speech sources](speech-sources.md). This correction does not constitute a new
audit of every external dependency or historical package.

Source ZIPs exported from the corrected repository include the per-file notices,
this report, its inventory and the matching source checksums. Earlier release
tags and their archives retain their historical contents. Use the corrected
source tree for reuse; the source overlay still requires the pinned upstream and
build inputs described in [BUILDING.md](../BUILDING.md).

## Recheck

From the repository root, run this single block. The optional second command
repeats the comparison using a Git repository containing the exact upstream pin;
it reads committed blobs, so no upstream checkout or submodules are required.

```sh
python3 audit_provenance.py
python3 audit_provenance.py --upstream /path/to/comaps-sailfish
```

After reviewing subsequent source changes, add the appropriate file-level
notices, refresh both source manifests, then regenerate the inventory with
`python3 audit_provenance.py --upstream /path/to/comaps-sailfish --write`.
The check refuses missing modification notices and stale checksums, and the
upstream comparison checks explicit copyright/licence header lines and NOTICE.

The requirement for modified-file notices is in
[Apache-2.0 Section 4(b)](https://www.apache.org/licenses/LICENSE-2.0.html#redistribution).
Repository attribution and NOTICE complement those file-level notices.
