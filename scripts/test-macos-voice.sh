#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
clang++ -std=c++20 -framework Foundation -framework AVFoundation -framework AudioToolbox \
    -framework CoreAudio indra/newview/tests/bdvoice_test.mm -o "$out/voice"
"$out/voice"
