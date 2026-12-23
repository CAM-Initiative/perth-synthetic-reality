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

The smoke test exercises the launcher and both native windows. Run `./build/perth` to choose a mode, `./build/perth aerial` to fly over the live city, or `./build/perth drive` to start in the street. `./build/perth flight` opens the original film's timeline, and `view` is an alias for it. The still should show Elizabeth Quay with the skyline across the water. The current SDL2 compatibility formula and an existing SDL2 2.x installation are recognised. The production binary was built with SDL 2.32.10. The full renderer also needs a Metal device with ray tracing support.

| Release asset | Contents | When to use it |
| --- | --- | --- |
| [perth-scene.zip](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-scene.zip) | About 329 MiB. Geometry, instances, textures, audio and source notices. | Native viewer and film. |
| [perth-inputs.zip](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-inputs.zip) | About 128 MiB. Filtered OSM extract, Microsoft tile, two elevation tiles, sky and notices. | Rebuild geometry, terrain or sky. |
| [Release page](https://github.com/elcronos/perth-synthetic-reality/releases/tag/v1.0.0) | Movies, checksums and source snapshot. | Watch or inspect the release. |

Both ZIPs supplement the Git checkout. The installer verifies [archive hashes](../scripts/assets.sha256) and the individual file manifests. For an offline install pass a local file as the second argument, for example `./scripts/assets.sh scene ~/Downloads/perth-scene.zip`. If your local scene has edits, work in a separate checkout. An existing file whose checksum differs is left alone.

## Drive the city

**Apple silicon Mac.** If you have `Perth.app`, open it in Finder and choose **Street** or **Aerial**. It contains the city, Metal source, driving data, libraries and licences. The packaged scene works offline. To run from source, install Apple's Command Line Tools, Homebrew, `sdl2-compat` and `jpeg-turbo`. Double-click `Drive Perth.command` to compile and fetch the scene if needed. From a terminal with [the scene installed](#get-the-scene), run `./build.sh && ./build/perth drive` or `./build/perth aerial`.

Both modes share one live city at the current time in Perth. Buses, traffic, lights and people carry on around you in either.

| Where | Input | Action |
| --- | --- | --- |
| In the car | WASD or arrows · Space | Drive and steer · handbrake |
| | E | Brake to a stop, open the door and step out |
| | C · V · R | Change camera · hand over to the autopilot · put the car back on the road |
| On foot | WASD · Shift · Space · mouse | Walk · run · jump · look around |
| | E | Get in the car, board a bus with its doors open, or step off one |
| | C | See through your eyes or over the shoulder |
| In the air | T | Take off from anywhere, or come back to where you were |
| | WASD · Space and X · Shift | Fly · up and down · faster |
| | V · Return | Guided flight · land in the street below |
| Everywhere | M | Map to jump to any street or named place, photo guide and the next buses |
| | N · [ and ] | Now, noon, golden hour, night · 15 minutes back or on |
| | B · G | Go to the Barrack Square jetty · open Street View near the camera |
| | P · Q · F · Tab · H · Esc | Pause · detail · full screen · hide the display · help · close or quit |

### What to try

- **Catch a bus.** Walk to a stop. The sign lists the next departures from the published timetable. When the doors open, stand by the front door and press **E**. You get a window seat and can look around until you press **E** at a later stop.
- **Cross at the lights.** Pedestrians wait for the green figure and drivers give way when they turn. Your own car is bound by nothing but physics.
- **Drive under Northbridge.** Open the map (**M**), click Graham Farmer Freeway east of the city and head west. The road drops into the Northbridge Tunnel and comes up near the Mitchell Freeway 1.6 km later. The lamps by the entrance are brighter than those farther in, as your eyes need time to get used to the dark.
- **Walk up to somebody.** Clothes and faces sharpen as you come close. People keep out of your way, so choose somebody who waits for a bus or stands talking.
- **Leave the car in the way.** Drivers wait, sound the horn, then steer round it if there is room.
- **Hit something.** Panels crumple where they are struck, glass and sparks fly, tyres leave marks, and light poles, signs and small signals fall. **R** returns an undamaged car.
- **Climb the DNA Tower.** It stands just off Forrest Drive in Kings Park, and the map (**M**) takes you to the nearest street. Take either stair. The upper one reaches the lookout above the Broadwalk.
- **Watch the evening.** Shop windows, offices and street lights come on as the sun goes down, and offices empty later at night.

The [physics](../src/street_physics.hpp) runs at 240 steps a second. Each wheel has a spring, a damper and a tyre that loses grip progressively and rolls over a kerb or a seam in the road, and the engine drives through gears. The test sedan reaches 100 km/h in 8.5 seconds and stops from there in 42 metres. The [traffic](../src/street_traffic.hpp), [bus](../src/street_transit.hpp), [signal](../src/street_signals.hpp) and [crowd](../src/street_life.hpp) code each have a short description at the top. The [data guide](../streets/README.md) lists sources and says what is estimated.

From the right-hand driver's seat, hold the left mouse button and drag to either side to see the wing mirrors. Look farther left to see the passenger seat or drag up to see the visors and roof. Release to face forward. Losing focus pauses the simulation. Press **P** to resume.

The **Photo guide** contains eleven [licensed photographs](../references/ATTRIBUTION.md). Use the arrows to pick one. Select **View in 3D and drive nearby** to see that site in the renderer. The camera can sit over water or in a pedestrian area for this view. Press **W** to drive from the nearby lane or **C** to return to the car. Ordinary map clicks go straight to the car.

**G** and the map's **Street View** button open a [Google Maps panorama URL](https://developers.google.com/maps/documentation/urls/get-started#street-view-action). This shares the active camera’s position, heading, pitch and field of view with Google when requested. To compare a photo location, use **View in 3D and drive nearby** first. Browsing photos alone leaves the 3D camera in place. It needs internet access and sends no device GPS reading. The nearest available panorama may be offset or missing. Google imagery stays in the browser. The simulation, map and photo guide work offline.

The films, the foreshore cruise and the proof stills still use the [first native simulation](../src/motor_world.hpp), which reads the same data as [PR #1](https://github.com/elcronos/perth-synthetic-reality/pull/1). Its map traces 19,572 drivable segments over 182.6 km, including the 309 m Barrack Square loop, with 160 moving cars. In the live modes the [street layer](../streets/README.md) takes over inside its region: physics on every surface, not just the mapped carriageways, up to 260 vehicles within 430 metres, and parked cars that can be pushed.

![A sedan and crossover staged side by side on Riverside Drive](images/riverside-fleet.jpg)

The [street layer](../geo/README.md) uses OpenStreetMap features and [City of Perth tree records](https://catalogue.data.wa.gov.au/dataset/perth-trees-in-the-city). The renderer matches ground materials to land use, adds kerbs and pavements, and places shop names near mapped businesses. The [architectural studies](../src/motor_heritage.hpp) use measured map footprints and photo references for Perth Station, Parliament House, Perth Mint, the Brass Monkey, the State War Memorial and [Wellington Buildings](../src/motor_wellington.hpp). Some source photos contain people. The open data spans different dates, and the scene estimates lane widths, facade details, building heights, tree sizes, traffic and lighting. The map is for exploring the model.

The [3D interior](../src/motor_interior.hpp) rotates the wheel with the steering rack. The [cockpit camera](../src/motor_ride.hpp) follows the road grade and damps short bumps and braking motion. Each visible mirror uses a separate live view of the street and traffic behind the car. Mirror angles approximate the view from the driver's seat. Low sunlight catches the windscreen and side glass as you turn. Wet asphalt and cabin reflections use the current frame and can lose detail at the screen edges. The [4K Riverside Drive film](#drive-into-perth-at-sunset) uses this same cabin.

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

For a shorter drive, [render the 40-second approach to Barrack Street](#drive-into-perth-at-sunset) in 4K or 1080p. The proof command includes four stills from that route.

For the **cinematic drive**, run `./scripts/drive-demo.sh cinema`. The film `film/Perth - City at Dusk.mp4` follows Riverside Drive, Terrace Road, James Street and William Street in four 10-second shots. The dashboard instruments remain live and the map overlay stays hidden. The drive advances physics and traffic through four shutter samples per frame. The renderer accumulates linear light before tone mapping for motion blur at 24 fps. Use `./build/perth drive scout` to preview one frame per second in `build/motor/scout/`.

The window test exercises both cameras and both resolutions. The proof run saves cockpit, steering, both side profiles, map, night, eight place names, eleven landmark views and four fixed road checkpoints under `build/motor/`. With Python 3 and FFmpeg installed, `./scripts/drive-demo.sh` exports a scripted 40-second demonstration to `film/Perth - Interactive Drive.mp4`. It feeds inputs to the same physics, sound, HUD and cameras at 24 fps and uses four subpixel samples per frame. After the side orbit, the map opens at 14 and 18 seconds for the Quay Bridge and Perth Station, then the car continues on Wellington Street. At 30 seconds the guide switches to Wellington Buildings, followed by the 3D view and a drive north on William Street. Use `./build/perth drive story` for one preview image per second.

## Verification

Run the following checks from the repository root. The app tests open temporary windows and need an active macOS desktop.

| Check | Command |
| --- | --- |
| Compile both modes and open the launcher | `./build.sh && ./build/perth` |
| Exercise both launcher buttons, the flight timeline and the driving window | `./build/perth test` |
| Run CPU geometry, traffic, signal, cruise, cabin and street-layer tests | `./scripts/test-foreshore.sh` |
| Check the browser simulation with Node.js | `node --test tests/js/*.mjs` |
| Check baked roads, collisions, signs and photo data | `.venv/bin/python -m pytest -q tests` |
| Check the kerb survey with the [geography environment](../geo/README.md) | `geo/.venv/bin/python -m unittest geo.test_road_widths` |

Install pytest in the [production environment](#prepare-the-production-tools) with `uv pip install --python .venv/bin/python pytest` before running the Python suite. The native and browser tests use the small data files in the checkout. The launcher, proof stills and films also need the [full scene](#get-the-scene).

The [signal plan](../src/motor_signals.hpp) controls both directions at Riverside Drive and Barrack Street, Barrack Street and The Esplanade, and The Esplanade and William Street. The cruise and AI traffic read the same phases as the Metal renderer. The timing is illustrative. This plan drives the films and the cruise. In the live modes every mapped signal runs from the [street layer's plan](../src/street_signals.hpp), and a human driver retains control of the pedals. The [route test](../tests/foreshore.mm) checks the stop and release at three update rates. The [geometry test](../tests/road_signals.mm) checks the lens order, visible direction and circular sign outlines. The [street test](../tests/street_life.mm) measures the car's performance and crashes, checks every signal for conflicting greens, runs traffic in three districts, drives the car on its springs through the Northbridge Tunnel both ways and along 88 random routes to find any step that would kick it, compares bus numbers by hour, climbs the DNA Tower, and drives, walks, flies and rides a bus.

After `./build/perth drive proof`, compare `build/motor/barrack-red.jpg` with `barrack-green.jpg` and `barrack-stop-line.jpg`. To render just the [24-second junction clip](https://elcronos.github.io/perth-synthetic-reality/films/barrack-street/), run `./scripts/drive-demo.sh junction`. It replays the first 116 seconds of physics, records the next 24 seconds and briefly switches to a chase view to show the car behind the line. The output is `film/Perth - Barrack Street.mp4`.

## Prepare the production tools

```sh
uv venv --python 3.12 .venv
uv pip install --python .venv/bin/python numpy==2.5.5 pillow==13.0.0 qrcode==8.2 opencv-python-headless==5.1.0.95
ffmpeg -hide_banner -encoders | grep libx264
```

Look for the `libx264` video encoder. The downloadable 4K demo is a smaller H.264 copy of the full-quality reveal made for convenient playback. The compositor uses Helvetica Neue and SF Mono from macOS. Keep about 15 GB free if making all versions. The aerial renderer skips existing numbered frames to resume interrupted work. After changing the scene, lighting or camera, use a fresh checkout or move the previous frames and intermediate movies aside. Mixing sequences from different cameras can create visible cuts.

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

[Riverside Drive in 4K](https://elcronos.github.io/perth-synthetic-reality/films/riverside-drive/) follows one continuous 500 m drive west along the Swan River, ending just before Barrack Street. Watch the steering wheel turn during the lane change. Around 15 seconds in, the driver glances left while overtaking a blue crossover. The same car comes into view in the rear-view mirror a few seconds later.

After [building the native app](#get-the-scene), run `./build/perth drive survey` to preview one frame per second in `build/motor/survey/`. Open `0015.jpg` to check the overtake.

To render and verify all 40 seconds, install the [production tools](#prepare-the-production-tools) and run

```sh
./drive.sh
```

The script downloads the scene if needed, verifies it and runs `./scripts/drive-demo.sh riverside4k`. The [native renderer](../src/motor_viewer.hpp) combines four exposures per frame and records 960 frames at 3840 × 2160 and 24 fps. The steering, gauges and mirror views update with the simulation. The [stereo mix](../src/motor_sound.hpp) follows engine speed and nearby traffic.

The script runs [`life/verify.py`](../life/verify.py) to compare the master with all 960 frames before creating the 1080p copy. The check requires NumPy and Pillow in `.venv/bin/python`. Set `PYTHON` to use a different interpreter with those packages installed.

| Output | File |
| --- | --- |
| 4K master | `film/Perth - Riverside Drive 4K.mp4` |
| 4K web copy for GitHub Pages | `build/motor/riverside4k-web.mp4` |
| 1080p sharing copy | `film/Perth - Riverside Drive 1080p.mp4` |
| Verification report | `film/verification/drive.json` |

Once capture is complete, `./drive.sh --encode-only` repeats encoding and verification using the JPEGs in `build/motor/riverside4k/` and the 48 kHz stereo mix in `build/motor/riverside4k.f32`.

For just the two 4K movies, run `./scripts/drive-demo.sh riverside4k` after scene setup. Add `--encode-only` to reuse a complete capture. This path needs only the Python 3 standard library, `ffmpeg` and `ffprobe` alongside the native build tools. For a separate 1080p render, `./scripts/drive-demo.sh riverside` writes `film/Perth - Riverside Corridor.mp4`.

The legacy `--drive` option uses a fixed cockpit image. Its frames live in `build/drive/frames/`, and `src/encode.py drive` labels the resulting movies `(legacy)`. See the [film credits](../CREDITS.md#film-and-still-credits) when sharing.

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
