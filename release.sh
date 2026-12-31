#!/usr/bin/env bash
# Starts a release of Eliz: the compiler and the VS Code extension, with one version.
#
#   ./release.sh 0.3.0
#
# It sets the version, commits that as "Release 0.3.0", tags it v0.3.0 and pushes both. Pushing the
# tag is what starts .github/workflows/release.yml, which builds and tests eliz on macOS, Linux and
# Windows, then puts the downloads and the extension on GitHub Releases. Nothing is released
# without running this.
set -euo pipefail
cd "$(dirname "$0")"

version=${1:-}
if ! [[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "usage: ./release.sh X.Y.Z" >&2
    exit 1
fi
tag="v$version"

fail() {
    echo "$1" >&2
    exit 1
}

# true when version $1 is higher than version $2
is_newer() {
    [ "$1" != "$2" ] && [ "$(printf '%s\n%s\n' "$1" "$2" | sort -V | tail -1)" = "$1" ]
}

compiler_version=$(sed -nE 's/^project\(eliz VERSION ([0-9.]+).*/\1/p' CMakeLists.txt)
extension_version=$(sed -nE 's/^    "version": "([0-9.]+)",/\1/p' editors/vscode/package.json)

[ "$(git branch --show-current)" = main ] || fail "Releases are made from main."
git fetch --quiet origin main --tags
git rev-parse --quiet --verify "refs/tags/$tag" >/dev/null && fail "$tag already exists."
[ "$(git rev-list --count HEAD..origin/main)" = 0 ] || fail "origin/main has commits this branch doesn't. Pull first."
is_newer "$version" "$compiler_version" || fail "$version isn't newer than the compiler's version, $compiler_version."
is_newer "$version" "$extension_version" || fail "$version isn't newer than the extension's version, $extension_version."
if ! git diff --quiet HEAD -- CMakeLists.txt editors/vscode/package.json editors/vscode/CHANGELOG.md; then
    fail "CMakeLists.txt, or the extension's package.json or CHANGELOG.md, has changes that aren't committed."
fi

echo "This will release $tag (compiler $compiler_version, extension $extension_version until now)."
git log --oneline "$(git describe --tags --abbrev=0 2>/dev/null || git rev-list --max-parents=0 HEAD)..HEAD" | head -20
if ! git diff --quiet HEAD; then
    echo "Uncommitted changes aren't part of it."
fi
read -r -p "Release $tag? [y/N] " answer
[ "$answer" = y ] || [ "$answer" = Y ] || fail "Nothing done."

sed -i.bak -E "s/^project\(eliz VERSION [0-9.]+/project(eliz VERSION $version/" CMakeLists.txt
sed -i.bak -E "s/^    \"version\": \"[0-9.]+\",/    \"version\": \"$version\",/" editors/vscode/package.json
sed -i.bak -E "s/^## Unreleased$/## $version/" editors/vscode/CHANGELOG.md
rm -f CMakeLists.txt.bak editors/vscode/package.json.bak editors/vscode/CHANGELOG.md.bak
(cd editors/vscode && npm install --package-lock-only --silent)

git add CMakeLists.txt editors/vscode/package.json editors/vscode/package-lock.json editors/vscode/CHANGELOG.md
git commit --quiet -m "Release $version"
git tag -a "$tag" -m "Eliz $version"
git push --quiet origin main "$tag"

echo "Pushed $tag. The builds are at https://github.com/GladyKilekwa/eliz-lang/actions"
