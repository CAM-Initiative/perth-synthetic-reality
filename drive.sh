#!/bin/bash
# Render Riverside Drive with the simulator's live 3D cabin and traffic.
set -euo pipefail
cd "$(dirname "$0")"
python="${PYTHON:-.venv/bin/python}"
"$python" -c 'import numpy, PIL'
./scripts/assets.sh scene
PERTH_VERIFY_PYTHON="$python" ./scripts/drive-demo.sh riverside4k "$@"
master="film/Perth - Riverside Drive 4K.mp4"

# Keep the smaller local sharing copy in sync with the verified 4K master.
tmp="film/.riverside-1080p.$$.partial.mp4"
trap 'rm -f "$tmp"' EXIT
ffmpeg -nostdin -v error -xerror -y -i "$master" -map 0:v:0 -map 0:a:0 \
    -vf scale=1920:1080:flags=lanczos -c:v libx264 -crf 19 -g 48 -c:a copy \
    -map_metadata 0 -metadata title="Perth • Riverside Drive" -movflags +faststart "$tmp"
mv -f "$tmp" "film/Perth - Riverside Drive 1080p.mp4"
