#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
icons=build/motor/DrivePerth.iconset
mkdir -p "$icons"
for size in 16 32 128 256 512; do
    rsvg-convert -w "$size" src/drive-icon.svg -o "$icons/icon_${size}x${size}.png"
    rsvg-convert -w "$((size*2))" src/drive-icon.svg -o "$icons/icon_${size}x${size}@2x.png"
done
iconutil -c icns "$icons" -o build/motor/DrivePerth.icns
