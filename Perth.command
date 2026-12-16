#!/bin/bash
# One incremental build for the Finder chooser and both direct launchers.
set -euo pipefail
cd "$(dirname "$0")"
for src in build.sh src/*.mm src/*.hpp src/*.inc; do
    if [[ ! -x build/perth || "$src" -nt build/perth ]]; then
        ./build.sh
        break
    fi
done
while read -r hash path; do
    if [[ ! -s "$path" ]]; then
        ./scripts/assets.sh scene
        break
    fi
done < data/SHA256SUMS
exec ./build/perth "$@"
