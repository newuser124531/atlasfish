#!/usr/bin/env bash
# Build the verified source bundle locally and publish the Harbour prerelease.
set -euo pipefail
export ATLASFISH_HARBOUR=1 PYTHONDONTWRITEBYTECODE=1 GH_HOST=github.com GIT_TERMINAL_PROMPT=0
export GIT_AUTHOR_NAME=newuser124531 GIT_COMMITTER_NAME=newuser124531
export GIT_AUTHOR_EMAIL=362872423+newuser124531@users.noreply.github.com
export GIT_COMMITTER_EMAIL="$GIT_AUTHOR_EMAIL"
unset ATLASFISH_MANGROVE_CLIENT_ID PYTHONOPTIMIZE
kit=$(cd "$(dirname "$0")/.." && pwd -P)
work=$(dirname "$kit")
source "$kit/ci/package-layout.sh"
repo=newuser124531/atlasfish
remote=https://github.com/$repo.git
tag=v$version
ref=refs/tags/$tag
base=ab6f2fb53082245852a2376604370fe7aa92e1b7
main=refs/heads/main
source_zip=atlasfish-$version-source.zip
out="$work/build/output"
state="$work/publisher"
image=sha256:3238a8434d0c678a3865ea38f2e55c78cca1d86e8deb9a07c0603cb314787008

stop() { printf '%s\n' "$*" >&2; exit 1; }
for tool in git gh docker python3 shasum; do
  command -v "$tool" >/dev/null || stop "Missing command: $tool"
done
[[ "$(gh api user --jq .login)" == newuser124531 ]] || stop "Select GitHub account newuser124531."
case "${ATLASFISH_RELEASE_VISIBILITY:-}" in
  private) private=true ;;
  public) private=false ;;
  *) stop "Set ATLASFISH_RELEASE_VISIBILITY to the intended GitHub visibility (private or public)." ;;
esac
check_repository() {
  local identity
  identity=$(gh api "repos/$repo" --jq '[.id, .private, .default_branch, .permissions.push] | @tsv')
  [[ "$identity" == $'1494561472\t'"$private"$'\tmain\ttrue' ]] ||
    stop "Unexpected repository identity, visibility, branch, or write access."
}
check_repository
[[ "$(docker image inspect --format '{{.Id}}' "$image")" == "$image" ]] || stop "The pinned Sailfish image is unavailable."

mkdir -p "$state"
if [[ ! -d "$state/git/objects" ]]; then
  git init --bare -q "$state/git"
fi
atlas_git() {
  git -C "$kit" --git-dir="$state/git" --work-tree="$kit" \
    -c core.bare=false -c core.hooksPath=/dev/null -c commit.gpgSign=false \
    -c credential.helper= -c 'credential.helper=!gh auth git-credential' \
    -c fetch.fsckObjects=true -c push.followTags=false "$@"
}
expected=
if [[ -s "$state/source-commit.txt" ]]; then
  expected=$(cat "$state/source-commit.txt")
  [[ "$expected" =~ ^[0-9a-f]{40}$ ]] || stop "Invalid saved release commit."
fi

check_main() {
  local main_row
  main_row=$(atlas_git ls-remote --exit-code --refs "$remote" "$main")
  remote_head="${main_row%%$'\t'*}"
  [[ "$remote_head" == "$base" || ( -n "$expected" && "$remote_head" == "$expected" ) ]] ||
    stop "GitHub main differs from the reviewed release base."
}
check_tag() {
  local code
  tag_exists=false
  if remote_tag=$(atlas_git ls-remote --exit-code --refs "$remote" "$ref"); then
    [[ -n "$expected" && "${remote_tag%%$'\t'*}" == "$expected" ]] ||
      stop "$tag points to a different commit."
    tag_exists=true
  else
    code=$?
    [[ "$code" == 2 ]] || return "$code"
  fi
}
release_state() {
  if gh release view "$tag" --repo "$repo" --json isPrerelease,isDraft \
    --jq 'if .isDraft then "draft" elif .isPrerelease then "prerelease" else "stable" end' \
    2> "$state/release-error"; then
    return
  fi
  grep -Eiq 'release not found|HTTP 404' "$state/release-error" ||
    { cat "$state/release-error" >&2; return 1; }
  printf '%s\n' absent
}

check_main
check_tag
current_release=$(release_state)
[[ "$current_release" != stable ]] || stop "$tag already exists as a stable release."
[[ "$current_release" == absent || "$tag_exists" == true ]] ||
  stop "A release for $tag already exists without the expected tag."
if ! atlas_git cat-file -e "$base^{tree}" 2>/dev/null; then
  atlas_git fetch --no-tags --depth=1 "$remote" "$base"
  [[ "$(atlas_git rev-parse FETCH_HEAD)" == "$base" ]] || stop "Unexpected base commit."
fi
python3 "$kit/audit_provenance.py"
bash "$kit/ci/restore-vendor-bundle.sh"
python3 "$kit/release_vendor.py" "$kit"

# Keep the source archive in the release asset and commit its checksum.
atlas_git read-tree "$base"
atlas_git check-ignore -q vendor/comaps-sailfish-source.tar ||
  stop "The vendor archive must be excluded from the Git commit."
atlas_git add -A -- .
tree=$(atlas_git write-tree)
if [[ -z "$expected" ]]; then
  expected=$(printf '%s\n' 'Release Newuser Atlas 1.0.9' | atlas_git commit-tree "$tree" -p "$base")
  atlas_git update-ref "refs/heads/release-$tag" "$expected"
  printf '%s\n' "$expected" > "$state/source-commit.txt"
fi
committer=$(atlas_git show -s --format='%an|%ae|%cn|%ce' "$expected")
[[ "$(atlas_git rev-parse "$expected^{tree}")" == "$tree" &&
   "$(atlas_git rev-parse "$expected^")" == "$base" &&
   "$committer" == "$GIT_AUTHOR_NAME|$GIT_AUTHOR_EMAIL|$GIT_COMMITTER_NAME|$GIT_COMMITTER_EMAIL" ]] ||
  stop "Saved release source or commit metadata differs."

bash "$kit/ci/build-local.sh"
cmp "$kit/release-payload.json" "$work/build/kit/release-payload.json"
python3 "$kit/ci/verify-rpm-artifact.py" --harbour "$out"

stage=$(mktemp -d "$work/harbour-release.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
atlas_git archive --format=zip --prefix="atlasfish-$version/" -o "$stage/$source_zip" "$expected"
python3 "$kit/release_vendor.py" "$kit" --append-to "$stage/$source_zip"
cp "$out/$rpm_name" "$out/$rpm_name.sha256" "$out/harbour-sdk-libraries.json" "$stage/"
(cd "$stage" && shasum -a 256 -c "$rpm_name.sha256" &&
  shasum -a 256 "$rpm_name" "$rpm_name.sha256" "$source_zip" harbour-sdk-libraries.json > SHA256SUMS)

check_repository
check_main
check_tag
if [[ "$remote_head" == "$base" ]]; then
  if [[ "$tag_exists" == false ]]; then
    atlas_git push --atomic "$remote" "$expected:$main" "$expected:$ref"
  else
    atlas_git push "$remote" "$expected:$main"
  fi
elif [[ "$tag_exists" == false ]]; then
  atlas_git push "$remote" "$expected:$ref"
fi
check_tag
[[ "$tag_exists" == true ]] || stop "Release tag could not be verified."
current_release=$(release_state)
case "$current_release" in
  absent)
    gh release create "$tag" --repo "$repo" --verify-tag --draft --prerelease --latest=false \
      --title "Newuser Atlas $version" --notes-file "$kit/RELEASE_NOTES.md"
    current_release=draft
    ;;
  draft|prerelease) ;;
  *) stop "$tag already exists as a stable release." ;;
esac

assets=("$rpm_name" "$rpm_name.sha256" "$source_zip" harbour-sdk-libraries.json SHA256SUMS)
printf '%s\n' "${assets[@]}" | LC_ALL=C sort > "$stage/expected"
names=$(gh release view "$tag" --repo "$repo" --json assets --jq '.assets[].name')
for asset in "${assets[@]}"; do
  if ! grep -Fxq -- "$asset" <<< "$names"; then
    [[ "$current_release" == draft ]] || stop "Published prerelease is missing $asset."
    gh release upload "$tag" "$stage/$asset" --repo "$repo"
  fi
done
gh release view "$tag" --repo "$repo" --json assets --jq '.assets[].name' |
  LC_ALL=C sort | cmp - "$stage/expected"
mkdir "$stage/verified"
gh release download "$tag" --repo "$repo" --dir "$stage/verified"
for asset in "${assets[@]}"; do
  cmp "$stage/$asset" "$stage/verified/$asset"
done
(cd "$stage/verified" && shasum -a 256 -c SHA256SUMS)
check_tag
[[ "$tag_exists" == true ]] || stop "Release tag is missing."
if [[ "$current_release" == draft ]]; then
  check_repository
  [[ "$(release_state)" == draft ]] || stop "GitHub release state changed during verification."
  gh release edit "$tag" --repo "$repo" --verify-tag --draft=false --prerelease --latest=false
fi
[[ "$(release_state)" == prerelease ]] || stop "GitHub did not report a published prerelease."
gh release view "$tag" --repo "$repo" --json url --jq .url
printf 'Verified local Harbour RPM at %s/%s\n' "$out" "$rpm_name"
