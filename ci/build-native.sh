#!/usr/bin/env bash
set -euo pipefail
WORK=/work
KIT="$WORK/kit"
OUTPUT=/output
case "$#" in
  0)
    mkdir "$KIT"
    git -c safe.directory=/kit -C /kit archive HEAD | tar -xf - -C "$KIT"
    ;;
  2|3|4)
    KIT=$1
    OUTPUT=$2
    if [[ $# -eq 4 && $4 != --repackage ]]; then
      echo 'Expected --repackage with an existing package directory.' >&2
      exit 1
    fi
    ;;
  *) echo 'Usage: build-native.sh [PREPARED_KIT OUTPUT [EXISTING_PACKAGE_DIRECTORY [--repackage]]]' >&2; exit 1 ;;
esac
source "$KIT/ci/package-layout.sh"
export PATH="$WORK/build-tools/bin:$PATH"
test "$(uname -m)" = aarch64
python3 "$KIT/tests/test_locales.py"
zypper --gpg-auto-import-keys --non-interactive refresh
zypper --non-interactive install --no-recommends \
  gcc-c++ make git python3-pip rpm-build binutils icu \
  'pkgconfig(sailfishapp)' 'pkgconfig(sailfishsecrets)' 'pkgconfig(mlite5)' \
  'pkgconfig(Qt5Core)' 'pkgconfig(Qt5DBus)' 'pkgconfig(Qt5Network)' \
  'pkgconfig(Qt5Gui)' 'pkgconfig(Qt5Qml)' 'pkgconfig(Qt5Quick)' \
  'pkgconfig(Qt5Sensors)' 'pkgconfig(Qt5Positioning)' \
  'pkgconfig(libpulse-simple)' 'pkgconfig(libresourceqt5)' 'pkgconfig(libarchive)' 'pkgconfig(libcurl)' \
  'pkgconfig(openssl)' 'pkgconfig(zlib)' 'pkgconfig(libpng)' 'pkgconfig(glesv2)'
if [[ $harbour == ON ]]; then
  zypper --non-interactive install --no-recommends file cpio
fi
if [[ $harbour == ON && ! -s "$WORK/harbour-validator/rpmvalidation.sh" ]]; then
  validator_commit=f4f085718c419cae10a1102f9e6b9894fcc25f29
  git init -q "$WORK/validator-source"
  git -C "$WORK/validator-source" -c fetch.fsckObjects=true fetch --depth=1 --no-tags \
    https://github.com/sailfishos/sdk-harbour-rpmvalidator.git "$validator_commit"
  test "$(git -C "$WORK/validator-source" rev-parse FETCH_HEAD)" = "$validator_commit"
  mkdir -p "$WORK/harbour-validator"
  git -C "$WORK/validator-source" archive "$validator_commit" | tar -xf - -C "$WORK/harbour-validator"
fi
python3 -m pip install --disable-pip-version-check --no-cache-dir \
  --prefix "$WORK/build-tools" cmake==3.31.10 ninja==1.13.2
export PYTHONPATH="$(find "$WORK/build-tools" -type d -name site-packages -print | paste -sd: -)${PYTHONPATH:+:$PYTHONPATH}"
c++ --version
cmake --version
ninja --version
python3 - <<'PY'
import subprocess
version = subprocess.check_output(['c++', '-dumpversion'], text=True).strip()
if int(version.split('.')[0]) < 13:
    raise SystemExit('The native source requires GCC 13 or newer.')
PY
python3 "$KIT/verify_source.py" "$WORK/source"
if [[ $# -lt 3 ]]; then
  cd "$WORK/source"
  bash configure.sh --skip-map-download --skip-generate-symbols --skip-generate-drules
fi
cd "$KIT"
for test in test_http_identity.py test_privacy_audit.py test_release_evidence.py test_release_advisories.py \
  test_review_collection.py test_rpm_headers.py test_verify_source.py \
  test_voice_runtime_help.py test_voice_pack_extract.py test_dependency_upgrade.py test_vendor_comaps.py test_package_permissions.py \
  test_mangrove.py test_saved_search.py test_map_updates.py test_map_resources.py test_driving_guidance.py test_area_guidance.py test_location_worker.py test_indoor_positioning.py test_indoor_compare.py test_here_credentials.py test_settings_navigation.py \
  test_offline_storage.py test_route_origin.py test_route_mode.py test_search_map_selection.py; do
  python3 "tests/$test"
done
if command -v dbus-run-session >/dev/null && command -v dbus-daemon >/dev/null; then
  python3 tests/test_gnss_source.py
else
  echo 'Private D-Bus test skipped because the builder lacks a session daemon.'
fi
if [[ $# -ge 3 ]]; then
  package=$3
  bash "$KIT/build.sh" "$WORK" "${@:3}"
else
  receipt=$(mktemp "$WORK/.atlasfish-package.XXXXXXXX")
  trap 'rm -f "$receipt"' EXIT
  ATLASFISH_PACKAGE_RECEIPT="$receipt" bash "$KIT/build.sh" "$WORK"
  package=$(cat "$receipt")
fi
python3 - "$KIT" "$OUTPUT" "$package" "$rpm_name" "$harbour" <<'PY'
from pathlib import Path
import hashlib,json,shutil,subprocess,sys,tempfile
work=Path('/work');kit,out=map(Path,sys.argv[1:3])
name = sys.argv[4]
harbour = sys.argv[5] == 'ON'
variant = ['--harbour'] if harbour else []
package = Path(sys.argv[3]).resolve(strict=True)
if package.parent != work or not (package/name).is_file():
    raise SystemExit('Could not locate the RPM from this build')
out.mkdir(exist_ok=True)
if harbour:
    validator = work/'harbour-validator'
    with (out/'harbour-validation.log').open('w') as report:
        command = ['bash', str(validator/'rpmvalidation.sh'), '--no-color',
                   '--config-dir', str(validator), str(package/name)]
        run = subprocess.run(command, cwd=work, stdout=report, stderr=subprocess.STDOUT)
    if run.returncode:
        print((out/'harbour-validation.log').read_text(), file=sys.stderr)
        raise SystemExit('Harbour validator rejected the package')
    shutil.copyfile(package/'harbour-sdk-libraries.json', out/'harbour-sdk-libraries.json')
    (out/'harbour-validation.sha256').write_text(hashlib.sha256((package/name).read_bytes()).hexdigest() + '\n')
with tempfile.TemporaryDirectory(prefix='voice-install-smoke-',dir=work) as smoke:
    subprocess.run(['python3',str(kit/'ci/check-voice-install.py'),'--stage',str(package/'stage'),
                    '--work',str(Path(smoke)/'work'),'--report',str(out/'voice-install-smoke.json'), *variant],check=True)
subprocess.run(['python3',str(kit/'review-updated.py'),'--online','--rpm',str(package/name), *variant],check=True)
with tempfile.TemporaryDirectory(prefix='release-review-',dir=out) as temporary:
    review=Path(temporary)/'atlasfish-1.0.10-release-review.zip'
    subprocess.run(['python3',str(kit/'collect_review.py'),'--rpm',str(package/name),
                    '--output',str(review), *variant],check=True)
    review.replace(out/review.name)
for report in (name,'final-rpm-headers.json',
               'final-rpm-privacy.json','dependency-security.json','updated-advisories.json'):
    shutil.copyfile(package/report,out/report)
checksum=hashlib.sha256((out/name).read_bytes()).hexdigest()
for report in ('final-rpm-headers.json','final-rpm-privacy.json','dependency-security.json','updated-advisories.json'):
    data=json.loads((out/report).read_text())
    if data.get('rpm_sha256')!=checksum:raise SystemExit('Release report checksum mismatch')
    if report.startswith('final-rpm') and data['findings']:raise SystemExit('Unresolved final RPM finding')
(out/(name+'.sha256')).write_text(checksum+'  '+name+'\n')
shutil.copyfile(work/'bootstrap-inputs.json',out/'bootstrap-inputs.json')
print('NATIVE RPM BUILD AND FINAL CHECKS: PASS',flush=True)
PY
python3 "$KIT/ci/verify-rpm-artifact.py" "$OUTPUT" "${audit_args[@]}"
