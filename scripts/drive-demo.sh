#!/bin/bash
# Capture a repeatable drive with the native physics, cameras, map and stereo mix.
set -euo pipefail
cd "$(dirname "$0")/.."
usage() {
    echo 'Usage: ./scripts/drive-demo.sh [demo|cinema|riverside|foreshore|junction] [--encode-only]' >&2
    exit 2
}
case ${1:-demo} in
    demo) mode=demo; title='Interactive Drive' ;;
    cinema) mode=cinema; title='City at Dusk' ;;
    riverside) mode=riverside; title='Riverside Corridor' ;;
    foreshore) mode=foreshore; title='Foreshore Cruise' ;;
    junction) mode=junction; title='Barrack Street' ;;
    *) usage ;;
esac
if (( $# < 2 )); then
    ./build.sh
    ./build/perth drive "$mode"
elif [[ $# != 2 || $2 != --encode-only ]]; then
    usage
fi

root="build/motor/$mode"
# Each 24 fps exposure produces 2,000 stereo float samples.
bytes=$(wc -c < "$root.f32")
frames=$((bytes / 16000))
end=960
chapters=(-map_chapters -1)
video='scale=in_range=full:out_range=tv:in_color_matrix=bt601:out_color_matrix=bt709,format=yuv420p'
audio='afade=t=in:d=0.12,afade=t=out:st=39.6:d=0.4'
if [[ $mode == foreshore || $mode == junction ]]; then
    # The renderer closes the mix before publishing chapters in frame units.
    end=$(ffprobe -v error -f ffmetadata -show_entries chapter=end -of csv=p=0 "$root.ffmeta" | tail -1)
    chapters=(-f ffmetadata -i "$root.ffmeta" -map_chapters 2 -force_key_frames chapters)
    video+=",fade=t=out:s=$((frames - 12)):n=11"
    audio="afade=t=in:d=0.12,afade=t=out:ss=$(((frames - 12) * 2000)):ns=24000"
fi
if (( frames < 12 || bytes % 16000 )) || [[ $end != "$frames" ]]; then
    echo "Incomplete $mode mix. Expected $end whole frames of stereo audio." >&2
    exit 1
fi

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
print("Grass Ground by Charlotte Baglioni, Poly Haven, CC0. https://polyhaven.com/a/grass_ground")
photos = json.load(open("references/photos.json"))
for photo in (photos[1], photos[2], photos[10]):
    print(photo["name"], photo["author"], photo["source"], photo["licenseURL"])
PYTHON
)
mkdir -p film
tmp="film/.$title.$$.partial.mp4"
trap 'rm -f "$tmp"' EXIT
ffmpeg -nostdin -v error -xerror -y -framerate 24 -start_number_range 1 -i "$root/%04d.jpg" \
    -f f32le -ar 48000 -ac 2 -i "$root.f32" "${chapters[@]}" \
    -map 0:v:0 -map 1:a:0 -t "$((frames * 1000000 / 24))us" -vf "$video" \
    -c:v libx264 -preset fast -crf 16 -c:a aac -b:a 256k \
    -af "$audio" \
    -colorspace bt709 -color_primaries bt709 -color_trc bt709 \
    -metadata title="Perth • $title" -metadata comment="$credit" \
    -movie_timescale 48000 -movflags +faststart "$tmp"
count=$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$tmp")
if [[ $count != "$frames" ]]; then
    echo "Incomplete movie. Expected $frames frames, encoded $count." >&2
    exit 1
fi
mv -f "$tmp" "film/Perth - $title.mp4"
