# Offline map data

AtlasFish uses CoMaps map series `2026.10.27`. The built-in catalogue is
`261213`, signed by the same Ed25519 key the native updater uses. After
installation the app can check for newer signed catalogues and update downloaded
regions. The package contains map resources and a catalogue. The regional maps
and the overview maps are downloaded by the app.

[`map-data.lock.json`](../map-data.lock.json) records the source URLs and
revisions, the catalogue signature, and the SHA-256 digests of the resource
archive and its members. The build installs those assets after the native
port's configuration step and verifies them again in the RPM staging tree.
The series in the catalogue must agree with `MAP_SERIES` in `source/private.h`.

The feature mapping, search resources, country names, bounds, notices and
symbol sheets come from the pinned CoMaps `v2026.11.07-16` Android release.
The Android resource names under `assets/` match the native client's `data/`
layout. Only the data assets listed in the lock are used. The native type labels
come from the same CoMaps revision's Android `types_strings.xml` resources,
converted by the Sailfish port's `sailfish/tools/generate_strings.py`.

To regenerate the drawing rules, check out the exact CoMaps and Kothic
revisions in the lock and run `tools/unix/generate_drules.sh` with Python
protobuf 3.20.3. Copy the 22 light and dark preset `drules_proto_*_*.bin` files
from `data/`. At this revision all ten presets also distributed in the APK,
along with the generated `classificator.txt`, `types.txt`, `colors.txt` and
`patterns.txt`, match the APK byte for byte. Use `countries.txt` and its
signature from the locked CDN URL and verify the signature before bundling.
