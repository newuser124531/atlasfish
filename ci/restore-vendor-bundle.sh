#!/usr/bin/env bash
# Restore the exact vendor bundle also shipped in the 1.0.8 release.
set -euo pipefail
kit=$(cd "$(dirname "$0")/.." && pwd -P)
archive="$kit/vendor/comaps-sailfish-source.tar"
lock=comaps-sailfish-source.sha256
if [[ -f "$archive" ]]; then
  (cd "$kit/vendor" && shasum -a 256 -c "$lock")
  exit
fi

asset=atlasfish-1.0.8-source.zip
digest=fb9a5012e16a3f27994bdc24873cd4e68a11a80e576185db984611e3da3babfb
repo=newuser124531/harbour-atlas
scratch=$(mktemp -d "$kit/vendor/.restore.XXXXXXXX")
trap 'rm -rf -- "$scratch"' EXIT
source_zip="$HOME/Downloads/$asset"

if ! printf '%s  %s\n' "$digest" "$source_zip" | shasum -a 256 -c - >/dev/null 2>&1; then
  echo 'Downloading the pinned CoMaps source bundle from the AtlasFish 1.0.8 release.'
  source_zip="$scratch/$asset"
  if ! curl --fail --location --retry 2 --silent --show-error \
      "https://github.com/$repo/releases/download/v1.0.8/$asset" -o "$source_zip"; then
    gh release download v1.0.8 --repo "$repo" --pattern "$asset" --output "$source_zip" --clobber
  fi
fi
printf '%s  %s\n' "$digest" "$source_zip" | shasum -a 256 -c -
python3 - "$source_zip" "$scratch/comaps-sailfish-source.tar" <<'PY'
import shutil
import sys
from zipfile import ZipFile

with ZipFile(sys.argv[1]) as archive:
    with archive.open("atlasfish-1.0.8/vendor/comaps-sailfish-source.tar") as source:
        with open(sys.argv[2], "xb") as target:
            shutil.copyfileobj(source, target)
PY
cp "$kit/vendor/$lock" "$scratch/$lock"
(cd "$scratch" && shasum -a 256 -c "$lock")
mv "$scratch/comaps-sailfish-source.tar" "$archive"
