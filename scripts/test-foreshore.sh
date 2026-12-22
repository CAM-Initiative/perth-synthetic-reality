#!/bin/bash
# Offline tests for the macOS driver, map and native geometry. No video or window.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
clt=/Library/Developer/CommandLineTools
if [[ -x "$clt/usr/bin/clang++" && -d "$clt/SDKs/MacOSX.sdk" ]]; then
    compiler="$clt/usr/bin/clang++"
    sdk="$clt/SDKs/MacOSX.sdk"
else
    compiler=$(xcrun --sdk macosx --find clang++)
    sdk=$(xcrun --sdk macosx --show-sdk-path)
fi
for name in motor_world barrack_square foreshore waterfront cabin road_signals vehicles street_life; do
    flags=(-ffast-math)
    # Mesh validators must detect NaNs, even in optimised builds.
    if [[ $name == waterfront || $name == cabin || $name == road_signals || $name == vehicles || $name == street_life ]]; then flags=(-fno-fast-math); fi
    "$compiler" -std=c++20 -O3 -fobjc-arc -isysroot "$sdk" "${flags[@]}" \
        "tests/$name.mm" -framework Foundation -framework AppKit -lz -o "build/test_$name"
    "build/test_$name"
done
