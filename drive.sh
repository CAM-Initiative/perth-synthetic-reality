#!/bin/bash
# Reuse the native aerial scene and its encoder. Existing exposures are resumed.
set -euo pipefail
cd "$(dirname "$0")"
python="${PYTHON:-.venv/bin/python}"
"$python" -c 'import numpy, scipy, PIL'
./scripts/assets.sh scene
./build.sh
mkdir -p build/drive
"$python" scripts/drive_audio.py
./build/perth 3840 2160 12 0 959 build/drive/frames 1 --drive | tee build/drive/render.log
"$python" src/encode.py drive
"$python" life/verify.py build/drive/frames "film/Perth - Riverside Drive 4K.mp4" \
    --json film/verification/drive.json
"$python" src/encode.py drive --share
