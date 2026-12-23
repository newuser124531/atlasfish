#!/usr/bin/env bash
# Build a prepared, checksum-verified source tree in the native Sailfish SDK.
# Local review reports stay private; package modes are set explicitly at staging.
set -euo pipefail
umask 077
unset PYTHONOPTIMIZE
[[ $# -eq 1 || $# -eq 2 ]] || { echo 'Usage: bash build.sh WORKSPACE_WITH_SOURCE_DIRECTORY [EXISTING_PACKAGE_DIRECTORY]' >&2; exit 1; }
WORK=$(cd "$1" && pwd)
KIT=$(cd "$(dirname "$0")" && pwd)
JOBS=${ATLASFISH_JOBS:-2}
case "$JOBS" in 1|2|3|4) ;; *) echo 'Choose 1-4 jobs' >&2; exit 1;; esac
[ "$(uname -m)" = aarch64 ] || { echo 'Run inside the configured Sailfish ARM64 SDK target.' >&2; exit 1; }
STAMP=$(date '+%Y%m%d-%H%M%S')-$$
MARKERS=$(mktemp "${TMPDIR:-/tmp}/atlasfish-markers.XXXXXXXX")
trap 'rm -f -- "$MARKERS"' EXIT
python3 "$KIT/local_markers.py" > "$MARKERS"
cd "$WORK"
export PATH="$WORK/build-tools/bin:$PATH"
export GIT_CONFIG_KEY_0=safe.directory GIT_CONFIG_VALUE_0=''
count=1
repos="$WORK/git-worktrees-054-$STAMP.nul"
find "$WORK/source" -name .git -prune -print0 > "$repos"
while IFS= read -r -d '' marker; do
  repo=${marker%/.git}
  if [[ "$repo" == "$WORK/source" || "$repo" == "$WORK/source/"* ]] && [[ -d "$marker" || -f "$marker" ]] && [[ ! -L "$marker" ]]; then
    export "GIT_CONFIG_KEY_$count=safe.directory" "GIT_CONFIG_VALUE_$count=$repo"
    count=$((count+1))
  fi
done < "$repos"
export GIT_CONFIG_COUNT=$count
rm -f "$repos"
test "$(git -C "$WORK/source" rev-parse HEAD)" = cf7624006685c2c9bd6c94937939e7267a477c10
if [[ $# -eq 2 ]]; then
  PKG=$(cd "$2" && pwd)
  if [[ ${PKG%/*} != "$WORK" || ! ${PKG##*/} =~ ^packaging-1\.0\.0-([0-9]{8}-[0-9]{6}-[0-9]+)$ ]]; then
    echo 'Choose a packaging directory from this build workspace.' >&2
    exit 1
  fi
  bash "$KIT/package-rpm.sh" "$WORK" "$PKG" "${BASH_REMATCH[1]}" "$MARKERS" --existing-rpm
  exit
fi
for cmd in git python3 cmake ninja c++ rpmbuild; do command -v "$cmd"; done
# Builds consume the current release source directly; they never upgrade an old tree.
python3 "$KIT/verify_source.py" "$WORK/source"
python3 "$KIT/dependency_upgrade.py" prepare "$WORK/source"
python3 "$KIT/map_resources.py" install "$WORK/source"
python3 "$KIT/sdk_identity.py" "$WORK/source" > "$WORK/http-identity-054-$STAMP.json"
python3 "$KIT/audit_cdn.py" "$WORK/source" > "$WORK/cdn-audit-054-$STAMP.txt"
python3 "$KIT/privacy_audit.py" "$WORK/source" --mode source --manifest "$WORK/source/comapsfish-dev/integration.json" --markers-file "$MARKERS" --fail-hard > "$WORK/source-privacy-054-$STAMP.json"
rpm -qa --qf '%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}\n' | sort > "sdk-packages-054-$STAMP.txt"
# The Sailfish project is entered after the bundled library targets are created.
# Apply the Expat-only compatibility fix without changing verified source bytes.
# docker cp preserves imported mtimes. A future-dated hook would keep Ninja's
# regeneration input newer than build.ninja, so use the SDK's own clock here.
touch "$KIT/expat-build.cmake"
cmake -S source -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DSAILFISH=ON -DATLASFISH_MANGROVE_CLIENT_ID:STRING="${ATLASFISH_MANGROVE_CLIENT_ID:-}" -DSAILFISH_HARBOUR=OFF -DSKIP_TESTS=ON -DBUILD_TESTING=OFF \
  -DCMAKE_PROJECT_atlasfish_sailfish_INCLUDE:FILEPATH="$KIT/expat-build.cmake"
if command -v qmllint >/dev/null 2>&1; then
  echo 'Checking QML with SDK qmllint (syntax and import diagnostics):'
  qmllint "$WORK/source/sailfish/qml/comaps.qml"
  for qml in DiagnosticsPage.qml ExploreToolsPage.qml MenuPage.qml ProviderSettingsPage.qml DrivingOverviewPage.qml InterfaceLanguagePage.qml MapButton.qml MapPage.qml MapLayersPanel.qml MapPositionControls.qml MapToolbar.qml MapSearchResults.qml PlacePagePanel.qml MapsPage.qml NavigationBottomPanel.qml NavigationTopPanel.qml NavigationVoiceButton.qml OfflineBoardsPage.qml OnlineTransitPanel.qml PersonalPlacesPage.qml RoutePanel.qml SailNavAboutPage.qml SailNavChoiceRow.qml SailNavSettingsPage.qml SailNavVoicePage.qml SearchPage.qml SettingsPage.qml StoragePage.qml ReviewsPage.qml ReviewRow.qml ReviewEditor.qml ReviewDelete.qml ReviewLabel.qml ReviewStatus.qml SailNavPill.qml OsmAccountPage.qml SearchFilterBar.qml OpeningFilterPage.qml RatingFilter.qml MyReviewRow.qml MyReviewsPage.qml; do
    qmllint "$WORK/source/sailfish/qml/pages/$qml"
  done
fi
cmake --build build --target atlasfish_sailfish --parallel "$JOBS"
PKG="$WORK/packaging-1.0.0-$STAMP"
mkdir "$PKG"; cd "$PKG"; mkdir stage
python3 "$KIT/dependency_upgrade.py" verify "$WORK/source" --build "$WORK/build" --output "$PWD/dependency-security.json" --smoke "$KIT/dependency_smoke.cpp"
DESTDIR="$PWD/stage" cmake -P "$WORK/build/sailfish/cmake_install.cmake"
python3 "$KIT/map_resources.py" verify "$PWD/stage/usr/share/atlasfish/data"
for n in atlasfish atlasfish-neural-tts atlasfish-voice-player atlasfish-voice-install; do test -x "stage/usr/bin/$n"; done
test -f stage/usr/share/applications/atlasfish.desktop
test -f stage/etc/sailjail/permissions/atlasfish.profile
for line in 'Name=AtlasFish' 'Icon=atlasfish' 'Exec=atlasfish' 'X-DBusActivatable=true' 'OrganizationName=app.atlasfish' 'ApplicationName=atlasfish' 'MimeType=x-scheme-handler/atlasfish;' 'X-Maemo-Service=app.atlasfish.atlasfish' 'X-Maemo-Object-Path=/app/atlasfish'; do
  grep -Fxq "$line" stage/usr/share/applications/atlasfish.desktop
done
test -f stage/usr/share/atlasfish/lib/libatlasfish.so
test -f stage/usr/share/atlasfish/qml/atlasfish.qml
# Check that a cached native build also stages the updated map and its components.
for page in SearchFilterBar.qml PlacePagePanel.qml MapPage.qml MapLayersPanel.qml MapPositionControls.qml MapToolbar.qml CmfIcon.qml RoutePointSlot.qml VisibilityButton.qml icons.js; do
  cmp "$KIT/source/sailfish/qml/pages/$page" "stage/usr/share/atlasfish/qml/pages/$page"
done
diff -qr "$KIT/source/sailfish/icons/outline" "stage/usr/share/atlasfish/icons/outline"
for icon in routing/route_point_start.png routing/route_finish.png placepage/ic_direction_pagepreview.png placepage/ic_direction_fullscreen.png; do
  test -s "stage/usr/share/atlasfish/icons/$icon"
done
for size in 86 108 128 172; do cmp "$WORK/source/sailfish/icons/${size}x${size}/atlasfish.png" "stage/usr/share/icons/hicolor/${size}x${size}/apps/atlasfish.png"; done
for name in atlasfish.svg atlasfish-wordmark.svg atlasfish.png atlasfish-wordmark.png; do cmp "$WORK/source/sailfish/icons/branding/$name" "stage/usr/share/atlasfish/icons/branding/$name"; done
if grep -R -nE 'app\.comapsfish|comapsfish://|/usr/(bin|share)/comapsfish|icons/branding/comapsfish' stage/usr/share/atlasfish/qml; then echo "Legacy runtime identity found in staged QML" >&2; exit 1; fi

grep -q Secrets stage/usr/share/applications/atlasfish.desktop
test -s stage/usr/share/atlasfish/voice/model/espeak-ng-data/phondata
if [ -n "$(find stage/usr/share/atlasfish/voice/model -name '*.onnx' -print -quit)" ]; then
  printf '%s\n' 'Downloadable voice models must stay outside the application RPM.' >&2
  exit 1
fi
for removed in OfflinePacksPage.qml PositioningPage.qml; do
  test ! -e "stage/usr/share/atlasfish/qml/pages/$removed"
done
for n in DiagnosticsPage.qml OfflineBoardsPage.qml SheetHandle.qml RouteChoiceCard.qml InterfaceLanguagePage.qml Reoptimisation.js; do test -s "stage/usr/share/atlasfish/qml/pages/$n"; done
cmp "$WORK/source/sailfish/data/atlasfish_strings.txt" stage/usr/share/atlasfish/data/strings/atlasfish_strings.txt
cmp "$WORK/source/sailfish/data/voice_only_strings.txt" stage/usr/share/atlasfish/data/strings/voice_only_strings.txt
python3 "$KIT/verify_locales.py" "$KIT/locale-list.json" "$PWD/stage/usr/share/atlasfish/data/strings/atlasfish_strings.txt" "$PWD/stage/usr/share/atlasfish/qml/pages/InterfaceLanguagePage.qml" "$KIT/voice-catalogue.json" | tee locale-report.txt
python3 "$KIT/prepare_voice_catalogue.py" "$KIT/voice-catalogue.json" "$KIT/voice-assets.lock.json" --stage "$PWD/stage/usr/share/atlasfish" | tee voice-catalogue-report.txt
# The catalogue is public model metadata, not a credential file.
test "$(stat -c '%a' stage/usr/share/atlasfish/voice/catalogue.json)" = 644
cp stage/usr/share/atlasfish/voice/catalogue.json voice-catalogue.json
cp "$KIT/voice-assets.lock.json" voice-assets.lock.json
# Record the actual runtime CLI and launch status; review nonzero or timeout reports.
if python3 "$KIT/voice_runtime_help.py" "$PWD/stage/usr/bin/atlasfish-neural-tts" > voice-runtime-help.txt 2>&1; then :; else echo 'Runtime help check returned nonzero; inspect report for launch status or timeout.'; fi
# Keep evidence private while explicitly installing public package notices.
install -d -m 0755 stage/usr/share/atlasfish/licences
install -m 0644 "$WORK/source/LICENSE" "$WORK/source/NOTICE" stage/usr/share/atlasfish/licences/
python3 "$KIT/dependency_upgrade.py" notices "$WORK/source" --output "$PWD/stage/usr/share/atlasfish/licences/dependencies"
# Include the reviewed speech licences in future package builds and the About page.
while IFS= read -r -d '' notice; do
  relative=${notice#"$KIT/third-party/speech/"}
  install -D -m 0644 "$notice" "stage/usr/share/atlasfish/voice/notices/components/$relative"
done < <(find "$KIT/third-party/speech" -type f -print0)
python3 "$KIT/make_licences.py" "$PWD/stage/usr/share/atlasfish"
test -s stage/usr/share/atlasfish/data/licences.html
test -s stage/usr/share/atlasfish/data/copyright.html
for n in comaps comapsfish sailnav organicmaps; do test ! -e "stage/usr/bin/$n"; test ! -e "stage/usr/share/$n"; done
bash "$KIT/package-rpm.sh" "$WORK" "$PKG" "$STAMP" "$MARKERS"
