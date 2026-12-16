#!/bin/bash
set -eo pipefail
cd "$(dirname "$0")/.."
if [[ ! -x .venv/bin/autobuild || ! -x .venv/bin/cmake || ! -x .venv/bin/ninja ]]; then
  python3 -m venv .venv
  .venv/bin/python -m pip install cmake==3.31.10 ninja==1.13.2 autobuild==3.10.2 llsd==1.2.4
fi
source .venv/bin/activate
export AUTOBUILD_VARIABLES_FILE="$PWD/variables/variables"
source "$AUTOBUILD_VARIABLES_FILE"
# Keep local checkout paths out of diagnostics in distributed binaries.
export LL_BUILD="$LL_BUILD_DARWIN_RELEASEOS -ffile-prefix-map=$PWD=."
export AUTOBUILD="$PWD/.venv/bin/autobuild"
export AUTOBUILD_ADDRSIZE=64
build=build-darwin-arm64
export CLANG_MODULE_CACHE_PATH="$PWD/$build/ModuleCache"
cmake -S indra -B "$build" -G Ninja -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_BUILD_TYPE=Release -DPACKAGE=OFF -DLL_TESTS=OFF -DINSTALL_PROPRIETARY=OFF \
  -DVIEWER_CHANNEL="Black Dragon" -DUSE_BUGSPLAT=OFF
cmake --build "$build" --target blackdragon-bin --parallel "${CMAKE_BUILD_PARALLEL_LEVEL:-6}"
app="$build/newview/Black Dragon.app"
python scripts/verify-macos-arm64.py "$app"

# Run outside build-darwin-* so the viewer loads the packaged skin.
output="${BD_OUTPUT_DIR:-macOS-build}"
standalone="$output/Black Dragon.app"
mkdir -p "$output"
ditto "$app" "$standalone"
if [[ "${BD_DISTRIBUTION:-0}" == 1 ]]; then
  # The linker includes absolute object paths in its debug map even when
  # compiler diagnostics use relative files. Strip only our own binaries.
  plugin="$standalone/Contents/Resources/SLPlugin.app/Contents"
  for binary in "$standalone/Contents/MacOS/Black Dragon" \
                "$standalone/Contents/Frameworks/libllwebrtc.dylib" \
                "$plugin/MacOS/SLPlugin" "$plugin"/Frameworks/media_plugin_*.dylib; do
    strip -S -o "$output/stripped" "$binary"
    codesign --force --sign - "$output/stripped"
    mv "$output/stripped" "$binary"
    if LC_ALL=C grep -aqF "$PWD/" "$binary"; then
      echo "Unexpected local path in $binary" >&2
      exit 1
    fi
  done
fi
codesign --force --sign - "$standalone"/Contents/Frameworks/*.dylib
codesign --force --sign - "$standalone"
codesign --verify --strict "$standalone"
python scripts/verify-macos-arm64.py "$standalone"
echo "Built $PWD/$standalone"
