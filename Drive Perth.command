#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
for src in build.sh src/*.mm src/*.hpp src/*.inc; do
    if [[ ! -x build/perth || "$src" -nt build/perth ]]; then
        ./build.sh
        break
    fi
done
if [[ ! -s data/geo.bin || ! -s data/sky.rgba16 || ! -s data/ground.jpg || ! -s data/landmarks.bin ]]; then
    ./scripts/assets.sh scene
fi
exec ./build/perth drive
