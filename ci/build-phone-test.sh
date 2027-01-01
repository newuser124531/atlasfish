#!/usr/bin/env bash
set -euo pipefail

kit="$(cd "$(dirname "$0")/.." && pwd)"
source "$kit/ci/package-layout.sh"
build_dir=$1
image_id=sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008

if ! image=$(docker image inspect --format '{{.Id}}' "$image_id" 2>/dev/null); then
  printf 'The configured Sailfish Docker image is unavailable locally (%s).\n' "$image_id" >&2
  exit 1
fi
printf 'Using the existing local Sailfish ARM64 image %s.\n' "$image"
if [[ -d "$build_dir" && $harbour == ON ]]; then
  test -s "$build_dir/bootstrap-inputs.json" && test -d "$build_dir/source/.git" || {
    echo 'The existing Harbour build has no complete prepared source. Use a fresh extraction directory.' >&2
    exit 1
  }
else
  mkdir "$build_dir"
fi

# Use the authenticated host CLI when the legacy release is private.
if [[ ! -f "$build_dir/atlasfish-0.5.4.rpm" ]] && command -v gh >/dev/null 2>&1 &&
   [[ "$(gh api repos/newuser124531/harbour-atlas --jq .private 2>/dev/null)" == true ]]; then
  gh release download v0.5.4 --repo newuser124531/harbour-atlas \
    --pattern atlasfish-0.5.4-1.aarch64.rpm --output "$build_dir/atlasfish-0.5.4.rpm"
fi

docker run --rm --pull=never --platform linux/arm64 --entrypoint /bin/bash -i \
  --mount "type=bind,source=$kit,target=/kit,readonly" \
  --mount "type=bind,source=$build_dir,target=/work" \
  --env "ATLASFISH_MANGROVE_CLIENT_ID=${ATLASFISH_MANGROVE_CLIENT_ID:-}" --env "ATLASFISH_RELEASE_CHECKS=${ATLASFISH_RELEASE_CHECKS:-0}" \
  --env "ATLASFISH_HARBOUR=${ATLASFISH_HARBOUR:-0}" \
  --env "ATLASFISH_JOBS=${ATLASFISH_JOBS:-2}" "$image" -s <<'CONTAINER'
set -euo pipefail
cd /work
repackage=()
if [[ "$ATLASFISH_HARBOUR" == 1 && -s bootstrap-inputs.json && -d source/.git ]]; then
  echo 'Resuming with the existing verified AtlasFish build inputs.'
  sha256sum -c <<'CHECKSUMS'
8b85c817833814ddca00a144c33705546355afccf0cf39b188f3cdb48b852309  build-tools/bin/jq
2c41c1fad6b2b5665389605cda9088997cf3ef90ae42086c98a155aa81e532df  atlasfish-0.5.4.rpm
CHECKSUMS
  if ! python3 /kit/verify_source.py source; then
    python3 /kit/ci/update-prepared-source.py kit/source-manifest.json /kit source
  fi
  if [[ -s output/harbour-validation.log ]] && cmp -s kit/source-manifest.json /kit/source-manifest.json; then
    previous_rpm=$(sed -n 's/^Validation failed: //p' output/harbour-validation.log)
    if cmp -s kit/release-payload.json /kit/release-payload.json &&
       [[ "$previous_rpm" =~ ^/work/packaging-1\.0\.10-[0-9]{8}-[0-9]{6}-[0-9]+/harbour-atlasfish-1\.0\.10-1\.aarch64\.rpm$ ]] &&
       [[ -s "$previous_rpm" && -d "${previous_rpm%/*}/stage" ]]; then
      repackage=("${previous_rpm%/*}" --repackage)
    fi
  fi
  cp -a /kit/. kit/
else
  mkdir -p kit bootstrap build-tools/bin output
  cp -a /kit/. kit/

  curl --fail --location --retry 3 \
    https://github.com/jqlang/jq/releases/download/jq-1.8.2/jq-linux-arm64 \
    -o build-tools/bin/jq
  echo '8b85c817833814ddca00a144c33705546355afccf0cf39b188f3cdb48b852309  build-tools/bin/jq' | sha256sum -c -
  chmod 755 build-tools/bin/jq
  if [[ ! -f atlasfish-0.5.4.rpm ]]; then
    curl --fail --location --retry 3 \
      https://github.com/newuser124531/harbour-atlas/releases/download/v0.5.4/atlasfish-0.5.4-1.aarch64.rpm \
      -o atlasfish-0.5.4.rpm
  fi
  echo '2c41c1fad6b2b5665389605cda9088997cf3ef90ae42086c98a155aa81e532df  atlasfish-0.5.4.rpm' | sha256sum -c -
  (cd bootstrap && rpm2cpio ../atlasfish-0.5.4.rpm | cpio -idm --quiet --no-absolute-filenames)
  python3 kit/ci/prepare-inputs.py bootstrap /work
  echo "Preparing the pinned native source."
  python3 kit/prepare_source.py source --voice-runtime voice-inputs
  python3 kit/ci/prepare-inputs.py bootstrap /work --resources

fi

# The 5.2.0.15 image has an unsigned hotfix index. Use the other official repos in this container.
zypper --non-interactive modifyrepo --disable hotfixes
if [ "$ATLASFISH_RELEASE_CHECKS" = 1 ] || [ "$ATLASFISH_HARBOUR" = 1 ]; then
  if (( ${#repackage[@]} )); then
    echo 'Repackaging the compiled Harbour application and rerunning validation.'
  else
    echo 'Compiling and running the native RPM release checks.'
  fi
  exec bash /work/kit/ci/build-native.sh /work/kit /work/output "${repackage[@]}"
fi

python3 kit/tests/test_locales.py
echo "Installing build dependencies in the disposable container."
zypper --gpg-auto-import-keys --non-interactive refresh
zypper --non-interactive install --no-recommends \
  gcc-c++ make git python3-pip rpm-build binutils icu \
  'pkgconfig(sailfishapp)' 'pkgconfig(sailfishsecrets)' 'pkgconfig(mlite5)' \
  'pkgconfig(Qt5Core)' 'pkgconfig(Qt5DBus)' 'pkgconfig(Qt5Network)' \
  'pkgconfig(Qt5Gui)' 'pkgconfig(Qt5Qml)' 'pkgconfig(Qt5Quick)' \
  'pkgconfig(Qt5Sensors)' 'pkgconfig(Qt5Positioning)' \
  'pkgconfig(libpulse-simple)' 'pkgconfig(libresourceqt5)' 'pkgconfig(libarchive)' 'pkgconfig(libcurl)' \
  'pkgconfig(openssl)' 'pkgconfig(zlib)' 'pkgconfig(libpng)' 'pkgconfig(glesv2)'
python3 -m pip install --disable-pip-version-check --no-cache-dir \
  --prefix /work/build-tools cmake==3.31.10 ninja==1.13.2
export PATH="/work/build-tools/bin:$PATH"
export PYTHONPATH="$(find /work/build-tools -type d -name site-packages -print | paste -sd -)${PYTHONPATH:+:$PYTHONPATH}"

(cd source && bash configure.sh --skip-map-download --skip-generate-symbols --skip-generate-drules)
python3 kit/tests/test_mangrove.py
python3 kit/tests/test_saved_search.py
python3 kit/tests/test_map_updates.py
python3 kit/tests/test_map_resources.py
python3 kit/tests/test_driving_guidance.py
python3 kit/tests/test_offline_storage.py
echo "Compiling the Sailfish ARM64 RPM."
bash kit/build.sh /work

package_name=atlasfish-1.0.10-1.aarch64.rpm
shopt -s nullglob
packages=(packaging-1.0.10-*/"$package_name")
test "${#packages[@]}" -eq 1
install -m 0644 "${packages[0]}" "output/$package_name"
(cd output && sha256sum "$package_name" > "$package_name.sha256")
CONTAINER

test -s "$build_dir/output/$rpm_name"
printf 'Built %s/output/%s\n' "$build_dir" "$rpm_name"
