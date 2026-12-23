#!/usr/bin/env bash
# Build the reviewed Harbour tree and publish its exact RPM through a GitHub draft.
set -euo pipefail
export ATLASFISH_HARBOUR=1 PYTHONDONTWRITEBYTECODE=1 GH_HOST=github.com GIT_TERMINAL_PROMPT=0
unset ATLASFISH_MANGROVE_CLIENT_ID PYTHONOPTIMIZE
kit=$(cd "$(dirname "$0")/.." && pwd)
work=$(dirname "$kit")
source "$kit/ci/package-layout.sh"
repo=newuser124531/atlasfish
remote=https://github.com/$repo.git
tag=v$version
ref=refs/tags/$tag
base_ref=refs/tags/v1.0.3
base=030050a1c429b01bfaefb1b74116470fcaabe3c6
main_ref=refs/heads/main
upstream_main=refs/remotes/origin/main
source_zip=atlasfish-$version-source.zip
publisher="$work/publisher"
build="$work/build"
out="$build/output"

stop() { printf '%s\n' "$*" >&2; exit 1; }
for tool in git gh docker python3 shasum; do
  command -v "$tool" >/dev/null || stop "Missing command: $tool"
done
test -s "$publisher/atlasfish.bundle" || stop 'Use the complete Harbour maintainer ZIP.'
expected=$(cat "$publisher/source-commit.txt")
[[ "$expected" =~ ^[0-9a-f]{40}$ ]] || stop 'Invalid source commit.'
[[ "$(gh api "repos/$repo" --jq '.permissions.push')" == true ]] ||
  stop "The active GitHub account needs write access to $repo."

stage=$(mktemp -d "$work/harbour-release.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
git init --bare -q "$stage/git"
git_cmd=(git --git-dir="$stage/git" -c credential.helper= -c 'credential.helper=!gh auth git-credential'
         -c fetch.fsckObjects=true -c push.followTags=false)
"${git_cmd[@]}" fetch --no-tags "$remote" "$base_ref:$base_ref" "$main_ref:$upstream_main"
[[ "$("${git_cmd[@]}" rev-parse "$base_ref^{commit}")" == "$base" ]] || stop 'Unexpected v1.0.3 base tag.'
"${git_cmd[@]}" bundle verify "$publisher/atlasfish.bundle"
"${git_cmd[@]}" fetch --no-tags "$publisher/atlasfish.bundle" HEAD
[[ "$("${git_cmd[@]}" rev-parse FETCH_HEAD)" == "$expected" ]] || stop 'Unexpected source commit.'
"${git_cmd[@]}" merge-base --is-ancestor "$base" "$expected" || stop 'Unexpected release ancestry.'
"${git_cmd[@]}" show "$expected:release-payload.json" | cmp - "$kit/release-payload.json"

check_main() {
  "${git_cmd[@]}" fetch --no-tags "$remote" "$main_ref:$upstream_main"
  if "${git_cmd[@]}" merge-base --is-ancestor "$expected" "$upstream_main"; then
    advance_main=false
  elif "${git_cmd[@]}" merge-base --is-ancestor "$upstream_main" "$expected"; then
    advance_main=true
  else
    stop 'GitHub main has changes outside this release history.'
  fi
}

check_tag() {
  local status
  if "${git_cmd[@]}" ls-remote --exit-code --refs "$remote" "$ref" > "$stage/tag"; then
    [[ "$(cut -f1 "$stage/tag")" == "$expected" ]] || stop "$tag points to another commit."
  else
    status=$?
    [[ "$status" == 2 ]] || exit "$status"
  fi
}
release_state() {
  if gh release view "$tag" --repo "$repo" --json isPrerelease,isDraft \
    --jq 'if .isPrerelease then "prerelease" elif .isDraft then "draft" else "published" end' \
    > "$stage/state" 2> "$stage/error"; then
    cat "$stage/state"
  else
    grep -Eiq 'release not found|HTTP 404' "$stage/error" || { cat "$stage/error" >&2; exit 1; }
    printf '%s\n' absent
  fi
}
check_tag
check_main
state=$(release_state)
[[ "$state" != prerelease ]] || stop "$tag already exists as a prerelease."

python3 - "$kit" <<'PY'
import hashlib
import json
from pathlib import Path
import sys

kit = Path(sys.argv[1])
for name, digest in json.loads((kit/'release-payload.json').read_text())['sha256'].items():
    path = kit/name
    if path.is_symlink() or hashlib.sha256(path.read_bytes()).hexdigest() != digest:
        raise SystemExit('Source archive checksum differs: ' + name)
PY
python3 "$kit/audit_provenance.py"
if ! cmp -s "$kit/release-payload.json" "$build/kit/release-payload.json" ||
   [[ ! -s "$out/$rpm_name" ]] ||
   ! python3 "$kit/ci/verify-rpm-artifact.py" --harbour "$out"; then
  bash "$kit/ci/build-phone-test.sh" "$build"
fi
cmp "$kit/release-payload.json" "$build/kit/release-payload.json"
python3 "$kit/ci/verify-rpm-artifact.py" --harbour "$out"

"${git_cmd[@]}" archive --format=zip --prefix="atlasfish-$version/" -o "$stage/$source_zip" "$expected"
cp "$out/$rpm_name" "$out/$rpm_name.sha256" "$out/harbour-sdk-libraries.json" "$stage/"
(cd "$stage" && shasum -a 256 -c "$rpm_name.sha256" &&
  shasum -a 256 "$rpm_name" "$rpm_name.sha256" "$source_zip" harbour-sdk-libraries.json > SHA256SUMS)

check_tag
check_main
push_refs=()
if [[ "$advance_main" == true ]]; then
  push_refs+=("$expected:$main_ref")
fi
if [[ ! -s "$stage/tag" ]]; then
  push_refs+=("$expected:$ref")
fi
if (( ${#push_refs[@]} )); then
  "${git_cmd[@]}" push --atomic "$remote" "${push_refs[@]}"
fi
check_tag
[[ -s "$stage/tag" ]] || stop 'Release tag could not be verified.'
state=$(release_state)
case "$state" in
  absent)
    gh release create "$tag" --repo "$repo" --verify-tag --draft --latest=false \
      --title "AtlasFish $version" --notes-file "$kit/RELEASE_NOTES.md"
    state=draft
    ;;
  draft|published) ;;
  *) stop "$tag already exists as a prerelease." ;;
esac

assets=("$rpm_name" "$rpm_name.sha256" "$source_zip" harbour-sdk-libraries.json SHA256SUMS)
printf '%s\n' "${assets[@]}" | LC_ALL=C sort > "$stage/expected"
names=$(gh release view "$tag" --repo "$repo" --json assets --jq '.assets[].name')
for asset in "${assets[@]}"; do
  if ! grep -Fxq -- "$asset" <<< "$names"; then
    [[ "$state" == draft ]] || stop "Published release is missing $asset."
    gh release upload "$tag" "$stage/$asset" --repo "$repo"
  fi
done
gh release view "$tag" --repo "$repo" --json assets --jq '.assets[].name' | LC_ALL=C sort | cmp - "$stage/expected"
mkdir "$stage/verified"
gh release download "$tag" --repo "$repo" --dir "$stage/verified"
for asset in "${assets[@]}"; do
  cmp "$stage/$asset" "$stage/verified/$asset"
done
(cd "$stage/verified" && shasum -a 256 -c SHA256SUMS)
check_tag
[[ -s "$stage/tag" ]] || stop 'Release tag is missing.'
if [[ "$state" == draft ]]; then
  [[ "$(release_state)" == draft ]] || stop 'GitHub release state changed during verification.'
  gh release edit "$tag" --repo "$repo" --verify-tag --draft=false --prerelease=false --latest
fi
[[ "$(release_state)" == published ]] || stop 'GitHub did not report a published stable release.'
gh release view "$tag" --repo "$repo" --json url --jq .url
printf 'Verified local RPM: %s/%s\n' "$out" "$rpm_name"
