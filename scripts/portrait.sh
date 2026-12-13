#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
./build.sh
./scripts/assets.sh scene
./scripts/voice.sh
./build/perth 1440 1800 16 0 959 build/social/portrait 1 --portrait
./build/perth 1440 1800 16 1080 1320 build/social/portrait 1 --portrait
.venv/bin/python src/portrait.py
.venv/bin/python src/verify_portrait.py
