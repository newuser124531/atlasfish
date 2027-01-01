#!/usr/bin/env bash
# Local build only. No GitHub login, external publication, or phone access.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1
kit=$(cd "$(dirname "$0")/.." && pwd)
developer="$HOME/Developer"
work=$(cd "$kit/.." && pwd)
build="$work/build"
image=sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008
source "$kit/ci/package-layout.sh"
rpm=$rpm_name
export ATLASFISH_HARBOUR="${ATLASFISH_HARBOUR:-0}"
if [[ -n "${ATLASFISH_MANGROVE_CLIENT_ID:-}" && ! "$ATLASFISH_MANGROVE_CLIENT_ID" =~ ^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$ ]]; then
  echo 'Expected the public client UUID from the Open Reviews Association.' >&2
  exit 1
fi
docker image inspect "$image" >/dev/null
test "$(docker image inspect --format '{{.Id}}' "$image")" = "$image"
if [[ -e "$kit/vendor/comaps-sailfish-source.sha256" && -d "$build" &&
      ( ! -s "$build/bootstrap-inputs.json" || ! -d "$build/source/.git" ) ]]; then
  interrupted=$(mktemp -d "$work/interrupted-build.XXXXXXXX")
  mv "$build" "$interrupted/build"
  printf 'Preserved incomplete build at %s/build\n' "$interrupted"
fi
if [[ -d "$build" && ! -f "$build/kit/release-payload.json" ]]; then
  echo 'Use a new extraction folder for this build.' >&2
  exit 1
fi
python3 - "$kit" <<'VERIFY'
import hashlib, json, sys
from pathlib import Path
kit = Path(sys.argv[1])
payload = json.loads((kit/'release-payload.json').read_text())['sha256']
for name, digest in payload.items():
    path = kit/name
    if path.is_symlink() or hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise SystemExit('Changed source or build script: ' + name)
print('Verified', len(payload), 'files against the source archive manifest.')
VERIFY
python3 "$kit/tests/test_locales.py"
python3 "$kit/tests/test_settings_navigation.py"
if [[ ! -d "$build" ]]; then
  previous=""
  if [[ ! -e "$kit/vendor/comaps-sailfish-source.sha256" ]]; then
    previous=$(python3 "$kit/ci/update-prepared-source.py" --find "$developer")
  fi

  if [[ -n "$previous" ]]; then
    echo "Reusing prepared source and build cache at $previous"
    staging=$(mktemp -d "$work/prepared.XXXXXXXX")
    for folder in source build-tools build; do
      [[ -d "$previous/$folder" ]] || continue
      mkdir "$staging/$folder"
      cp -cRp "$previous/$folder/." "$staging/$folder/" ||
        cp -Rp "$previous/$folder/." "$staging/$folder/"
    done
    cp -p "$previous/bootstrap-inputs.json" "$previous/atlasfish-0.5.4.rpm" "$staging/"
    python3 "$kit/ci/update-prepared-source.py" "$previous/kit/source-manifest.json" "$kit" "$staging/source"
    mkdir "$staging/kit"
    cp -Rp "$kit/." "$staging/kit/"
    mv "$staging" "$build"
  else
    bash "$kit/ci/restore-vendor-bundle.sh"
    echo 'Preparing the pinned source with the existing Sailfish Docker image.'
    ATLASFISH_RELEASE_CHECKS=1 bash "$kit/ci/build-phone-test.sh" "$build"
  fi
fi

if [[ ! -s "$build/output/$rpm" ]] || ! python3 "$kit/ci/verify-rpm-artifact.py" "$build/output" ${audit_args[@]+"${audit_args[@]}"}; then
  python3 "$kit/verify_source.py" "$build/source"
  cmp -s "$kit/release-payload.json" "$build/kit/release-payload.json"
  docker run --rm --pull=never --platform linux/arm64 --entrypoint /bin/bash -i \
    --mount "type=bind,source=$build,target=/work" --workdir /work \
    --env ATLASFISH_HARBOUR --env "ATLASFISH_MANGROVE_CLIENT_ID=${ATLASFISH_MANGROVE_CLIENT_ID:-}" --env "ATLASFISH_JOBS=${ATLASFISH_JOBS:-2}" "$image" -s -- "$rpm" <<'SDK'
set -euo pipefail
shopt -s nullglob
rpm=$1
sha256sum -c <<'CHECKSUMS'
8b85c817833814ddca00a144c33705546355afccf0cf39b188f3cdb48b852309  build-tools/bin/jq
2c41c1fad6b2b5665389605cda9088997cf3ef90ae42086c98a155aa81e532df  atlasfish-0.5.4.rpm
CHECKSUMS
zypper --non-interactive modifyrepo --disable hotfixes
packages=(/work/packaging-1.0.10-*/rpmbuild/RPMS/aarch64/"$rpm")
if (( ${#packages[@]} == 1 )); then
  exec bash /work/kit/ci/build-native.sh /work/kit /work/output "${packages[0]%/rpmbuild/RPMS/aarch64/*}"
fi
exec bash /work/kit/ci/build-native.sh /work/kit /work/output
SDK
fi

python3 "$kit/ci/verify-rpm-artifact.py" "$build/output" ${audit_args[@]+"${audit_args[@]}"}
python3 - "$build/output" "$kit" <<'PY'
from pathlib import Path
import sys
from zipfile import ZipFile

output, kit = map(Path, sys.argv[1:])
with ZipFile(output/'atlasfish-1.0.10-release-review.zip') as review:
    if review.read('integration.json') != (kit/'source/comapsfish-dev/integration.json').read_bytes():
        raise SystemExit('The RPM review does not match the candidate source.')
PY

(cd "$build/output" && shasum -a 256 -c "$rpm.sha256")
printf 'Verified RPM at %s/output/%s\n' "$build" "$rpm"
