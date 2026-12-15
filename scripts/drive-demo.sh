#!/bin/bash
# Capture a repeatable drive with the native physics, cameras, map and stereo mix.
set -euo pipefail
cd "$(dirname "$0")/.."
case ${1:-demo} in
    demo) mode=demo; title='Interactive Drive' ;;
    cinema) mode=cinema; title='City at Dusk' ;;
    riverside) mode=riverside; title='Riverside Corridor' ;;
    *) echo 'Usage: ./scripts/drive-demo.sh [demo|cinema|riverside]' >&2; exit 2 ;;
esac
./build.sh
./build/perth drive "$mode"
credit=$(python3 - <<'PYTHON'
import json
from src.encode import CREDIT

print(CREDIT)
print("Trees in the City, City of Perth, CC BY 4.0. Coordinates and species adapted for 3D.")
print("https://catalogue.data.wa.gov.au/dataset/perth-trees-in-the-city")
print("Kerb Lines and Parking Bays Restrictions, City of Perth, CC BY 4.0. Derived street widths and car placements.")
print("https://www.arcgis.com/home/item.html?id=a5412ab1df0045df87b748f644831ed2")
print("https://www.arcgis.com/home/item.html?id=f0224db0c0784dd88fb5820676eced5f")
print("Riverside reference photos © Grab and KartaView Contributors, CC BY-SA 4.0. Reconstructed streetscape.")
print("https://kartaview.org/details/1463770/392/track-info https://creativecommons.org/licenses/by-sa/4.0/")
print("Asphalt 03 and Aerial Asphalt 01, Poly Haven, CC0. https://polyhaven.com/license")
photos = json.load(open("references/photos.json"))
for photo in (photos[1], photos[2], photos[10]):
    print(photo["name"], photo["author"], photo["source"], photo["licenseURL"])
PYTHON
)
ffmpeg -v error -y -framerate 24 -i "build/motor/$mode/%04d.jpg" \
    -f f32le -ar 48000 -ac 2 -i "build/motor/$mode.f32" -t 40 \
    -vf 'scale=in_range=full:out_range=tv:in_color_matrix=bt601:out_color_matrix=bt709,format=yuv420p' \
    -c:v libx264 -preset fast -crf 16 -c:a aac -b:a 256k \
    -af 'afade=t=in:d=0.12,afade=t=out:st=39.6:d=0.4' \
    -colorspace bt709 -color_primaries bt709 -color_trc bt709 \
    -metadata title="Perth • $title" -metadata comment="$credit" \
    -movflags +faststart "film/Perth - $title.mp4"
