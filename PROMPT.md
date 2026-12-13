# Prompts for Perth · Synthetic Reality

I used **GPT-6.3 Astra Ultra** to explore how far a coding model could take a 3D project, from reading real map data to writing a renderer and moving a camera through the result.

| Goal | Which prompt to use |
| --- | --- |
| See exactly what I asked | [Original prompt, verbatim](docs/ORIGINAL-PROMPT.md). It specifies the route, geographic accuracy, cinematography and how to move the camera while the scene stays frozen. |
| Run the published project | [Run this project](#run-this-project). Start with the repository and the [versioned assets](https://github.com/elcronos/perth-synthetic-reality/releases/tag/v1.0.0). |
| Build your own version | [Start with an empty folder](#start-with-an-empty-folder). This version includes technical decisions and refinements from later iterations. |

## What changed after the first prompt

- **Geography.** I suggested OpenStreetMap, Overture Maps and Western Australian data sources. The [published inputs](CREDITS.md) use OpenStreetMap for streets and outlines, Microsoft footprints for gaps and Copernicus elevations for terrain.
- **Visual feedback.** I supplied an aerial photograph from a different city for the quality of the light and haze, then four views of South Perth’s [Civic Heart](README.md#a-closer-look-at-civic-heart) for its geometry. The reference images are excluded from the release.
- **The reveal.** I asked for a 60-second edit that returns to Elizabeth Quay, stops the simulation and moves the camera from sunset into night. A later request replaced the closing code display with an invitation to try the project on GitHub.
- **Sharing the result.** I asked for a narrated 4:5 explanation of the map process, open-source code and a [single-file browser viewer](https://elcronos.github.io/perth-synthetic-reality/). The native Metal app runs the flight. The WebGL 2 companion offers five viewpoints and interactive lighting.

The two copyable prompts below are edited for repeatability. The [production report](REPORT.md) records the actual timing, hardware, visual compromises and results.

## Run this project

```text
Reproduce the Perth flight in this checkout. Read README.md, docs/RENDER.md,
FORMAT.md and CREDITS.md first. Preserve the user's existing renders and local
edits. Work in a fresh output directory if a previous run is present.

1. Inspect the operating system, GPU, available memory, disk and dependencies.
   On Windows or Linux, serve portable/ on loopback. Check all five cameras,
   pause, zoom, the sunset-to-night slider and the Civic Heart crown. Report
   that the full Metal pipeline requires a compatible Mac.
2. On an Apple silicon Mac, download and verify the pinned scene with
   ./scripts/assets.sh scene. Build the native renderer and exercise its
   viewer smoke test. Render one low-resolution frame at 18 seconds.
3. For the data rebuild, use a second clean checkout. Fetch the versioned
   inputs, then run ./scripts/rebuild.sh. Inspect each SHA-256 difference
   against the reference manifest. Do not use untrusted pickle files.
4. Render the 960-frame flight and the 241 camera exposures for the orbit.
   Produce the 40-second UHD master, the 60-second reveal and both 4:5 cuts.
   Follow docs/RENDER.md for audio, caption, overlay and encoding order.
   Produce four Civic Heart studies. Preserve the actual map attribution.
5. Verify every movie by decoding it. Check the first 960 widescreen frames
   agree, inspect the map lesson and run the end-card QR test. Report run
   times measured on this host, output paths, and any deviations or limitations.
```

## Start with an empty folder

```text
Create a cinematic 40-second aerial flight over Perth, Western Australia.
Write the core GPU renderer yourself in C++20 and Metal, with an Objective-C++
host. Use Python for the offline geography and mesh pipeline, sound and video
assembly. Build a playable scene with a deterministic world clock. Prioritise
the appearance of the film and a recognisable Perth skyline.

Begin with real open map data. Get a dated Perth OpenStreetMap extract.
Extract roads, water polygons, the Swan foreshore, building footprints and
parts, vegetation, bridges and ferry piers. Preserve IDs and licences. Strip
unneeded edit metadata and contact fields from any redistributed input.
Set the origin at longitude 115.855 E, latitude 31.960 S, with X east, Y up,
Z south in metres. Use a 15.6 km working square and coarser distant terrain.
Condition the Copernicus GLO-30 surface model to reduce rooftop and canopy
artefacts. Align the waterline at Y=0. Supplement missing buildings and heights
with Microsoft Global ML Building Footprints. Prefer mapped heights, then
levels, then matched estimates, then seeded estimates. Describe the uncertainty.

Extrude footprints, triangulate roofs and reserve hero sites for individual
models. Model both Civic Heart towers on the shared podium, the curved glazing,
sloping finned crown, warm light bands and pool deck. Include Mends Street
Jetty, Elizabeth Quay's bridge and ferries, the Bell Tower, the Ritz-Carlton,
Central Park, Brookfield Place, 108 St Georges Terrace and the Narrows.
Use licensed architectural references. Keep photographs out of the distributed
package unless their rights allow inclusion. Add traffic, animated ferries and
wakes, street furniture, gardens, instanced trees and landmark roof plant.

Create one continuous 3840 x 2160 shot at 24 fps, with these beats.
  0–8 s    Begin above South Perth, pass Civic Heart and reveal the CBD.
  8–18 s   Cross the Swan at low altitude. Show glass and water reflections.
  18–28 s  Pass Elizabeth Quay and climb between the towers.
  28–40 s  Bank west toward Kings Park, hold the sun, then look back.

Sample a smooth spline for position, orientation and lens. Use real world
scale, a low western sun, an attributed HDR sky, depth haze, filtered
shadows, occlusion, ray-traced reflections in glass and water, wind ripples,
Fresnel highlights, subtle bloom, shutter sampling and restrained colour.
Generate stereo rotor, air and traffic ambience. Render and inspect previews
before the main pass. Check landmark silhouettes and camera clearance.

For a separate one-minute reveal, return to simulation time 18 at second 40,
hold for five seconds, orbit the frozen quay while relighting to night over
ten seconds, then show a legible invitation to try the actual published demo
on GitHub. Encode its real URL into a QR code and test it after compression.
Create a native 4:5 reframe with original narration and subtitles. Explain
the map prompt by showing roads, footprints, terrain and extrusion using the
same Perth dataset. Use verified measurements for timing claims.

Deliver source, checksummed inputs, baked geometry, an interactive macOS
viewer, a simplified WebGL 2 companion for other systems, render scripts,
attribution, verification results and a clear README. Test a fresh checkout.
Keep the code licence separate from dataset terms. Report any estimated
geometry, unverified platforms, rendering limitations and actual elapsed time.
```
