#!/bin/bash
# Run in a fresh checkout. Each procedural pass starts its own seeded process.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ -f data/geo.bin && ${1:-} != --replace ]]; then
    echo 'This checkout has built assets. Use a separate checkout or --replace to rebuild them.' >&2
    exit 1
fi
./scripts/assets.sh inputs
mkdir -p data
command -v ffmpeg >/dev/null || { echo 'Install FFmpeg first.' >&2; exit 1; }
if [[ ! -e geo/.venv/bin/python ]]; then uv venv --python 3.12 geo/.venv; fi
py=geo/.venv/bin/python
uv pip install --python "$py" -r geo/requirements.txt opencv-python-headless==5.1.0.95
"$py" geo/extract.py geo/raw/Perth.osm.pbf
for script in geo/elevation geo/supplement geo/lots geo/city life/trees life/gardens life/streets life/sound; do
    echo "Building $script"
    "$py" "$script.py"
done
"$py" geo/atlas.py 16384
"$py" landmarks/build.py
"$py" src/sky.py sunset
echo 'The native scene is ready. Check data/SHA256SUMS for byte-level differences.'
