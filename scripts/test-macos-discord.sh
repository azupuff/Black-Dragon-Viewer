#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
deps=build-darwin-arm64/packages
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
c++ -std=c++17 -Iindra/newview -I"$deps/include" indra/newview/tests/bddiscord_test.cpp \
    "$deps/lib/release/libboost_json.a" -o "$out/test"
"$out/test"
