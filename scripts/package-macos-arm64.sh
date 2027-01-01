#!/bin/bash
# Build a fresh standalone copy without modifying the developer's running app.
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(<indra/newview/BD_VERSION.txt)
revision="${1:-1}"
[[ "$revision" =~ ^[1-9][0-9]*$ ]] || { echo "Expected a positive Mac build number" >&2; exit 1; }
name="Black-Dragon-$version-macOS-arm64-$revision.dmg"
output="${BD_PACKAGE_DIR:-macOS-build}"
mkdir -p "$output"
output=$(cd "$output" && pwd)
if [[ -e "$output/$name" ]]; then
    echo "Already exists: $name. Choose a new build number." >&2
    exit 1
fi
staging=$(mktemp -d "$output/.package.XXXXXXXX")
trap 'rm -rf "$staging"' EXIT
mkdir "$staging/image"
BD_DISTRIBUTION=1 BD_OUTPUT_DIR="$staging/image" ./scripts/build-macos-arm64.sh
ln -s /Applications "$staging/image/Applications"
cp LICENSE "$staging/image/License.txt"
cp doc/macos-install.txt "$staging/image/Install.txt"
hdiutil create -srcfolder "$staging/image" -volname "Black Dragon $version" \
    -fs HFS+ -format UDZO "$staging/$name"
hdiutil verify "$staging/$name"
mv "$staging/$name" "$output/"
cd "$output"
shasum -a 256 "$name" > "$name.sha256"
shasum -a 256 -c "$name.sha256"
