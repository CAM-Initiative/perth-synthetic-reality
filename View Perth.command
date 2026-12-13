#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ ! -x build/perth || build.sh -nt build/perth || src/main.mm -nt build/perth || src/viewer.hpp -nt build/perth || src/camera.hpp -nt build/perth ]]; then
    ./build.sh
fi
if [[ ! -s data/geo.bin || ! -s data/sky.rgba16 ]]; then
    ./scripts/assets.sh scene
fi
exec ./build/perth view
