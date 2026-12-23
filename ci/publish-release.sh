#!/usr/bin/env bash
# Build locally, advance main to the reviewed source and publish a verified stable release.
set -euo pipefail
export PYTHONDONTWRITEBYTECODE=1 GH_HOST=github.com GIT_TERMINAL_PROMPT=0
unset ATLASFISH_MANGROVE_CLIENT_ID PYTHONOPTIMIZE
kit=$(cd "$(dirname "$0")/.." && pwd)
work=$(dirname "$kit")
version=0.6.0-10
tag=v$version
base=acfe2a52c99c41908b26cc5f09e2ef164c9c6504
repo=newuser124531/atlasfish
remote=https://github.com/$repo.git
rpm=atlasfish-$version.aarch64.rpm
source_zip=atlasfish-$version-source.zip
bundle="$work/publisher/atlasfish.bundle"
update_bundle="$work/publisher/review-session-update.bundle"
out="$work/build/output"

stop() { printf '%s\n' "$*" >&2; exit 1; }
[[ -f "$bundle" && -f "$work/publisher/source-commit.txt" ]] ||
  stop "Extract the maintainer ZIP with its adjacent publisher directory."
expected=$(cat "$work/publisher/source-commit.txt")
[[ "$expected" =~ ^[0-9a-f]{40}$ ]] || stop "Invalid source commit."
[[ "$(gh api "repos/$repo" --jq '.permissions.push')" == true ]] ||
  stop "The active GitHub account needs write access to $repo."

# Use a private staging directory outside the Docker mount. Do not reuse any
# user checkout or change a branch, Git identity, credential store or remote.
stage=$(mktemp -d "$work/release.XXXXXXXX")
git init --bare --quiet "$stage/git"
git_cmd=(git --git-dir="$stage/git" -c credential.helper= -c 'credential.helper=!gh auth git-credential'
         -c fetch.fsckObjects=true -c push.followTags=false)
base_ref=refs/tags/v0.6.0-8
main_ref=refs/heads/main
tracking_ref=refs/remotes/origin/main
"${git_cmd[@]}" fetch --no-tags "$remote" "$base_ref:$base_ref" "$main_ref:$tracking_ref"
[[ "$("${git_cmd[@]}" rev-parse "$base_ref^{commit}")" == "$base" ]] || stop "Unexpected base tag."
"${git_cmd[@]}" bundle verify "$bundle"
"${git_cmd[@]}" fetch --no-tags "$bundle" HEAD
if [[ -f "$update_bundle" ]]; then
  # The update ZIP adds the commits following the original 0.6.0-9 kit.
  original=8133e5d2986b7a4f3476d30defef849d2ac7c40f
  [[ "$("${git_cmd[@]}" rev-parse FETCH_HEAD)" == "$original" ]] || stop "Unexpected recovery base."
  "${git_cmd[@]}" bundle verify "$update_bundle"
  "${git_cmd[@]}" fetch --no-tags "$update_bundle" HEAD
  "${git_cmd[@]}" merge-base --is-ancestor "$original" "$expected" || stop "Unexpected update ancestry."
fi
[[ "$("${git_cmd[@]}" rev-parse FETCH_HEAD)" == "$expected" ]] || stop "Unexpected source commit."
"${git_cmd[@]}" merge-base --is-ancestor "$base" "$expected" || stop "Unexpected release ancestry."
"${git_cmd[@]}" merge-base --is-ancestor "$tracking_ref" "$expected" ||
  stop "GitHub main has advanced outside this release. Review its new commits before publishing."
"${git_cmd[@]}" show "$expected:release-payload.json" | cmp - "$kit/release-payload.json"

# A missing tag is safe to create after the build. A different tag or a failed
# network request must never be mistaken for an unpublished version.
check_tag() {
  local status
  if "${git_cmd[@]}" ls-remote --exit-code --refs "$remote" "refs/tags/$tag" > "$stage/tag"; then
    [[ "$(cut -f1 "$stage/tag")" == "$expected" ]] || stop "$tag already points to a different commit."
  else
    status=$?
    [[ "$status" == 2 ]] || exit "$status"
  fi
}
check_tag
python3 "$kit/audit_provenance.py"
bash "$kit/ci/build-local.sh"
python3 "$kit/ci/verify-rpm-artifact.py" "$out"
cmp "$work/build/kit/release-payload.json" "$kit/release-payload.json"

# The public archive comes exclusively from the tagged tree. Build logs,
# private review material and the maintainer bundle stay outside it.
"${git_cmd[@]}" archive --format=zip --prefix="atlasfish-$version/" --output="$stage/$source_zip" "$expected"
cp "$out/$rpm" "$out/$rpm.sha256" "$stage/"
(cd "$stage" && shasum -a 256 -c "$rpm.sha256" && shasum -a 256 "$rpm" "$rpm.sha256" "$source_zip" > SHA256SUMS)
# A normal atomic push requires a fast-forward of main and updates neither
# ref if the branch or tag conflicts.
refs=("$expected:$main_ref")
if [[ ! -s "$stage/tag" ]]; then
  refs+=("$expected:refs/tags/$tag")
fi
"${git_cmd[@]}" push --atomic "$remote" "${refs[@]}"
check_tag
[[ -s "$stage/tag" ]] || stop "Could not verify the published tag."

if ! gh release view "$tag" --repo "$repo" --json isDraft > "$stage/state" 2> "$stage/error"; then
  grep -Eiq 'release not found|HTTP 404' "$stage/error" || { cat "$stage/error" >&2; exit 1; }
  gh release create "$tag" --repo "$repo" --verify-tag --draft --prerelease=false \
    --title "AtlasFish $version" --notes-file "$kit/RELEASE_NOTES.md"
fi
state=$(gh release view "$tag" --repo "$repo" --json isPrerelease,isDraft \
  --jq 'if .isPrerelease then "prerelease" elif .isDraft then "draft" else "published" end')
[[ "$state" == draft || "$state" == published ]] || stop "This version already exists as a prerelease."

# Resume an interrupted draft without overwriting any asset. A published
# stable release is read-only, even when a local rebuild produces different bytes.
assets=("$rpm" "$rpm.sha256" "$source_zip" SHA256SUMS)
printf '%s\n' "${assets[@]}" | LC_ALL=C sort > "$stage/expected"
names=$(gh release view "$tag" --repo "$repo" --json assets --jq '.assets[].name')
for asset in "${assets[@]}"; do
  if ! grep -Fxq -- "$asset" <<< "$names"; then
    [[ "$state" == draft ]] || stop "Missing asset on published release: $asset"
    gh release upload "$tag" --repo "$repo" "$stage/$asset"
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
[[ -s "$stage/tag" ]] || stop "Missing release tag."
if [[ "$state" == draft ]]; then
  gh release edit "$tag" --repo "$repo" --verify-tag --draft=false --prerelease=false --latest \
    --title "AtlasFish $version" --notes-file "$kit/RELEASE_NOTES.md"
fi
gh release view "$tag" --repo "$repo" --json url,isPrerelease,isDraft \
  --jq 'select((.isPrerelease or .isDraft) | not) | .url' | grep -F "https://github.com/$repo/releases/tag/$tag"
printf 'Verified %s. In Harpoon, open AtlasFish, choose Check now, then Update.\n' "$tag"
