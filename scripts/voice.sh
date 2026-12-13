#!/bin/bash
# Optional synthetic read, independent of the native renderer.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build/social
if [[ ! -x build/voiceenv/bin/python ]]; then uv venv --python 3.12 build/voiceenv; fi
uv pip install --python build/voiceenv/bin/python kokoro-onnx==0.6.1 soundfile==0.14.0
base="https://github.com/thewh1teagle/kokoro-onnx/releases/download/model-files-v1.0"
while read -r hash name; do
    dest="build/social/$name"
    if [[ ! -f "$dest" ]]; then
        curl -fL --retry 3 --proto '=https' --proto-redir '=https' "$base/$name" -o "$dest.part"
        printf '%s  %s\n' "$hash" "$dest.part" | shasum -a 256 -c -
        mv "$dest.part" "$dest"
    fi
    printf '%s  %s\n' "$hash" "$dest" | shasum -a 256 -c -
done <<'HASHES'
7d5df8ecf7d4b1878015a32686053fd0eebe2bc377234608764cc0ef3636a6c5  kokoro-v1.0.onnx
bca610b8308e8d99f32e6fe4197e7ec01679264efed0cac9140fe9c29f1fbf7d  voices-v1.0.bin
HASHES
build/voiceenv/bin/python src/portrait_voice.py
