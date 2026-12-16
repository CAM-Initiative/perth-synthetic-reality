# From checkout to film

Use the [browser demo](../portable/README.md) if you want to explore the city without compiling anything. The instructions here target the full offline Metal renderer on an Apple silicon Mac. Run commands in the repository root. The tested machine, timings and limitations are in the [production report](../REPORT.md).

[Explore both modes in the browser](https://elcronos.github.io/perth-synthetic-reality/) · [Watch the driving films](https://elcronos.github.io/perth-synthetic-reality/films/) · [Download the 4K aerial reveal](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-reveal-4k.mp4)

## Get the scene

Install the Apple Command Line Tools via `xcode-select --install` if needed. Install [Homebrew](https://brew.sh/) and run

```sh
brew install sdl2-compat jpeg-turbo ffmpeg uv
./scripts/assets.sh scene
./build.sh
./build/perth test
./build/perth 1280 720 4 432 432 build/first 1 --still
```

The smoke test exercises the launcher and both native windows. Run `./build/perth` to choose a mode, `./build/perth flight` to start the aerial viewer, or `./build/perth drive` to start driving. The original `view` command is an alias for `flight`. The still should show Elizabeth Quay with the skyline across the water. The current SDL2 compatibility formula and an existing SDL2 2.x installation are recognised. The production binary was built with SDL 2.32.10. The full renderer also needs a Metal device with ray tracing support.

| Release asset | Contents | When to use it |
| --- | --- | --- |
| [perth-scene.zip](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-scene.zip) | About 329 MiB. Geometry, instances, textures, audio and source notices. | Native viewer and film. |
| [perth-inputs.zip](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-inputs.zip) | About 128 MiB. Filtered OSM extract, Microsoft tile, two elevation tiles, sky and notices. | Rebuild geometry, terrain or sky. |
| [Release page](https://github.com/elcronos/perth-synthetic-reality/releases/tag/v1.0.0) | Movies, checksums and source snapshot. | Watch or inspect the release. |

Both ZIPs supplement the Git checkout. The installer verifies [archive hashes](../scripts/assets.sha256) and the individual file manifests. For an offline install pass a local file as the second argument, for example `./scripts/assets.sh scene ~/Downloads/perth-scene.zip`. If your local scene has edits, work in a separate checkout. An existing file whose checksum differs is left alone.

## Drive the city

**Apple silicon Mac.** If you have `Perth.app`, open it in Finder and choose **Drive through Perth**. It contains the city, Metal source, driving data, libraries and licences. The packaged scene works offline. To run from source, install Apple's Command Line Tools, Homebrew, `sdl2-compat` and `jpeg-turbo`. Double-click `Drive Perth.command` to compile and fetch the scene if needed. From a terminal with [the scene installed](#get-the-scene), run `./build.sh && ./build/perth drive`.

| Input | Action |
| --- | --- |
| V | Follow the 4.85 km foreshore route from Plain Street to the western map boundary. Any driving input takes over. |
| B | Start in the left-turn pocket for Barrack Square. Steer left to enter the one-way loop past the DoubleTree and jetty. |
| W or ↑ · S or ↓ | Accelerate · brake and reverse |
| A / D or ← / → · Space | Steer · handbrake |
| C · hold and drag the mouse | Switch cockpit and chase views · look around |
| M | Pause on the map, choose a road or place name, or open a landmark in 3D |
| G | Open Street View near the active camera in your browser |
| N · Q | Fade between sunset and night · toggle 1080p and 720p |
| Tab · F · H | Hide instruments overlay · full screen · control guide and frame rate |
| P · R · Esc | Pause or resume · return to Riverside Drive · close panels or quit |

From the right-hand driver's seat, hold the left mouse button and drag to either side to see the wing mirrors. Look farther left to see the passenger seat or drag up to see the visors and roof. Release to face forward. Press **C** and drag sideways for a view of the car from outside. Press **M**, click **Elizabeth Quay**, then **N** to drive towards the lit offices. Losing focus pauses the simulation. Press **P** to resume.

The **Photo guide** contains eleven [licensed photographs](../references/ATTRIBUTION.md). Use the arrows to pick one. Select **View in 3D and drive nearby** to see that site in the renderer. The camera can sit over water or in a pedestrian area for this view. Press **W** to drive from the nearby lane or **C** to return to the car. Ordinary map clicks go straight to the car. Use **N** at Elizabeth Quay Bridge to compare the evening lighting.

**G** and the map's **Street View** button open a [Google Maps panorama URL](https://developers.google.com/maps/documentation/urls/get-started#street-view-action). This shares the active camera’s position, heading, pitch and field of view with Google when requested. To compare a photo location, use **View in 3D and drive nearby** first. Browsing photos alone leaves the 3D camera in place. It needs internet access and sends no device GPS reading. The nearest available panorama may be offset or missing. Google imagery stays in the browser. The simulation, map and photo guide work offline.

The [native simulation](../src/motor_world.hpp) reads the same data as [PR #1](https://github.com/elcronos/perth-synthetic-reality/pull/1). The native map traces 19,572 drivable segments over 182.6 km, including the 309 m Barrack Square loop. It omits three impassable spans from the shared data. The simulation runs left-hand traffic with 160 moving cars, 1,404 parked off the road and 268 in mapped kerbside bays in this snapshot. The vehicle stays within the mapped carriageways, with extra room to steer at junctions. The Narrows crossing distinguishes the upper and lower roads. Kerbside cars block the player and traffic. Off-street cars, trees and street furniture are decorative.

The [street layer](../geo/README.md) uses OpenStreetMap features and [City of Perth tree records](https://catalogue.data.wa.gov.au/dataset/perth-trees-in-the-city). The renderer matches ground materials to land use, adds kerbs and pavements, and places shop names near mapped businesses. The [architectural studies](../src/motor_heritage.hpp) use measured map footprints and photo references for Perth Station, Parliament House, Perth Mint, the Brass Monkey, the State War Memorial and [Wellington Buildings](../src/motor_wellington.hpp). The renderer omits pedestrian models. Some source photos contain people. The open data spans different dates, and the scene estimates lane widths, facade details, building heights, tree sizes, traffic and lighting. The map is for exploring the model.

The [3D interior](../src/motor_interior.hpp) rotates the wheel with the steering rack. The [cockpit camera](../src/motor_ride.hpp) follows the road grade and damps short bumps and braking motion. Each visible mirror uses a separate live view of the street and traffic behind the car. Mirror angles approximate the view from the driver's seat. Low sunlight catches the windscreen and side glass as you turn. Wet asphalt and cabin reflections use the current frame and can lose detail at the screen edges. The original 40-second film below keeps its separate cockpit image.

**Browser and Windows.** Open `build/release/perth-demo.html` in Chrome or Edge with hardware acceleration. To recreate it on Windows with Python 3.10 or later, follow the [PowerShell instructions](../portable/README.md#single-file-demo). On macOS or Linux use `python3 portable/bundle.py`. Select **Drive** or press **C** to enter the chase camera. Use **M** to move on the map, **G** to open Street View and **Esc** to return to orbit. This lighter version starts on The Esplanade. The cockpit, stereo engine and detailed fleet require the Mac app.

### Build and check the Mac app

Run these commands after the native build. The bundle includes the same executable as the command line and both launch choices. The optional icon step needs `brew install librsvg`. The packaging script assembles the existing executable and local data, embeds the linked libraries and applies a local ad-hoc signature. The result is for local use and has no Apple notarisation.

```sh
./build/perth drive test
./build/perth drive proof
./scripts/drive-icon.sh
./scripts/package-mac.sh
./build/release/Perth.app/Contents/MacOS/Perth test
open build/release/Perth.app
```

### Foreshore cruise

The [visual review](FORESHORE_REVIEW.md) maps the cabin, station entrances, road markings and landmark views to the real reference images and dashcam times.

Press **V** to start the [dashboard-camera route](../references/ATTRIBUTION.md#foreshore-cruise-references). The current drive takes about 6 minutes 29 seconds, including a wait at the lights. The [published 6:20 cruise](https://elcronos.github.io/perth-synthetic-reality/films/foreshore-cruise/) predates the timed junctions. It begins on Plain Street and turns right onto Riverside Drive, then continues via Barrack Street, The Esplanade, William Street and Birdiya Drive. Stay on board to pass beneath the Narrows Bridge and beside the Old Swan Brewery on Mounts Bay Road. The car stops a few metres inside the mapped road boundary. The road remains visible around the next bend as background scenery.

The amber line on the inset and full map shows the remaining drive. Press **C** for the chase camera or **Tab** to hide the overlay. Press **P** to pause or resume. Steer, accelerate or brake to take over. **V** restarts the trip. To explore Barrack Square, press **B** and drive into the paved turn past the jetty sign. Follow the bollards around the two right bends to return to Barrack Street. The Bell Tower photo in the map gallery places the car just inside the entrance when you resume driving.

To record the full route, run `./scripts/drive-demo.sh foreshore` with the [production tools](#prepare-the-production-tools) installed. It writes `film/Perth - Foreshore Cruise.mp4` at 1080p and 24 fps with stereo sound and a chapter for each street. The view stays in the driver's seat with the instruments and mirrors visible and the map hidden. Four exposures per frame sample the motion between 60 Hz simulation steps.

The recording uses several gigabytes in `build/motor/foreshore/`. To resume an interrupted render with unchanged assets and code, run `PERTH_RESUME_CRUISE=1 ./scripts/drive-demo.sh foreshore`. This replays the simulation and soundtrack from the start and reuses completed images. If only the MP4 encoding needs to be repeated, run `./scripts/drive-demo.sh foreshore --encode-only`.

Run `./scripts/test-foreshore.sh` to test native physics, map connectivity, cruise timing, the Barrack Square loop and generated scenery without rendering. `./build/perth drive proof` saves individual camera checks as `build/motor/foreshore-*.jpg` and `build/motor/barrack-*.jpg`. The numbered foreshore stills use approximate metres along the mapped road.

The separate **40-second Riverside shot** still covers the 500 m approach to Barrack Street. The proof command includes four stills from that shot. The optional `./build/perth drive survey` samples it once per second in `build/motor/survey/`. To export the continuous shot, `./scripts/drive-demo.sh riverside` writes `film/Perth - Riverside Corridor.mp4` at 1080p and 24 fps with stereo sound. This command renders the entire film.

For the **cinematic drive**, run `./scripts/drive-demo.sh cinema`. The film `film/Perth - City at Dusk.mp4` follows Riverside Drive, Terrace Road, James Street and William Street in four 10-second shots. The dashboard instruments remain live and the map overlay stays hidden. The drive advances physics and traffic through four shutter samples per frame. The renderer accumulates linear light before tone mapping for motion blur at 24 fps. Use `./build/perth drive scout` to preview one frame per second in `build/motor/scout/`.

The window test exercises both cameras and both resolutions. The proof run saves cockpit, steering, both side profiles, map, night, eight place names, eleven landmark views and four fixed road checkpoints under `build/motor/`. With Python 3 and FFmpeg installed, `./scripts/drive-demo.sh` exports a scripted 40-second demonstration to `film/Perth - Interactive Drive.mp4`. It feeds inputs to the same physics, sound, HUD and cameras at 24 fps and uses four subpixel samples per frame. After the side orbit, the map opens at 14 and 18 seconds for the Quay Bridge and Perth Station, then the car continues on Wellington Street. At 30 seconds the guide switches to Wellington Buildings, followed by the 3D view and a drive north on William Street. Use `./build/perth drive story` for one preview image per second.

## Verification

Run the following checks from the repository root. The app tests open temporary windows and need an active macOS desktop.

| Check | Command |
| --- | --- |
| Compile both modes and open the launcher | `./build.sh && ./build/perth` |
| Exercise both launcher buttons, the flight timeline and the driving window | `./build/perth test` |
| Run CPU geometry, traffic, signal, cruise and cabin tests | `./scripts/test-foreshore.sh` |
| Check the browser simulation with Node.js | `node --test tests/js/*.mjs` |
| Check baked roads, collisions, signs and photo data | `.venv/bin/python -m pytest -q tests` |
| Check the kerb survey with the [geography environment](../geo/README.md) | `geo/.venv/bin/python -m unittest geo.test_road_widths` |

Install pytest in the [production environment](#prepare-the-production-tools) with `uv pip install --python .venv/bin/python pytest` before running the Python suite. The native and browser tests use the small data files in the checkout. The launcher, proof stills and films also need the [full scene](#get-the-scene).

The [signal plan](../src/motor_signals.hpp) controls both directions at Riverside Drive and Barrack Street, Barrack Street and The Esplanade, and The Esplanade and William Street. The cruise and AI traffic read the same phases as the Metal renderer. The timing is illustrative. Other heads remain fixed, and a human driver retains control of the pedals. The [route test](../tests/foreshore.mm) checks the stop and release at three update rates. The [geometry test](../tests/road_signals.mm) checks the lens order, visible direction and circular sign outlines.

After `./build/perth drive proof`, compare `build/motor/barrack-red.jpg` with `barrack-green.jpg` and `barrack-stop-line.jpg`. To render just the [24-second junction clip](https://elcronos.github.io/perth-synthetic-reality/films/barrack-street/), run `./scripts/drive-demo.sh junction`. It replays the first 116 seconds of physics, records the next 24 seconds and briefly switches to a chase view to show the car behind the line. The output is `film/Perth - Barrack Street.mp4`.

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

## Drive into Perth at sunset

The native renderer also has a 40-second driver's-eye shot. Head west along Riverside Drive with the Swan River on your left, passing the signs for Elizabeth Quay and Barrack Square. After the [scene setup](#get-the-scene) and [Python setup](#prepare-the-production-tools), preview the red sedan passing at about 11 seconds, or make the whole film.

```sh
uv pip install --python .venv/bin/python scipy==1.18.1
./build/perth 1280 720 4 264 264 build/drive-preview 1 --drive
./drive.sh
```

The script renders 960 frames at 24 fps with 12 subexposures each. It synthesises stereo engine, tyre, wind and traffic sounds, encodes two H.264 movies and checks the 4K export against the original frames.

- `film/Perth - Riverside Drive 4K.mp4` is the 3840 × 2160 master.
- `film/Perth - Riverside Drive 1080p.mp4` is the smaller sharing copy.
- `film/verification/drive.json` contains the master checks. Review any reported brightness jumps against the corresponding frames, especially as the sun passes behind trees.

To resume an interrupted run, run `./drive.sh` again. Move `build/drive/frames` aside before changing the shot. To use an existing Python environment set `PYTHON` to its executable. The two encodes can also run during rendering with `src/encode.py drive --follow` and `src/encode.py drive --share --follow` under that interpreter.

### How the shot works

[The camera and road](../src/drive.hpp) share a smooth approximation of the mapped westbound carriageway. The camera sits 1.25 m above the road. The native city, river, towers and sky come from the same release as the flight. Drive mode replaces local traffic, trims roadside vegetation in memory and adds wet asphalt, kerbs, lane markings, extra foliage, lighting, [signs](../src/drive_signs.hpp) and [vehicles](../src/drive_cars.hpp). The positions of signs, lane geometry, street furniture and traffic are staged for this shot.

[Metal](../src/perth.metal) uses screen-space reflections for the wet road. Their accuracy falls off near the edges of the frame. The cockpit is a generated transparent foreground plate with animated shading, a reflected dashboard and subtle camera movement. The instruments are decorative. [The soundtrack](../scripts/drive_audio.py) follows the car's speed and six passing events. See the [film credits](../CREDITS.md#film-and-still-credits) when sharing.

## Rebuild the geography

Use a fresh checkout so that existing exposures and any hand-edited assets are safe. This step runs the full Python pipeline. It uses the input archive in addition to the source files, landmark outlines, exclusions and palm IDs in Git. It does not need the baked scene ZIP.

```sh
./scripts/assets.sh inputs
./scripts/rebuild.sh
./scripts/assets.sh scene --verify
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
