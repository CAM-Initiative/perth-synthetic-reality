#!/bin/bash
# Capture a repeatable drive with the native physics, cameras, map and stereo mix.
set -euo pipefail
cd "$(dirname "$0")/.."
usage() {
    echo 'Usage: ./scripts/drive-demo.sh [demo|cinema|riverside|riverside4k|foreshore|junction] [--encode-only]' >&2
    exit 2
}
case ${1:-demo} in
    demo) mode=demo; title='Interactive Drive' ;;
    cinema) mode=cinema; title='City at Dusk' ;;
    riverside) mode=riverside; title='Riverside Corridor' ;;
    riverside4k) mode=riverside4k; title='Riverside Drive 4K' ;;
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
work=$(mktemp -d build/motor/.encode.XXXXXXXX)
trap 'rm -rf "$work"' EXIT
source_frames=(ffmpeg -nostdin -v error -xerror -y -framerate 24 -start_number_range 1 -i "$root/%04d.jpg")
picture=(-map 0:v:0 -t "$((frames * 1000000 / 24))us" -vf "$video" -c:v libx264
         -colorspace bt709 -color_primaries bt709 -color_trc bt709)
encode_movie() {
    "${source_frames[@]}" -f f32le -ar 48000 -ac 2 -i "$root.f32" "${chapters[@]}" \
        "${picture[@]}" -map 1:a:0 -c:a aac -b:a 256k -af "$audio" \
        -metadata title="Perth • $title" -metadata comment="$credit" \
        -movie_timescale 48000 -movflags +faststart "$@"
}
if [[ $mode == riverside4k ]]; then
    # Both versions come from the native frames. At 18.5 Mbit/s the web
    # copy takes about 94 MB including sound, leaving room for mux overhead.
    echo "Encoding the 4K master"
    encode_movie -preset medium -crf 15 -g 48 "$work/master.mp4"
    web=(-preset medium -g 48 -b:v 18500k -passlogfile "$work/web")
    echo "Encoding the 4K web copy, pass 1 of 2"
    "${source_frames[@]}" "${picture[@]}" "${web[@]}" -pass 1 -an -f null -
    echo "Encoding the 4K web copy, pass 2 of 2"
    encode_movie "${web[@]}" -pass 2 "$work/web.mp4"
    python3 - "$work/master.mp4" "$work/web.mp4" <<'PYTHON'
import json
import subprocess
import sys
from pathlib import Path

for name in sys.argv[1:]:
    movie = Path(name)
    info = subprocess.check_output(["ffprobe", "-v", "error", "-show_streams", "-of", "json", movie])
    video, audio = json.loads(info)["streams"]
    if (video["codec_name"], video["width"], video["height"], video["avg_frame_rate"],
        int(video["nb_frames"]), video["pix_fmt"], video["color_space"]) != (
        "h264", 3840, 2160, "24/1", 960, "yuv420p", "bt709"
    ):
        sys.exit(f"Invalid 4K video in {movie}")
    if (audio["codec_name"], audio["channels"], int(audio["sample_rate"]), float(audio["duration"])) != (
        "aac", 2, 48000, 40.0
    ):
        sys.exit(f"Invalid stereo mix in {movie}")
    size = movie.stat().st_size
    bitrate = int(video["bit_rate"])
    print(f"{movie.name} · {size:,} bytes · {bitrate / 1e6:.2f} Mbit/s")
    if movie.name == "web.mp4" and (size > 98_000_000 or bitrate > 19_300_000):
        sys.exit("4K web copy exceeds its size or bitrate budget")
PYTHON
    # drive.sh requests a frame-by-frame check before replacing either
    # deliverable. The standalone encoder only needs the standard library.
    if [[ -n ${PERTH_VERIFY_PYTHON:-} ]]; then
        mkdir -p film/verification
        "$PERTH_VERIFY_PYTHON" life/verify.py "$root" "$work/master.mp4" \
            --json film/verification/drive.json
    fi
    mv -f "$work/web.mp4" "$root-web.mp4"
else
    encode_movie -preset fast -crf 16 "$work/master.mp4"
    count=$(ffprobe -v error -select_streams v:0 -show_entries stream=nb_frames -of csv=p=0 "$work/master.mp4")
    if [[ $count != "$frames" ]]; then
        echo "Incomplete movie. Expected $frames frames, encoded $count." >&2
        exit 1
    fi
fi
mv -f "$work/master.mp4" "film/Perth - $title.mp4"
