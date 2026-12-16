<h1 align="center">Perth · Synthetic Reality</h1>

<p align="center">
  Could <strong>GPT-6.3 Astra Ultra</strong> build a 3D city from open maps, write its own renderer and fly a camera through it?
</p>

<p align="center">
  <strong><a href="https://elcronos.github.io/perth-synthetic-reality/">Explore Perth in 3D</a></strong> &nbsp;·&nbsp;
  <a href="https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-reveal-4k.mp4">Download the 4K film</a> &nbsp;·&nbsp;
  <a href="docs/ORIGINAL-PROMPT.md">Read my original prompt</a> &nbsp;·&nbsp;
  <a href="#run-it-yourself">Run it yourself</a>
</p>

![A ferry crosses the Swan River towards the camera, with the double arches of Elizabeth Quay Bridge and the Perth skyline behind it](docs/images/swan.jpg)

*Over the Swan River, 15.5 seconds into the flight. Rendered in C++ and Metal. Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright) · [Full credits](CREDITS.md)*

## The experiment

I wanted to explore the 3D capabilities of **GPT-6.3 Astra Ultra**. Perth gave me a way to judge the result. The bend of the Swan River, the spacing of the towers and the shape of the bridge at Elizabeth Quay all have to make sense from more than one angle.

Here’s how I opened [the original prompt](docs/ORIGINAL-PROMPT.md).

> Create a breathtaking, 40-second photorealistic cinematic flight over Perth, Western Australia, rendered entirely using a custom GPU-accelerated rendering engine that you develop in C++ or Rust.

The most revealing instruction came later in the same prompt.

> Separate the camera trajectory from the world simulation so that the footage can be paused at any frame, the camera repositioned and the same moment rendered from an entirely different perspective.

You can see that test in the [60-second film](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-reveal-4k.mp4). The first 40 seconds follow one continuous flight from South Perth across the river and up through the CBD towards Kings Park. Then the film returns to **00:18**. Watch the clock in the lower left as the camera circles the quay and the lights come on.

| 00:42 · Flight paused | 00:53 · Camera detached |
| --- | --- |
| ![The waterfront at sunset, paused at simulation time 18 seconds](docs/images/quay-sunset.jpg) | ![A higher view looking west past the lit towers, still at simulation time 18 seconds](docs/images/quay-night.jpg) |

**What came from the prompt?** I specified the route, asked for real geographic data and left the graphics backend open. Astra used Python to turn map features into geometry and built the film renderer in C++ and Metal. In later passes I supplied reference photos for Civic Heart, asked for a visual explanation of the map pipeline and requested a browser version anyone could open.

[Read the full brief verbatim](docs/ORIGINAL-PROMPT.md) · [Reproduce this checkout](PROMPT.md#run-this-project) · [Start from an empty folder](PROMPT.md#start-with-an-empty-folder)

## Run it yourself

### Drive through Perth

**Apple silicon Mac** · Open **Drive Perth.app** if you have a packaged build. From this checkout, follow the [native setup](docs/RENDER.md#drive-the-city) and double-click [Drive Perth.command](Drive%20Perth.command). The drive starts on Riverside Drive at sunset. Press **V** for the [4.85 km foreshore cruise](docs/RENDER.md#foreshore-cruise) from Plain Street past the Bell Tower, Elizabeth Quay and the Old Swan Brewery to the map edge on Mounts Bay Road. Press **B** to try the turn into Barrack Square. Steer with **WASD** or the arrows. Press **C** and drag to see the car from the side. Press **M** to jump to a street or browse the [photo guide](references/ATTRIBUTION.md), **N** for night and **H** for the controls. **G** opens Google Street View near the current 3D camera in your browser.

The [WebGL contribution by agileandy](https://github.com/elcronos/perth-synthetic-reality/pull/1) supplies the road network, driving and map features. The Metal version adds a right-hand-drive 3D cockpit, working instruments, a live rear-view mirror, detailed cars, changing reflections and stereo sound. Across the 182 km road network, the native scene uses mapped pavements and shopfronts, street furniture, and planting locations from the City of Perth and OpenStreetMap. [City kerb lines](geo/README.md#road-widths-and-parking) inform 21 km of road widths. Select **Wellington Buildings** in the photo guide to compare the corner of William and Wellington Streets with the model, then press **W** to drive north from Murray Street.

**Windows, macOS or Linux** · Build the [single-file browser edition](portable/README.md#single-file-demo) from this checkout, open it and select **Drive**. It has a chase camera and the interactive map. The original hosted release linked below predates the new driving controls.

To make a 40-second film without the map or controls, run `./scripts/drive-demo.sh cinema` on a Mac with the [native setup](docs/RENDER.md#drive-the-city). It saves `film/Perth - City at Dusk.mp4`. The four cockpit shots follow Riverside Drive, Terrace Road, James Street and William Street.

For the original fixed-camera shot, [render the Riverside Drive film](docs/RENDER.md#drive-into-perth-at-sunset) on an Apple silicon Mac. The 40-second shot follows the westbound lanes along the Swan River towards Barrack Square.

### Explore in a browser

**[Open the live demo](https://elcronos.github.io/perth-synthetic-reality/)** on Windows, macOS or Linux in a recent browser with WebGL 2 and hardware acceleration. The whole scene loads in one 12 MB HTML file. No installation or API key is required.

1. Start at **Elizabeth Quay**. Drag to orbit and scroll to zoom. Press **Space** to pause or resume.
2. Choose **Civic Heart** from the five viewpoints and look up at the sloping glass crown.
3. Choose **West sunset** and move the **Sunset → Night** slider. Watch the sun drop below the horizon and its reflection fade from the river.

For offline use, [download the same HTML file](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.1/perth-demo.html) and double-click it. The WebGL viewer uses lighter geometry, mirrored water and stationary traffic. The native Mac app adds the film timeline, free flight, moving traffic and ray-traced reflections.

<details>
<summary><strong>Run the web version from source on Windows, macOS or Linux</strong></summary>

[Download and extract the source ZIP](https://github.com/elcronos/perth-synthetic-reality/archive/refs/heads/main.zip) or clone the repository. Open a terminal in the folder containing this README and start a local server with Python 3.

**Windows PowerShell**

```powershell
py -m http.server 8080 --bind 127.0.0.1 --directory portable
```

**macOS or Linux**

```sh
python3 -m http.server 8080 --bind 127.0.0.1 --directory portable
```

Visit [127.0.0.1:8080](http://127.0.0.1:8080/) and keep the terminal open. Press **Ctrl+C** to stop the server. The [browser guide](portable/README.md) covers rebuilding the single HTML file and troubleshooting. The viewer was tested in Chrome on macOS, including a narrow screen layout. Windows and Linux testing is still pending.

</details>

### Fly the original camera on Mac

Use an **Apple silicon Mac** with Metal ray tracing support, [Apple Command Line Tools](https://developer.apple.com/documentation/xcode/installing-the-command-line-tools), [Homebrew](https://brew.sh/) and about 2 GB of free disk space. Run `xcode-select --install` first if you need the developer tools.

```sh
git clone https://github.com/elcronos/perth-synthetic-reality.git
cd perth-synthetic-reality
brew install sdl2-compat jpeg-turbo
./View\ Perth.command
```

The launcher builds the viewer, downloads the [329 MiB scene](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-scene.zip) on first use and verifies its SHA-256. On subsequent visits, double-click **View Perth.command**.

**Recreate the reveal.** Pause at 18 seconds, choose **Detach camera**, drag to look around and press **N** for night. The ferry wakes stay in place. Press **R** to resume the flight. The app is silent. The films include stereo audio.

<details>
<summary><strong>Mac controls and first render</strong></summary>

| Control | Action |
| --- | --- |
| Space · ← / → | Play or pause · step one frame |
| 1 / 2 / 3 / 4 / 5 | Flight, Elizabeth Quay, Kings Park, rooftops, Civic Heart |
| F · drag · scroll | Detach or rejoin · look around · change lens |
| W A S D · E / Q · Shift | Move · rise or descend · travel faster |
| N · [ / ] | Toggle night · adjust lighting gradually |
| R · Home · Esc | Resume on the path · restart · quit |

After closing the viewer, render frame 432 (18 seconds at 24 fps) with four samples. Look for `build/first/0432.jpg`.

```sh
./build/perth 1280 720 4 432 432 build/first 1 --still
```

If an extracted ZIP lost its executable permissions, run `chmod +x ./*.sh ./*.command scripts/*.sh` in the project folder. The [rendering guide](docs/RENDER.md) covers the full 4K sequence, audio and export.

</details>

## How the city is made

![Four stages of the Perth map showing streets, building outlines, a tilted terrain surface and extruded buildings](docs/images/map-stages.jpg)

*The diagram follows 1,034 road features and 899 simplified building outlines around Elizabeth Quay. Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). Some heights are estimates.*

1. **Trace the city.** [The map extractor](geo/extract.py) reads OpenStreetMap roads, riverbanks, parks, piers and building outlines. It converts latitude and longitude to a local grid in metres so that streets, bridges and buildings line up.
2. **Shape the ground.** [The elevation pipeline](geo/elevation.py) filters trees and rooftops from the Copernicus GLO-30 surface model and aligns the shore with the water. The source resolution is about 30 metres.
3. **Raise the buildings.** [Footprint matching](geo/supplement.py) fills gaps with Microsoft building data. [The mesh builder](geo/city.py) uses mapped heights or floor counts first, then matched predictions and local estimates. The regional mesh contains **110,173 buildings and building parts**.
4. **Add the details that identify Perth.** [Landmark models](landmarks/build.py) replace generic extrusions at sites such as the Bell Tower, the quay bridge and Civic Heart. [The scene generators](life/README.md) add trees, road traffic, ferries and wakes.
5. **Light the scene.** [Metal shaders](src/perth.metal) draw the visible surfaces and trace rays into the static scene for reflections in glass and water. The renderer combines 16 exposures for each film frame to smooth edges and motion.
6. **Move the camera independently.** [The camera code](src/camera.hpp) interpolates position, orientation and lens settings along the flight path. Holding the world clock at 18 seconds lets the camera move while every boat stays put.

[Download the narrated 4:5 walkthrough](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-openstreetmap-4x5.mp4) to see the map become a city at **00:18**. [Narration](docs/narration.txt) · [Subtitles](docs/narration.srt) · [Ambient version](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.0/perth-ambient-4x5.mp4)

## A closer look at Civic Heart

A building outline tells you where a tower stands. It leaves out the curve of the glass, the slope of the crown and the way the balconies meet the podium. I supplied four reference angles for this revision. The images below are renders of the [procedural model](landmarks/README.md). The reference photographs remain outside the repository.

| Mill Point and Mends towers | Glazed crown against the CBD |
| --- | --- |
| ![Both towers and the shared podium at dusk](docs/images/civic/0000.jpg) | ![Sloped fins, crown glazing, service screens and horizontal bands](docs/images/civic/0001.jpg) |
| ![South-facing view of the pool deck and lower tower](docs/images/civic/0002.jpg) | ![Looking up at the curved corner and illuminated facade](docs/images/civic/0003.jpg) |

Select **Civic Heart** in the [live viewer](https://elcronos.github.io/perth-synthetic-reality/) or press **5** in the Mac app. To render these four views on Mac, run the following after the native setup.

```sh
./build/perth 3072 2304 24 0 3 film/civic-heart 1 --civic
```

## Results and limits

The original **40-second flight** consists of **960 frames at 3840 × 2160 and 24 fps**. The [render log](docs/evidence/flight-render.log) records **9 minutes 29 seconds** for those frames on an M1 Max MacBook Pro with 64 GB of unified memory.

The original build and export took about **28 minutes of active work** across two sessions. A usage limit interrupted the run for nearly five hours. The browser viewer, Civic Heart revisions, portrait edits and open-source packaging came later. The [production report](REPORT.md) gives the timeline, repeatability checks and GPU measurements.

Photorealism was the goal. The river crossing holds up best. Repeated roofs, simplified trees and estimated façades are easier to spot up close. The model combines several stages of Perth’s development, and some heights are inferred. The original prompt’s test with a Perth resident is still open.

## Reproduce or contribute

| I want to… | Start here |
| --- | --- |
| Repeat the experiment | [Original prompt](docs/ORIGINAL-PROMPT.md) · [Two edited prompts for reruns](PROMPT.md) |
| Rebuild Perth from source data | [Geography guide](geo/README.md) · [Rebuild commands](docs/RENDER.md#rebuild-the-geography) · [Inputs and checksums](https://github.com/elcronos/perth-synthetic-reality/releases/tag/v1.0.0) |
| Render the film or change the flight path | [4K production guide](docs/RENDER.md) · [Camera keyframes](src/camera.hpp) |
| Adapt the scene to another renderer | [Buffer layout and units](FORMAT.md) · [WebGL implementation](portable/README.md) |

For a visual change, include a camera position, the commands you ran and a before-and-after view. Keep large generated files out of Git and document the source and reuse terms of any new data.

## Licence and attribution

The original code and documentation use the [MIT licence](LICENSE). Retain the copyright and permission notice. The films, geographic data and third-party assets have separate terms. See [CREDITS.md](CREDITS.md) for the full notices.

Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). The adapted geographic database is available under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). Additional buildings come from [Microsoft](geo/CDLA-Permissive-2.0.txt) and the sky from [Poly Haven](https://polyhaven.com/a/industrial_sunset_puresky).

Terrain produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved.
