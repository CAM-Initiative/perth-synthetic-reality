# From checkout to film

Use the [browser demo](../portable/README.md) if you want to explore the city without compiling anything. The instructions here target the full offline Metal renderer on an Apple silicon Mac. Run commands in the repository root. The tested machine, timings and limitations are in the [production report](../REPORT.md).

[Launch the live demo](https://elcronos.github.io/perth-synthetic-reality/) or [save the same HTML file](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.1/perth-demo.html) and double-click it to run offline. To build that file, run `python3 portable/bundle.py`. The [4K reveal](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-reveal-4k.mp4) shows the higher-detail native renderer.

## Get the scene

Install the Apple Command Line Tools via `xcode-select --install` if needed. Install [Homebrew](https://brew.sh/) and run

```sh
brew install sdl2-compat jpeg-turbo ffmpeg uv
./scripts/assets.sh scene
./build.sh
./build/perth view test
./build/perth 1280 720 4 432 432 build/first 1 --still
```

The smoke test opens a temporary native window and exercises the controls. The still should show Elizabeth Quay with the skyline across the water. The current SDL2 compatibility formula and an existing SDL2 2.x installation are recognised. The production binary was built with SDL 2.32.10. The full renderer also needs a Metal device with ray tracing support.

| Release asset | Contents | When to use it |
| --- | --- | --- |
| [perth-scene.zip](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-scene.zip) | About 329 MiB. Geometry, instances, textures, audio and source notices. | Native viewer and film. |
| [perth-inputs.zip](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-inputs.zip) | About 128 MiB. Filtered OSM extract, Microsoft tile, two elevation tiles, sky and notices. | Rebuild geometry, terrain or sky. |
| [Release page](https://github.com/elcronos/perth-synthetic-reality/releases/tag/v1.0.0) | Movies, checksums and source snapshot. | Watch or inspect the release. |

Both ZIPs supplement the Git checkout. The installer verifies [archive hashes](../scripts/assets.sha256) and the individual file manifests. For an offline install pass a local file as the second argument, for example `./scripts/assets.sh scene ~/Downloads/perth-scene.zip`. If your local scene has edits, work in a separate checkout. An existing file whose checksum differs is left alone.

## Prepare the production tools

```sh
uv venv --python 3.12 .venv
uv pip install --python .venv/bin/python numpy==2.5.5 pillow==13.0.0 qrcode==8.2 opencv-python-headless==5.1.0.95
ffmpeg -hide_banner -encoders | grep libx264
```

Look for the `libx264` video encoder. The downloadable 4K demo is a smaller H.264 copy of the full-quality reveal made for convenient playback. The compositor uses Helvetica Neue and SF Mono from macOS. Keep about 15 GB free if making all versions. The renderer skips existing numbered frames to resume interrupted work. After changing the scene, lighting or camera, use a fresh checkout or move the previous frames and intermediate movies aside. Mixing sequences from different cameras can create visible cuts.

## Render the widescreen films

```sh
./render.sh
.venv/bin/python src/encode.py
.venv/bin/python src/reveal.py
.venv/bin/python src/encode.py reveal
./stills.sh
```

- The main shot consists of 960 exposures at 3840 × 2160 and 24 fps. The frame sequence lives under `film/frames/`. The film is `film/Perth - Synthetic Reality.mp4`.
- The reveal uses another 241 rendered exposures in `build/orbit/`. The compositor holds the first, runs the orbit, and holds the last under the GitHub invitation. It joins the original opening in `build/flight.mp4` to make `film/Perth - The Reveal.mp4`.
- Eight 7680 × 4320 stills go to `film/stills/`. For the four 4:3 Civic Heart studies use `./build/perth 3072 2304 24 0 3 film/civic-heart 1 --civic`.

The CLI takes `WIDTH HEIGHT SAMPLES FIRST LAST DIRECTORY [STEP] [MODE]`. Frame numbers start at zero, and both ends are inclusive. The main camera uses 0–959. The orbit uses 1080–1320. Use `--still` for a fixed simulation instant, `--portrait` for the 4:5 camera or `--civic` for four architectural views numbered 0–3.

```sh
./build/perth 960 540 2 0 959 build/contact 96
.venv/bin/python src/sheet.py build/contact 1 320
```

This makes ten inexpensive previews and a contact sheet at `build/contact/sheet.png`. It is a useful first test after changing [camera keyframes](../src/camera.hpp).

## Rebuild the geography

Use a fresh checkout so that existing exposures and any hand-edited assets are safe. This step runs the full Python pipeline. It uses the input archive in addition to the source files, landmark outlines, exclusions and palm IDs in Git. It does not need the baked scene ZIP.

```sh
./scripts/assets.sh inputs
./scripts/rebuild.sh
shasum -a 256 -c data/SHA256SUMS
```

The [build script](../scripts/rebuild.sh) installs the pinned geospatial packages into `geo/.venv`, converts the PBF, resamples the terrain, estimates heights, constructs lots and buildings, grows vegetation, adds street life, builds the atlas and custom landmarks, and prepares the HDR sky. It also generates two WAV files. The final checksums are a reference for the production Mac. Math libraries, image encoders and hardware can produce small differences. Inspect the changed files before assuming a geometry error.

The build creates local Python pickle caches from the verified inputs. Only load caches you generated yourself. They are excluded from the release. The script protects existing `data/geo.bin`. Use `--replace` only to deliberately rebuild an existing scene.

[Geographic sources](../geo/README.md) · [Landmark details](../landmarks/README.md) · [Vegetation and audio](../life/README.md) · [Buffer layout](../FORMAT.md)

## Create the portrait cut

```sh
./scripts/portrait.sh
```

This runs the native camera at 1440 × 1800 and makes two 1080 × 1350, 24 fps films under `film/social/`. The narrated cut adds an animated diagram, visible subtitles and a synthetic voice. The ambient cut keeps the flight sound and final invitation. The [script](narration.txt) and [SRT](narration.srt) are editable exports. Change the timed cues in [portrait_voice.py](../src/portrait_voice.py) to change the spoken read, then run `./scripts/voice.sh` and `.venv/bin/python src/portrait.py` to recompose existing exposures.

The [voice helper](../scripts/voice.sh) downloads two checksummed [Kokoro model files](https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.0) on first use, approximately 337 MiB total. It synthesises the voice locally. Keep the models out of Git. The small [map file](../src/quay-map.json) is already in Git. After a geography rebuild you can regenerate it with `geo/.venv/bin/python src/portrait.py --extract-map`.

For a fork, change `REPOSITORY` in [reveal.py](../src/reveal.py) and the independent expected URL in [verify_qr.py](../src/verify_qr.py). Run `.venv/bin/python src/reveal.py --refresh-end-card` and repeat the reveal encode and portrait composition. The URL and QR are drawn from the same value.

## Check the outputs

```sh
.venv/bin/python life/verify.py film/frames 'film/Perth - Synthetic Reality.mp4' --json film/verification/master.json
.venv/bin/python src/verify_reveal.py
.venv/bin/python src/verify_portrait.py
.venv/bin/python src/verify_qr.py
.venv/bin/python portable/verify.py --native data/landmarks.bin
```

The checks decode the movies, compare exposure timing and frame counts, test the frozen sections, sample the captions and decode the QR in both aspect ratios. Inspect the contact sheet and play the final edit too. Tests cannot judge whether a building looks like its real-world counterpart.

## Troubleshooting

| Symptom | Check |
| --- | --- |
| Blank browser window | Start the server from the repository root and use the HTTP address. Check WebGL 2 support, hardware acceleration and the browser console. |
| Scene file missing | Run `./scripts/assets.sh scene` in the checkout. The native executable reads paths relative to the project root. |
| SDL or TurboJPEG headers missing | Recheck Homebrew packages and architecture. For a custom prefix run `BREW_PREFIX="$(brew --prefix)" ./build.sh`. |
| Metal rejects ray tracing | Use the browser version. The offline path needs Metal acceleration structures. |
| Frozen picture after 40 seconds | This is the deliberate five-second pause. The orbit starts at 45 seconds. |
| A render finishes immediately | The destination already contains those numbered frames. Select a new directory to test revised code. |
