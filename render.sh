#!/bin/bash
# Run from a clean output directory or resume an interrupted sequence.
set -euo pipefail
cd "$(dirname "$0")"
./build.sh
mkdir -p film/verification build/orbit
./build/perth 3840 2160 16 0 959 film/frames | tee film/verification/flight-render.log
./build/perth 3840 2160 16 1080 1320 build/orbit | tee film/verification/orbit-render.log
