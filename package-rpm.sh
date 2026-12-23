#!/usr/bin/env bash
# Finalize a staged AtlasFish package without compiling the application.
set -euo pipefail
umask 077
unset PYTHONOPTIMIZE
if [[ $# -ne 4 && ( $# -ne 5 || $5 != --existing-rpm ) ]]; then
  echo 'Usage: bash package-rpm.sh WORK PACKAGE INPUT_STAMP MARKERS [--existing-rpm]' >&2
  exit 1
fi
WORK=$(cd "$1" && pwd)
PKG=$(cd "$2" && pwd)
STAMP=$3
MARKERS=$4
KIT=$(cd "$(dirname "$0")" && pwd)
export PATH="$WORK/build-tools/bin:$PATH"
source "$KIT/ci/package-layout.sh"
cd "$PKG"
p="$PWD/rpmbuild/RPMS/aarch64/$rpm_name"
if [[ $# -eq 4 ]]; then
  python3 "$KIT/package_permissions.py" "$PWD/stage" "${audit_args[@]}"
  python3 "$KIT/privacy_audit.py" "$PWD/stage" --mode stage --markers-file "$MARKERS" --fail-hard > payload-privacy.json
  mkdir -p rpmbuild/{BUILD,BUILDROOT,RPMS,SOURCES,SPECS,SRPMS}
  spec="$WORK/source/atlasfish-dev/atlasfish.spec"
  rpm_args=()
  if [[ $harbour == ON ]]; then
    spec="$WORK/source/atlasfish-dev/harbour-atlasfish.spec"
    # Harbour accepts the unversioned D-Bus and LZMA SONAME requirements.
    # Check their exact symbol versions in the SDK before omitting only
    # these three automatically generated RPM capabilities.
    sdk_symbols=('libdbus-1.so.3(LIBDBUS_1_3)(64bit)'
                 'liblzma.so.5(XZ_5.0)(64bit)' 'liblzma.so.5(XZ_5.2)(64bit)')
    requires_filter=$(cat harbour-private-requires.txt)
    for capability in "${sdk_symbols[@]}"; do
      rpm -q --whatprovides "$capability" >/dev/null
      pattern=${capability//./[.]}
      pattern=${pattern//\(/[(]}
      pattern=${pattern//\)/[)]}
      requires_filter+="|^${pattern}$"
    done
    rpm_args=(--undefine vendor --define "atlasfish_private_requires $requires_filter"
              --define "atlasfish_harbour_license $(cat harbour-licence.txt)")
  fi
  rpmbuild -bb "${rpm_args[@]}" --define "_topdir $PWD/rpmbuild" --define "atlasfish_stage $PWD/stage" --define "_buildhost atlasfish-build" "$spec"
else
  rpm -K "$p"
  python3 "$KIT/privacy_audit.py" "$PWD/stage" --mode stage --markers-file "$MARKERS" --fail-hard > payload-privacy.json
fi
if [[ $harbour == ON ]]; then
  requirements=$(rpm -qp --qf '[%{REQUIRES}\n]' "$p")
  for dependency in libdbus-1.so.3 liblzma.so.5; do
    if ! grep -Fxq "$dependency()(64bit)" <<< "$requirements"; then
      printf 'Missing Harbour platform dependency: %s\n' "$dependency" >&2
      exit 1
    fi
  done
fi
identity=$(rpm -qp --qf '%{NAME}-%{VERSION}-%{RELEASE}.%{ARCH}.rpm' "$p")
if [[ "$identity" != "${p##*/}" ]]; then
  printf 'RPM identity mismatch. Expected %s, found %s.\n' "${p##*/}" "$identity" >&2
  exit 1
fi
if python3 "$KIT/audit_rpm_headers.py" "$p" --markers-file "$MARKERS" "${audit_args[@]}" --fail-hard > final-rpm-headers.json; then
  :
else
  status=$?
  echo 'Final RPM header check failed. Report: final-rpm-headers.json' >&2
  cat final-rpm-headers.json >&2
  exit "$status"
fi
rpm -qpl "$p" > rpm-files.txt
rpm -qp --qf '[%{FILENAMES}\t%{FILEMODES:perms}\t%{FILEUSERNAME}\t%{FILEGROUPNAME}\n]' "$p" > rpm-permissions.txt
# Fail the build before publishing if the RPM would reinstall the original bug.
if ! grep -Fxq "/$app_rel/voice/catalogue.json"$'\t-rw-r--r--\troot\troot' rpm-permissions.txt; then
  echo 'RPM voice catalogue permissions are incorrect; refusing to publish.' >&2; exit 1
fi
# Scan the actual final RPM, not just the pre-strip staging directory.
if python3 "$KIT/audit_payload.py" "$p" --markers-file "$MARKERS" "${audit_args[@]}" --fail-hard > final-rpm-privacy.json; then
  :
else
  status=$?
  echo 'Final RPM payload check failed. Report: final-rpm-privacy.json' >&2
  cat final-rpm-privacy.json >&2
  exit "$status"
fi
python3 "$KIT/dependency_evidence.py" "$PWD/stage" "$p" > dependency-evidence.json
python3 "$KIT/dependency_upgrade.py" bind "$WORK/source" --output "$PWD/dependency-security.json" --rpm "$p"
rpm -qp --scripts "$p" > rpm-scriptlets.txt
if [ -s rpm-scriptlets.txt ]; then echo 'Unexpected package scriptlets; review required.' >&2; exit 1; fi
# Inherited-source audit and managed source snapshot are local evidence, not public release assets.
python3 "$KIT/source_evidence.py" "$WORK/source" "$PWD" --identity "$WORK/http-identity-054-$STAMP.json" --voice-lock "$KIT/voice-assets.lock.json" --markers-file "$MARKERS"
python3 "$KIT/collect_build_inputs.py" "$WORK/source" "$WORK/build" "$PWD" --markers-file "$MARKERS" "${audit_args[@]}"
cp "$WORK/source/comapsfish-dev/integration.json" integration.json
cp "$WORK/source-privacy-054-$STAMP.json" source-privacy.json
cp "$WORK/http-identity-054-$STAMP.json" http-identity.json
cp "$WORK/sdk-packages-054-$STAMP.txt" sdk-packages.txt
cp "$WORK/cdn-audit-054-$STAMP.txt" cdn-audit.txt
find stage -type f | sort > staged-files.txt
cp "$p" "$rpm_name"

printf 'Build output: %s\n' "$PKG"
