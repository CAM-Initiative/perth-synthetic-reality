# Perth · Synthetic Reality

Fly from South Perth across the Swan River, pause over Elizabeth Quay and move the sun below the horizon. The city starts as **OpenStreetMap roads and building outlines**. A Python pipeline turns those outlines into geometry, and a custom C++ and Metal renderer gives the city its glass, shadows and moving water.

[**Try the offline demo**](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-demo.html) · [**Watch the 60-second explainer**](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-openstreetmap-4x5.mp4) · [**Get the release**](https://github.com/elcronos/perth-synthetic-reality/releases/tag/v1.0.0) · [**Copy the build prompt**](PROMPT.md) · [**Render in 4K**](docs/RENDER.md)

![Perth's skyline and the double-arched Elizabeth Quay bridge seen across the Swan River in the native renderer](docs/images/swan.jpg)

*Rendered over the Swan River at 15.5 seconds. Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) · [All data and lighting credits](CREDITS.md)*

## Choose a starting point

| Goal | What you need | What you get |
| --- | --- | --- |
| [Explore in a browser](#run-the-browser-demo) | A recent WebGL 2 browser on Windows, Linux or macOS | Five views, orbit, zoom and a lighting slider. The compact city comes with the code. |
| [Fly the movie camera](#run-the-native-mac-demo) | Apple silicon Mac, developer tools, Homebrew and the scene download | The full scene, ray-traced reflections, animated traffic, frame stepping and free flight. |
| [Rebuild the city](docs/RENDER.md#rebuild-the-geography) | Release inputs, uv, FFmpeg and a few GB of working memory | The complete path from vector data to mesh buffers, textures and stereo sound. |
| [Understand the project](#how-the-city-is-made) | Just this page | A guided tour with source links, a project prompt and four architectural studies. |

## Run the browser demo

**Fastest option.** [Download perth-demo.html](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-demo.html) and open the saved file in Chrome, Edge, Safari or Firefox with hardware acceleration enabled. The 12 MB file includes its own geometry, shaders, textures and credits. It runs offline. Choose **Civic Heart** from the dropdown to inspect the twin towers.

### Run from source

[Download the source ZIP](https://github.com/elcronos/perth-synthetic-reality/archive/refs/heads/main.zip) and extract it, or clone with Git.

```sh
git clone https://github.com/elcronos/perth-synthetic-reality.git
cd perth-synthetic-reality
```

Open a terminal in the folder containing this README. Start a local web server with **one** of these commands.

**Windows PowerShell**

```powershell
py -m http.server 8080 --bind 127.0.0.1 --directory portable
```

**macOS or Linux**

```sh
python3 -m http.server 8080 --bind 127.0.0.1 --directory portable
```

Open **[127.0.0.1:8080](http://127.0.0.1:8080/)**. Select **Civic Heart**, drag to orbit, scroll to zoom, then slide from **Sunset** to **Night**. Space pauses the orbit. Press Ctrl+C in the terminal to stop the server.

The [browser demo](portable/README.md) uses 804,479 triangles and a mirrored river pass. It runs locally without keys or a map service. Vehicles are static. We tested Chromium on macOS, including mobile-size layouts. Windows and Linux use the same static files. Testing on those operating systems is pending.

## Run the native Mac demo

The production machine was an M1 Max MacBook Pro. The renderer checks for Metal ray tracing support. Install [Apple Command Line Tools](https://developer.apple.com/documentation/xcode/installing-the-command-line-tools) and [Homebrew](https://brew.sh/) first. If the developer tools are missing, run `xcode-select --install` and let the installer finish. Then, inside the repository, run

```sh
brew install sdl2-compat jpeg-turbo
./View\ Perth.command
```

The launcher builds the source locally, downloads the [scene ZIP](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-scene.zip) on first use and checks its SHA-256. Allow about 2 GB of free disk for the download and extracted assets. The build also recognises an existing Homebrew SDL2 installation. If an archive lost executable permissions, run `chmod +x ./*.sh ./*.command scripts/*.sh` once.

**Try the reveal.** Scrub to 18 seconds. Select **Detach camera**, drag to look around, then change the light. The boat wakes remain fixed because the camera and the simulation use separate clocks. Press **R** to rejoin the flight. The viewer is silent. The exported films include stereo audio.

| Control | Action |
| --- | --- |
| Space · ← / → | Pause or play · move one frame |
| 1 / 2 / 3 / 4 / 5 | Flight, Elizabeth Quay, Kings Park, rooftops, Civic Heart |
| F · drag · scroll | Detach or rejoin · look around · change lens |
| W A S D · E / Q · Shift | Move · rise or descend · travel faster |
| N · [ / ] | Toggle night · adjust lighting gradually |
| R · Home · Esc | Resume on the path · restart · quit |

For a first still, render frame 432 with four samples. This writes `build/first/0432.jpg`.

```sh
./build/perth 1280 720 4 432 432 build/first 1 --still
```

## How the city is made

![A real Perth map progresses from streets to building outlines to a tilted terrain surface and three-dimensional massing](docs/images/map-stages.jpg)

*This teaching diagram uses 1,034 road features and 899 simplified building outlines around the quay. © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). Heights include estimates.*

1. **Put Perth on a metre grid.** [The extractor](geo/extract.py) reads a dated OSM extract, selects roads, riverbanks, parks, piers and buildings, and converts longitude and latitude to a local grid. A point 0.001° east of the origin is approximately 94.5 metres east in this scene.
2. **Separate hills from rooftops.** [The terrain pass](geo/elevation.py) filters Copernicus GLO-30 surface heights and shapes the shore around a common water level. Sampling the result every four metres smooths the mesh while the source resolution remains about 30 metres.
3. **Give each outline a height.** [Footprint matching](geo/supplement.py) uses Microsoft building data to fill gaps. [The city builder](geo/city.py) prioritises mapped heights or floor counts, then matched predictions, then estimates from building type and context. The regional mesh contains 110,173 buildings and building parts.
4. **Replace important silhouettes.** [The landmark generator](landmarks/build.py) reserves individual footprints for the Bell Tower, quay bridge, Civic Heart and major CBD towers. [The movement and foliage passes](life/README.md) add 109,924 vegetation instances, vehicles, boats and wakes.
5. **Render the light.** [Metal shaders](src/perth.metal) rasterise the visible surfaces and trace rays from water and reflective windows into the static scene. Sixteen subexposures per movie frame smooth geometry and motion. Try switching reflections off in the viewer while looking across the water.
6. **Freeze the world.** [The camera path](src/camera.hpp) supplies the camera position independently of world time. In the reveal, the simulation stays at 18 seconds while the camera circles the quay and the windows light up.

## A closer look at Civic Heart

| Mill Point and Mends towers | Glazed crown against the CBD |
| --- | --- |
| ![Both towers and the shared podium at dusk](docs/images/civic/0000.jpg) | ![Sloped fins, crown glazing, service screens and horizontal bands](docs/images/civic/0001.jpg) |
| ![South-facing view of the pool deck and lower tower](docs/images/civic/0002.jpg) | ![Looking up at the curved corner and illuminated facade](docs/images/civic/0003.jpg) |

In the [building study](landmarks/README.md), compare the curved front with the flat side. Narrow fins form the sloping crown, and the balcony slabs wrap around the shorter tower. These are original procedural reconstructions informed by several reference views. The photographs are excluded. Render the four views locally with

```sh
./build/perth 3072 2304 24 0 3 film/civic-heart 1 --civic
```

## Learn, reproduce and contribute

- [Reproduction prompt](PROMPT.md) covers a fresh checkout and a new project starting from an empty folder.
- [Rendering guide](docs/RENDER.md) covers release assets, 4K movies, the portrait map lesson, narration and verification.
- [Scene buffer layout](FORMAT.md) describes the units, material IDs and vertex layout for other renderers.
- [Production report](REPORT.md) records the original performance measurements, scene complexity and limitations.
- [Watch the 4K reveal](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-reveal-4k.mp4) or [get the 4:5 ambient cut](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-ambient-4x5.mp4) for your own narration.
- [Narration](docs/narration.txt) and [subtitles](docs/narration.srt) accompany the [4:5 explainer](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-openstreetmap-4x5.mp4).

The skyline combines mapped locations, measured dimensions and inferred details from several development stages. Roof plant, gardens, occupancy and traffic are procedural. This is an aerial visualisation with approximate distances and heights. For changes, include a reproducible camera position, the commands you ran and a before/after view. Keep large scene outputs out of Git and document the rights for any new source.

## Licence and attribution

Original code and documentation are [MIT licensed](LICENSE). Retain the copyright and permission notice. Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), adapted geographic database under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). Additional buildings come from [Microsoft](geo/CDLA-Permissive-2.0.txt), terrain from Copernicus and sky from Poly Haven. See [CREDITS.md](CREDITS.md) for the complete notices and [release assets](https://github.com/elcronos/perth-synthetic-reality/releases/tag/v1.0.0) for the database and inputs.

Terrain produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved.
