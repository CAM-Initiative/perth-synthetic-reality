#!/bin/bash
# Fetch a pinned release archive or verify and unpack an existing local copy.
set -euo pipefail
cd "$(dirname "$0")/.."
case "${1:-}" in
    scene) manifest=data/SHA256SUMS ;;
    inputs) manifest=geo/SHA256SUMS ;;
    *) echo 'Usage: ./scripts/assets.sh scene|inputs [--verify|local-archive.zip]' >&2; exit 2 ;;
esac
# Local source builds omit the v1 visitors. Accept exactly that second
# landmark digest on disk, keeping the original manifest for ZIP extraction.
installed=$(cat "$manifest")
clean=faa747a4cee4869a60fb86f0ecbe6df9aabc94ac78da25dd29bfb797a929f167
if [[ "$1" == scene && -f data/landmarks.bin ]] &&
   [[ $(shasum -a 256 < data/landmarks.bin | awk '{print $1}') == "$clean" ]]; then
    installed=$(awk -v clean="$clean" '
        $2 == "data/landmarks.bin" { print clean "  " $2; next }
        { print }
    ' "$manifest")
fi
verify_installed() {
    shasum -a 256 -c - <<< "$installed"
}
if [[ ${2:-} == --verify ]]; then
    verify_installed
    exit 0
fi
if verify_installed >/dev/null 2>&1; then
    echo "Already installed and verified: $1"
    exit 0
fi
name="perth-$1.zip"
archive="${2:-build/$name}"
mkdir -p build
if [[ ! -f "$archive" && $# == 1 ]]; then
    url="https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/$name"
    echo "Downloading $url"
    curl -fL --retry 3 --proto '=https' --proto-redir '=https' "$url" -o "$archive.part"
    mv "$archive.part" "$archive"
fi
expected=$(awk -v name="$name" '$2 == name {print $1}' scripts/assets.sha256)
actual=$(shasum -a 256 < "$archive" | awk '{print $1}')
if [[ -z "$expected" || "$actual" != "$expected" ]]; then
    echo "Incorrect SHA-256 for $archive. Move it aside and retry." >&2
    exit 1
fi
# Extract only the specified data files. Never replace code or modified local assets.
tmp=$(mktemp -d build/pack.XXXXXXXX)
trap 'rm -rf "$tmp"' EXIT
while read -r hash path; do
    if [[ -e "$path" ]]; then
        if [[ $(shasum -a 256 < "$path" | awk '{print $1}') != "$hash" ]]; then
            echo "$path has local changes. Move it aside to restore the release copy." >&2
            exit 1
        fi
    fi
done <<< "$installed"
while read -r hash path; do
    if [[ -e "$path" ]]; then continue; fi
    unzip -q "$archive" "$path" -d "$tmp"
    printf '%s  %s\n' "$hash" "$tmp/$path" | shasum -a 256 -c - >/dev/null
done < "$manifest"
while read -r hash path; do
    if [[ -e "$tmp/$path" ]]; then
        mkdir -p "$(dirname "$path")"
        mv -n "$tmp/$path" "$path"
    fi
done < "$manifest"
verify_installed
