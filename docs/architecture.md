# Architecture

Newuser Atlas combines a native Qt 5/Silica interface with the CoMaps map and routing
core. The released application code lives in `source/`; preparation copies it
onto an exact native-port revision and verifies its dependencies.

## Application boundaries

| Component | Responsibility |
|---|---|
| `sailfish/app.cpp`, `app_settings.*` | Application services, persistent preferences, and interface registration |
| `map_item.*`, `maps_storage.cpp` | Qt Quick map surface, map events, and downloaded-map storage |
| `routing.*`, `route_order.hpp` | Route points, current-position defaults, alternatives, and native guidance |
| `search_model.*` | Native search results and ranked saved-label matches |
| `transit_planner.*`, `regional_transit.*` | Provider requests, journey results, and regional offline data |
| `voice_guide.cpp`, `voice_packs.*`, `voice_pack_install.cpp` | Prompt selection, voice catalogue, verification, and installation |
| `osm_account.*`, `bookmarks_io.cpp` | Account integration and bookmark import/export |
| `review_controller.*`, `review_store.*` | Online review requests, local drafts, and indexed per-place snapshots |
| `qml/pages/` | Silica pages, endpoint editing, journey presentation, and settings |
| `libs/platform/http_*` | Native core HTTP transports with Newuser Atlas request identity |

Endpoint editing keeps a pending selection until the user confirms it. The QML
picker then commits the selected point through `Routing`, preserving cancellation
semantics during planning and guidance. Swapping endpoints uses the same point
model. Native alternatives are generated sequentially with bounded avoidance
profiles and a watchdog; they are not arbitrary shortest-path enumeration.

Saved-label search normalises query and bookmark text, ranks local matches and
merges them with engine results. The inclusion preference persists in application
settings. Provider journeys and native routes use separate result models because
their timing, live updates, and refresh behaviour differ.

Voice downloads require catalogue metadata and checksums. Installation validates
archive paths and stages the new pack before committing it. Playback and speech
synthesis run through dedicated executables. Account secrets use the Sailfish
Secrets service; application preferences and map data remain separate.

## Source and build maintenance

| File | Responsibility |
|---|---|
| `prepare_source.py` | Fetch the pinned native core, copy managed files, and prepare dependencies |
| `verify_source.py` | Check the distributed bundle and prepared managed source against the manifest |
| `source_utils.py` | Safe relative paths for source preparation and verification |
| `dependency_upgrade.py` | Dependency revision, ancestry, linkage, and native API checks |
| `build.sh`, `package-rpm.sh` | Native compilation, resource staging, RPM creation, and final checks |
| `privacy_audit.py`, `audit_rpm_headers.py`, `audit_payload.py` | Bounded byte, package-metadata, and installed-path checks |
| `ci/` | Public bootstrap inputs and automated ARM64 build orchestration |
| `tests/` | Maintained regression fixtures; excluded from the installed application |

The `MapPage` coordinates map and journey state. `MapToolbar`,
`MapPositionControls`, and `MapLayersPanel` keep the associated controls and
layout together. Review snapshots use one data file per place and a small atomic
index. The first refresh upgrades an existing single-file cache. Drafts remain
in separate storage.

Build and review helpers run on the build host. The local build can reuse a
verified prepared source tree through `ci/update-prepared-source.py`. Historical
integration metadata remains in the source bundle as build provenance.
