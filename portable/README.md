# Explore Perth in a browser

**[Launch the live WebGL 2 demo](https://elcronos.github.io/perth-synthetic-reality/)** · [Explore the original 3D experiment](../README.md) · [Read the prompt](../docs/ORIGINAL-PROMPT.md)

Orbit Elizabeth Quay, look west into the sunset or take a car across the city. This WebGL 2 edition runs on Windows, macOS and Linux. It includes five aerial viewpoints, a chase camera, moving traffic and a map. The [native Mac edition](../docs/RENDER.md#drive-the-city) adds the first-person cockpit, guided cruise and Metal film renderer.

## Single-file demo

With Python 3.10 or later, build a standalone viewer using the checked-in scene and standard library. No compiler, package installation or map key is required. Run the commands from the repository root.

**Windows PowerShell**

```powershell
py -3 portable\bundle.py
Start-Process .\build\release\perth-demo.html
```

**macOS or Linux**

```sh
python3 portable/bundle.py
```

Open `build/release/perth-demo.html` in current Chrome or Edge with hardware acceleration enabled. The file contains the scene, map, shaders and credits in about 18 MiB and works offline. Press **C** to drive, **M** for the map and **Esc** to return to orbit. On Windows, use `python` in place of `py -3` if the Python launcher is unavailable.

For static hosting, copy the generated file to `index.html`. The [v1.0.1 download](https://github.com/elcronos/perth-synthetic-reality/releases/download/v1.0.1/perth-demo.html) preserves the original orbit-only viewer.

## Run locally from source

Open a terminal at the **repository root** with Python 3 installed. Run one command.

**Windows PowerShell**

```powershell
py -m http.server 8080 --bind 127.0.0.1 --directory portable
```

**macOS or Linux**

```sh
python3 -m http.server 8080 --bind 127.0.0.1 --directory portable
```

Open [http://127.0.0.1:8080/](http://127.0.0.1:8080/) in a recent desktop browser with WebGL 2, hardware acceleration and gzip `DecompressionStream` support. Keep the terminal open. Press **Ctrl+C** to stop the server. If port 8080 is busy, choose a different port in both the command and the URL. When launching inside the portable folder, omit `--directory portable`.

If Python is installed as `python` use that command instead. A local HTTP server lets the browser load JavaScript modules and binary assets from the same origin. Opening the HTML through a file URL can block those requests.

## Try the controls

1. Start with **Elizabeth Quay**. Pause the automatic orbit with the button or **Space**.
2. Drag across the river to orbit. Drag vertically to raise or lower the camera. Use a mouse wheel or trackpad scroll to zoom. Dragging pauses the animation.
3. Slide **Sunset** toward **Night**. Notice how the windows and their reflections change while the camera is stationary.
4. Select **Swan River**, **West sunset** or **Rooftops**. Press **Play** to resume the orbit and animated ripples. The viewer starts paused when the browser requests reduced motion.
5. Select **Civic Heart** for a closer orbit above South Perth. The Mill Point tower is on the left of the shared podium, with the shorter Mends tower to its right. Drag to inspect the rounded end, then move the light slider to see the façade at night.

## Drive through the city

1. Press **Drive** (or **C**). A car starts in the left lane of The Esplanade, north of Elizabeth Quay, and a chase camera follows it.
2. Steer with the arrow keys or **W A S D**. Hold **Space** for the handbrake.
3. The car stops at buildings, at the river, at other moving cars and at the edge of the detailed city, 2.4 km from the centre.
4. The round map in the corner turns with the car. Press **M** for the full map, then click near a street. The car goes to a lane of the nearest road.
5. Press **G** while driving or viewing the map to open [Google Street View](https://developers.google.com/maps/documentation/urls/get-started#street-view-action) in a new tab. This sends the simulated car's position and heading to Google Maps only when you press **G**. The nearest available panorama may be on a different street. Street View needs internet access. The drive itself works offline.
6. Press **Esc**, **Stop driving** or a viewpoint to go back to the orbit.

The car physics ([drive.js](drive.js)), the map ([minimap.js](minimap.js)) and the road start ([roads.js](roads.js)) come from the mapz drive game. [collision.py](collision.py) makes `drive.gz` and `minimap.jpg` from `city.gz`, `ground.jpg`, `roads.json` and the checked-in [width lookup](../geo/road-widths.json). A cell is open water where the mesh has no terrain and no bridge deck. A cell is a building where a solid surface is more than 0.6 m above the road. Parked cars and trees are decorative. A dark contact patch grounds each vehicle while the city shadow maps remain static.

The [traffic model](traffic.js) simulates 160 nearby drivers. They keep left, follow the car ahead, brake for the player and go around a stopped car. [Vehicle detection](vehicles.py) identifies parked cars that lost detail when the city geometry was simplified. In drive mode the renderer replaces those fragments with full vehicles. Moving, parked and player cars share one [instanced mesh](car.js) with different roof profiles, body colours and tinted glass. The renderer skips cars outside the horizontal field of view and those blocking the chase camera.

In drive mode the roads show asphalt, kerbs and lane lines. `roads.json` holds the road centre lines of the mapz Perth scene, which come from OpenStreetMap ways. It has no service roads and no pedestrian streets. [collision.py](collision.py) cuts a road where its centre line is blocked, for example at a tunnel. [road_mesh.py](road_mesh.py) makes the road layer 8 cm above the terrain, and the layer is a part of `drive.gz`. A [City of Perth kerb survey](../geo/README.md#road-widths-and-parking) improves the paved width on 194 runs. The others use the original mapz estimate. Traffic uses the original lane count and width in both editions. Changing `roads.json` requires regenerating the matching width lookup before rebuilding the mesh.

## How the scene works

- [export.py](export.py) takes the same baked geometry as the film. It selects triangles by size and distance from central Perth, then replaces fine tree meshes with eight-face crowns. Building outlines, land cover, shoreline and elevation come from the [geographic pipeline](../geo/README.md). Some dimensions and architectural details are estimates.
- [viewer.js](viewer.js) decompresses the scene and uploads it to the GPU. Each vertex takes 16 bytes, down from 64 in the [native format](../FORMAT.md). The camera uses metre coordinates with east along X, elevation along Y and south along Z.
- At the scale of the whole city, the horizontal grid measures 12.5 cm. That can swallow a narrow fin or light strip. Civic Heart keeps every original landmark triangle, stores positions relative to the podium on a 1/256 m grid and uses a second shadow map focused on the towers. Bit 4 of the material field identifies these local coordinates.
- [shaders.js](shaders.js) projects a mirrored copy of the city below river level into an offscreen texture. A full-screen pass intersects the view ray with the water plane and distorts that reflection with moving noise. The regular city pass then draws land, buildings and trees. The slider lowers the sun from 8.8° above the horizon to 6° below it. The sun, its reflections and both shadow maps share one direction. Direct sunlight fades out at the horizon while the windows light up.
- The preview uses rasterisation, lower-resolution textures, simplified scenery and stationary vehicles in orbit mode. Drive mode adds traffic. Distant scenery fades into haze. Some small geometry can disappear or overlap near buildings. Use the macOS Metal version for ray-traced surfaces, a live mirror, frame-by-frame 4K export and the film's camera path.

## Rebuild the portable files

The repository already contains `city.gz`, `ground.jpg` and `sky.jpg`. To regenerate them after altering the original city, restore the full baked `data/` folder as described in the [main guide](../README.md). Use Python 3.12 with NumPy and Pillow from the project environment. From the repository root run the following on macOS or Linux.

```sh
.venv/bin/python portable/export.py
.venv/bin/python portable/verify.py --native data/landmarks.bin
```

On Windows use `.venv\Scripts\python.exe portable\export.py` with the same packages installed. Reload the browser after the exporter finishes. Rebuilding needs significantly more memory than viewing the scene.

After a new `city.gz`, make the drive data again. The step needs only NumPy and Pillow. The tests need Node 22 and pytest.

```sh
.venv/bin/python portable/collision.py
.venv/bin/python -m pytest tests
node --test tests/js/*.test.mjs
```

The repository already contains `roads.json`. To make it again, you need pyproj and the road graph of the mapz Perth scene.

```sh
.venv/bin/python portable/import_roads.py /path/to/mapz/web/perth/roads.json
```

The verifier checks the packed materials, both tower elevations and the image dimensions. With `--native` it also checks that every Civic Heart triangle survived export with the original material and a maximum coordinate error of half a grid step. Omit `--native data/landmarks.bin` to test only the included browser files.

## Credits

Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright). The adapted geographic data are available under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The scene also uses Microsoft Global ML Building Footprints under [CDLA-Permissive 2.0](CDLA-Permissive-2.0.txt), modified Copernicus terrain and the Industrial Sunset panorama from Poly Haven. Keep the [data notices](credits.txt) with the viewer. See the [project credits](../CREDITS.md) for sources and full terms.

## CAM Initiative navigation extension

The fork extends the existing viewer, not the Metal engine. Begin in **Drive** mode.
Choose **Destination** (or **Starting address** to reposition the car), enter a Perth street
address including WA, press **Find address**, and select the correct matching result.
The simulator plans a shortest-distance route through its own directed road network.
A blue route appears on both maps, accompanied by turn guidance, remaining distance,
3D street signs and current street. A substantial departure from the route triggers replanning.
Use **Pick map destination** for an offline destination, or enter latitude, longitude.
**North up**, **Street signs** and **Clear route** are independent controls. The simulation
does not take over steering. Click the scene to return keyboard focus to driving.

The address query goes to the public Open Land Fabric G-NAF geocoder only on deliberate
submission (no typing-time requests, reverse-geocoding or telemetry). A small in-memory
cache prevents repeat queries in the same session. A network outage does not affect local
routing, map picks or coordinate search. No private address data is bundled or persisted.
The search may return candidates: verify the selected address. The arrival target is a
nearby road, not the door or driveway.

The checked-in separate street-name snapshot contains 2,166 Main Roads WA lines (CC BY 4.0;
see Data credits), retrieved 25 December 2026. They are matched spatially and by bearing;
unmatched streets are labelled unavailable rather than invented. To refresh deliberately,
run `python portable/fetch_road_names.py`. Named labels are approximate and no names or labels alter the OSM-derived routing graph.
The Street signs switch now toggles real world-space sign geometry rather than a floating
HUD label. Generic blue-and-white WA-style street blades and posts are inferred at named
junctions, placed outside paved road envelopes where the terrain is clear. The boards use
the scene camera and depth buffer, so they scale in perspective and can be occluded by
buildings. Municipal sign styles and exact placement vary; these are not surveyed signs.

### Open street photographs

Select **Street photos** in Drive mode to load an optional historical street-level reference
image in the same viewer. **Refresh here** searches around the current simulated car;
Previous and Next browse nearby privacy-processed frames. The interface shows capture date,
distance from the lookup point and visible attribution. Images may depict another direction,
be years old, be unavailable at a given street, or be a flattened panoramic image.

Requests send only the simulated latitude and longitude to KartaView's public photo API
when the user opens or refreshes this panel; they never request device GPS. No background
lookups, scraping, image downloads into the project, or user location history. Requests are
limited client-side, and a network/API failure does not interrupt local driving.
Only active public frames marked as privacy-blurred and processed are shown from the
KartaView CDN; they are not used to texture or rebuild the synthetic city.

Photographs: © Grab and KartaView Contributors ·
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) ·
[KartaView terms](https://kartaview.org/terms) · [Photo API](https://kartaview.org/doc/photos).
The original photograph, licence and credits are linked from each frame. No KartaView image
files are bundled or relicensed with the MIT source code.

Optionally import a locally held, appropriately licensed WGS84 parcel GeoJSON
(FeatureCollection of Polygon/MultiPolygon; maximum 5 MB and 120,000 vertices). Orange
boundary rings appear on maps; only geometry is retained in memory. No Landgate parcel
dataset is redistributed by this fork.

The playable area is the original ~2.4 km radius around central Perth. Routes respect
one-way edges and cut ends in the current model, but the simulated road graph is not an
authoritative transport navigation database: turn restrictions, updates, addresses on
divided roads, access points and road names may be incomplete or inaccurate. Do not
use it as live guidance while actually driving.

### CAM hosting

The separate GitHub Pages workflow validates the browser bundle and uploads only the static
single-file viewer. Repository Settings → Pages must use GitHub Actions. After the initial
deployment, configure a custom subdomain (suggested `perth.cam-initiative.org`) in Pages,
then set that subdomain's DNS CNAME to `cam-initiative.github.io` and enable HTTPS after
validation. Do not change the existing CAM site DNS. The subdomain is not provisioned by
this repository's source files alone.

### Experimental photo-textured street: The Esplanade

[Launch the dedicated pilot](https://cam-initiative.github.io/perth-synthetic-reality/?pilot=esplanade).
The viewer drops the car onto the eastbound lane just before Howard Street, in a
driver's-eye camera. Use WASD or arrow keys to drive. Photo textures toggles the
two photographed lower facade patches at 28 and 18 The Esplanade on or off;
Driver view / Chase view changes camera, Return to start repositions the car,
and Navigation restores address search and route guidance.

The photographs are original, privacy-processed KartaView captures from 6 August
2019. They are not projected as a fullscreen picture: the surfaces match two
existing road-facing building planes in the baked city mesh, with manually chosen
source-image control points mapped via a projective homography to the 3D facade
rectangles. Their visible pixel effect is verified against identical WebGL frames
with the layer enabled and disabled. No moving cars, pedestrians or entire street
scenes are used as facade control regions. The source photographs, camera/geometry
calibration, road surfaces, foliage and historic appearance may differ from reality.
Only two lower frontages are textured; the remaining geometry is synthetic.
The photos are a limited visual experiment, not a photogrammetric/survey-grade
reconstruction. No runtime KartaView calls are made for the bundled textures.

See [pilot image credits and source photographs](pilot-images/README.md)
for original files, creator attribution, dates and licence (CC BY-SA 4.0).
The ordinary viewer is unchanged unless launched with the pilot URL.
