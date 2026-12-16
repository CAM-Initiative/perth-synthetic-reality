#!/bin/bash
# Build the native macOS viewer and offline renderer from the same source.
set -euo pipefail
cd "$(dirname "$0")"
if [[ $(uname -s) != Darwin ]]; then
    echo 'Metal requires macOS. See portable/README.md for the browser demo.' >&2
    exit 1
fi
mkdir -p build film/frames film/stills film/verification
CLT=/Library/Developer/CommandLineTools
if [[ -x "$CLT/usr/bin/clang++" && -d "$CLT/SDKs/MacOSX.sdk" ]]; then
    compiler="$CLT/usr/bin/clang++"
    sdk="$CLT/SDKs/MacOSX.sdk"
else
    compiler=$(xcrun --sdk macosx --find clang++)
    sdk=$(xcrun --sdk macosx --show-sdk-path)
fi
if [[ -z "${BREW_PREFIX:-}" ]]; then
    if [[ -x /opt/homebrew/bin/brew ]]; then BREW_PREFIX=/opt/homebrew
    elif command -v brew >/dev/null; then BREW_PREFIX=$(brew --prefix)
    else echo 'Install Homebrew and run brew install sdl2-compat jpeg-turbo.' >&2; exit 1
    fi
fi
sdl="$BREW_PREFIX/opt/sdl2"
if [[ ! -f "$sdl/include/SDL2/SDL.h" ]]; then sdl="$BREW_PREFIX/opt/sdl2-compat"; fi
jpeg="$BREW_PREFIX/opt/jpeg-turbo"
if [[ ! -f "$sdl/include/SDL2/SDL.h" || ! -f "$jpeg/include/turbojpeg.h" ]]; then
    echo 'Missing SDL2 or TurboJPEG. Run brew install sdl2-compat jpeg-turbo.' >&2
    exit 1
fi
binary=$(mktemp build/perth.XXXXXXXX)
trap 'rm -f "$binary"' EXIT
"$compiler" -std=c++20 -O3 -ffast-math -fobjc-arc -isysroot "$sdk" \
    -I"$jpeg/include" -L"$jpeg/lib" -I"$sdl/include/SDL2" -L"$sdl/lib" \
    -framework CoreGraphics -framework AppKit -framework Foundation -framework Metal -framework QuartzCore \
    -lSDL2 -lturbojpeg -lz src/main.mm src/launcher.mm -o "$binary"
mv "$binary" build/perth
