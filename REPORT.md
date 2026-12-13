# Perth: Synthetic Reality — production report

## Result

The main film is a continuous, 40-second 4K shot at 24 fps. It begins above the Civic Heart precinct, crosses the Swan River toward Elizabeth Quay, climbs over the waterfront and downtown towers, then banks west and looks back at the river and CBD. The 60-second edition repeats the full film before cutting back to the quay at 18 seconds. The camera holds for five seconds and moves around the frozen scene for ten, with a dusk-to-night lighting transition. The final five seconds now show the GitHub address and a QR code over the night view.

The scene is a geographic reconstruction with artist-estimated detail. The light, skyline and water read most convincingly on the river crossing. Repetition in homes, small tree crowns, rooftop plant, flat road markings and simplified waterfront buildings gives away the synthetic scene on closer inspection. The requested test with a Perth resident has not been conducted.

## How a frame is made

1. The C++20 host uses Objective-C++ for the Metal API. It uploads the geography, landmark and moving meshes, 12 instanced vegetation templates and a 16K ground atlas. Metal builds a triangle acceleration structure from the static terrain and landmark buffers. Python is used for offline geographic processing, geometry generation, image preparation, audio synthesis, editing and verification.
2. A cubic Hermite path interpolates time-stamped position, heading, pitch, roll and field of view. A separate absolute world clock drives vegetation, boats, traffic and wakes. The main film evaluates 16 subexposures per frame over 43% of the 24 fps frame period, about 1/56 s. A stratified horizontal offset and radical-inverse vertical offset smooth subpixel edges. The 8K stills use 32 spatial samples at a fixed instant.
3. A reversed-depth raster pass records albedo, normals, material IDs, emission and reflection strength. Analytically filtered windows include floor bands, frames, blinds and seeded occupancy. A directional depth map is regenerated once per exposure group at 8192 × 8192 for static and moving casters. Four filtered shadow comparisons soften its edges.
4. A compute pass reconstructs primary surface positions from depth. Local occlusion combines 12 screen-space samples and a cosine-weighted visibility ray for nearby eligible surfaces. The sun and sky provide directional and approximate hemispherical fill. Reflective facades and river pixels trace a secondary ray against the static scene and use barycentric interpolation at hits. Moving objects and separately instanced trees appear in direct views and shadows but are omitted from the reflection acceleration structure. Secondary shading is simplified.
5. The water shader differentiates eight bands of moving gradient noise, filters high frequencies by projected footprint, evaluates angle-dependent Fresnel response and adds wind variation, a solar highlight and analytic wake pairs. Blue-grey atmospheric extinction and a forward-scattering glow vary with distance and viewing direction. The sky uses the upper half of a licensed HDR image. Its sun is aligned to the low west-southwest key light at roughly 8.8° elevation.
6. Linear half-float colour accumulates before grading. Multiscale highlight bloom, slight horizontal streaks, mild lens distortion, vignetting, exposure compensation toward the sun, a filmic shoulder and fine grain create the final image. The lighting model is an approximation with a single secondary bounce. The camera treatment is an artistic interpretation of a cinema lens. It has no measured ALEXA sensor calibration.
7. TurboJPEG stores 4:4:4 quality-96 JPEG exposures. FFmpeg converts the full-range images to limited-range Rec. 709 4:2:0 H.264 and muxes the original 48 kHz stereo soundtrack as AAC. The longer edit reuses the opening video stream. A separate compositor draws the GitHub invitation and generates the QR code. Audio combines amplitude-modulated rotor harmonics, transmission noise, stereo air turbulence, passing vehicles and city ambience. The [sound notes](life/README.md) include loudness measurements.

## Scene and accuracy

| Element | Measured count |
| --- | ---: |
| Buildings and building parts in the regional mesh | 110,173 |
| Microsoft infill footprints | 22,452 |
| OSM heights or floor counts | 4,611 |
| Microsoft height matches | 29,291 |
| Terrain and regional geometry, triangles | 2,352,918 |
| Landmark triangles | 965,979 |
| Road, boat, lamp and vehicle triangles | 1,365,364 |
| Vegetation instances | 109,924 |
| Instanced vegetation triangles | 19,660,626 |
| Total submitted triangles per geometry pass | 24,344,887 |
| Vessels / animated wakes | 40 / 17 |
| Road vehicles / parked vehicles | 4,891 / 7,938 |

The map spans a 15.6 km square around the city centre. The outer terrain extends approximately 28 km from the origin with coarser remote relief and repeated suburban texture. The terrain uses conditioned 30 m surface data. Fine vertical features, streets, building heights, glazing, rooflines, gardens, vegetation and traffic are partly inferred. EQ West is shown at its full proposed envelope. The project represents several development stages. Individual streets and shore edges can show interpolation or overlap errors. The local metre grid is approximate.

The route compresses a multi-kilometre journey into 40 seconds. Its westward turn and climb are faster than a typical sightseeing flight. Helicopter vibration is subtle and procedural. Camera placement is for this virtual scene. The exported films use a fixed sky with a continuous lighting blend to night. From v1.0.1 both interactive viewers move the sun below the horizon as the lighting changes. Animated clouds, measured material scans, full light transport, simulated glass thickness and street-level interiors are outside the implementation.

## Evaluation and repeatability

I compared the waterfront silhouettes and relative building placement with a Perth aerial photograph from COMO, then used the supplied non-Perth reference for cloud exposure, atmospheric perspective, warm light and cool shadows. The review led to a different HDR sky, highlight compression, additional residential buildings and garden geometry, restored architectural roof detail, more porous foliage, ray-based ambient visibility and a replacement for regular wave patterns that produced visible bands. The camera was pitched up during the bank to retain the sun. [Aerial reference](https://www.comohotels.com/stories/como-the-treasury-three-day-itinerary) · [Landmark references and assumptions](landmarks/README.md)

A separate triangle-distance audit sampled the route at 480 Hz. Closest approach to the landmark mesh was 50.36 m near the 108 St Georges Terrace antenna at 27.2125 seconds. Minimum sampled regional mesh clearance was 104.78 m. The viewer test exercised pause, timeline seek, detach, lighting, preset selection, rejoin, playback and the reflection toggle. The viewer uses the same scene files and shaders in a native macOS window.

The world state is evaluated deterministically from seeded geometry and time. Two independent rerenders of frame 432 had mean absolute differences of 0.00145 and 0.00162 per 8-bit channel value relative to the delivered exposure. Both had a 99.99th percentile difference of three levels. Small rendering differences remain at individual pixels, so the JPEG hashes can vary between runs. [Repeatability data](docs/evidence/repeat.json)

## Release revisions

The timing table below covers the original UHD production on 13 December 2026. It excludes the later open-source packaging, portable viewer, portrait film and Civic Heart revisions. The v1.0.0 mesh adds 2,533 triangles to the original landmark layer. A fresh build from the filtered map and supplementary inputs reproduced all 33 reference data files by SHA-256 on the production Mac.

For this revision we rendered the opening and the return view again with the detailed towers. The updated native UHD exposures cover frames 0–119 and 752–959. The portrait exposures cover 0–119 and 776–959. Both versions reuse intervening exposures from the same camera paths. The revised buildings are outside the direct view there. A completely new run can differ in small off-camera reflections. The five-second ending replaces the original code graphic. The portrait edition adds an illustrated explanation of OpenStreetMap geometry, Copernicus elevations and estimated heights.

## Original production performance

The production machine was an Apple M1 Max MacBook Pro with 32 GPU cores, 10 CPU cores, 64 GB unified memory and Metal 4. The build used Apple Clang 21, runtime Metal shader compilation, SDL2, libjpeg-turbo and FFmpeg 8.0.1. The main renderer reported 3.663 GB of Metal allocations after scene setup at 4K and 4.481 GB for the 8K stills. These are device allocation snapshots and omit some CPU-side memory and transient resources.

| Run | Wall time | Sum of GPU command-buffer durations |
| --- | ---: | ---: |
| 960 flight frames | 569.343 s | 558.311 s |
| Eight 8K stills across three invocations | 56.932 s | 47.259 s |
| 241 orbit exposures including the held end image | 189.360 s | 183.245 s |

The main render took 9 minutes 29 seconds. The orbit took another 3 minutes 9 seconds. Encoding ran concurrently, as did the eight stills, so these intervals overlap. The ratio between GPU command-buffer durations and main renderer wall time was about 98.1%. That is a timing ratio, and it does not measure occupancy of individual GPU cores. Apple provides the GPU timestamps on completed command buffers. See the [flight](docs/evidence/flight-render.log), [orbit](docs/evidence/orbit-render.log) and [still](docs/evidence/stills.log) logs.

On 13 December 2026, work began around 11:34 AWST. An execution-limit interruption from roughly 11:47 to 16:42 accounts for most of the elapsed time. Production resumed at about 16:42 and the extended export finished at 16:57. Active preparation and rendering through export took approximately 28 minutes across the two intervals. The main JPEG sequence was generated from 16:44:49 to 16:54:15. The 40-second MP4 was ready at 16:54:23.

The original main encoder produced H.264 at approximately 94.8 Mb/s. Both streams run exactly 40 seconds. The extended film uses about 78.7 Mb/s of H.264 and runs exactly 60 seconds. The picture checks decoded and inspected all 960 JPEGs at 3840 × 2160. Their luminance means ranged from 86.67 to 128.99 on the 8-bit scale. Adjacent thumbnails showed no duplicates, blank images or flagged discontinuities. Comparing decoded movie thumbnails against the originals gave a mean absolute luma error of 2.76 levels and a worst frame mean of 2.93 levels. These checks screen for failures such as missing exposures and timing shifts. They do not establish human-perceived realism or rule out subtle shimmer.

## Verification record

The [reference logs](docs/evidence/) preserve the original timings, the [repeatability test](docs/evidence/repeat.json) and the [viewer test](docs/evidence/viewer.log). Follow the [render guide](docs/RENDER.md) to generate fresh checks for a new run. The film check decodes all 960 exposures and both streams. The extended check compares the opening 960 frames, tests the five-second hold, measures the lighting change and checks stability of the invitation. The portrait check samples all captions, the map stages and the stereo mix. A separate verifier decodes the QR at three points in each finished reveal, at two resolutions.

[UHD flight checks](docs/evidence/master.json) · [Reveal edit checks](docs/evidence/reveal.json) · [Portrait film checks](docs/evidence/portrait-checks.json) · [Civic Heart exposures](docs/evidence/civic-heart.json) · [Revision log](docs/evidence/civic-render.log)
