# The original Perth prompt

This is the brief I gave GPT-6.3 Astra Ultra to explore its 3D capabilities. Compare the targets below with the [production report](../REPORT.md) for measured results and limitations, or use the [reproduction prompts](../PROMPT.md) to run the experiment yourself.

---

Create a breathtaking, 40-second photorealistic cinematic flight over Perth, Western Australia, rendered entirely using a custom GPU-accelerated rendering engine that you develop in C++ or Rust.

The result should be virtually indistinguishable from real aerial cinematography captured using a high-end cinema camera mounted on a helicopter. It must not look like a video game, a Google Earth recording, a low-poly environment or a conventional computer-generated animation.

**The flight**

Create a single continuous cinematic shot with no cuts.

- 0–8 seconds: Begin above South Perth, flying over the residential buildings and towards the South Perth Foreshore. Gradually reveal the Perth CBD skyline across the Swan River.
- 8–18 seconds: Descend gently as the aircraft crosses the Swan River towards Elizabeth Quay. Capture the ferries, boats, realistic water reflections and golden sunlight reflecting off the buildings.
- 18–28 seconds: Approach Elizabeth Quay, passing above the waterfront and the Bell Tower before ascending over the CBD. Reveal the architectural detail, traffic, rooftop infrastructure and reflections between skyscrapers.
- 28–40 seconds: Gradually bank west towards Kings Park, revealing a spectacular panoramic view of the CBD, Swan River and South Perth under the setting sun.

The sun should be low on the western horizon, producing beautiful atmospheric scattering, long shadows and warm directional lighting.

**Geographical accuracy**

This is the real Perth, not a fictional city inspired by Perth.

Research and acquire the best legally accessible geospatial data, building footprints, elevation models, architectural references and aerial imagery available.

Use OpenStreetMap, Overture Maps, Western Australian government geospatial datasets and other suitable sources where licensing permits.

Accurately reconstruct:

- South Perth Foreshore and Mends Street Jetty.
- The Swan River shoreline and its actual width and curvature.
- Elizabeth Quay, including its pedestrian bridge and ferry terminals.
- The Bell Tower.
- The Ritz-Carlton and surrounding waterfront developments.
- Central Park Tower.
- Brookfield Place.
- 108 St Georges Terrace.
- Perth's recognisable CBD skyline.
- Kings Park, Mount Eliza and the Narrows Bridge.

Preserve real-world geographic coordinates, relative building heights, architectural silhouettes, street layouts and landmark orientations.

Where high-quality assets are unavailable, procedurally reconstruct buildings using architectural references, accurate dimensions and physically based materials. Prioritise the buildings visible along the flight path.

Do not substitute generic skyscrapers for iconic Perth landmarks.

**Rendering engine**

Develop your own GPU-accelerated renderer using C++ or Rust. Choose the rendering backend, algorithms and architecture that maximise achievable visual fidelity within the available hardware and execution budget.

You may use appropriate third-party libraries and publicly available licensed assets, but implement the core rendering pipeline yourself. Do not simply orchestrate an existing game engine, Blender or an external generative video model.

Implement as many of the following as necessary to achieve convincing photorealism:

- Physically based rendering and realistic material properties.
- Ray tracing or path tracing where hardware permits.
- Global illumination and realistic indirect lighting.
- Atmospheric Rayleigh and Mie scattering.
- Volumetric clouds and atmospheric haze.
- Accurate contact shadows and ambient occlusion.
- Realistic glass skyscraper reflections and refraction.
- Physically convincing water simulation, including ripples, Fresnel reflections, wakes and wind-driven surface waves.
- Procedural vegetation with realistic tree species, variation and wind animation.
- Detailed architectural facades, balconies, windows and rooftop infrastructure.
- Moving vehicles, ferries and boats.
- Temporal anti-aliasing, denoising and cinematic motion blur.
- HDR rendering, physically motivated exposure and filmic colour grading.

Use real-world scale throughout.

**Cinematography**

Emulate footage captured with an ARRI ALEXA 35 and a premium anamorphic cinema lens.

Include subtle and physically plausible:

- Anamorphic lens flares.
- Optical distortion.
- Highlight bloom and halation.
- Natural exposure adaptation.
- Lens-dependent motion blur.
- Atmospheric perspective.
- Aircraft vibration and stabilisation.
- Smooth banking and physically believable camera acceleration.
- Fine cinematic film grain.

Avoid exaggerated lens flares, excessive saturation, artificial depth of field, excessive bloom and unrealistic camera movement.

The visual direction should resemble a premium cinematic tourism campaign for Western Australia, rather than a technology demonstration.

**Audio**

Create a convincing stereo soundscape featuring distant urban ambience, wind and subtle helicopter engine and rotor sounds. Adjust the sound dynamically as the aircraft moves through the environment.

Do not use copyrighted music.

**Interactive reality**

The entire environment must exist as a persistent, deterministic 3D scene.

Separate the camera trajectory from the world simulation so that the footage can be paused at any frame, the camera repositioned and the same moment rendered from an entirely different perspective.

Create a lightweight interactive viewer, preferably browser-based using WebGPU if feasible, that allows me to:

- Play and pause the flight.
- Scrub through the timeline.
- Detach the camera and explore the environment.
- Change the time of day.
- Switch between alternative camera angles.
- Resume the original cinematic flight.

Prioritise the quality of the offline cinematic render over the interactive viewer if there is a technical trade-off.

**Autonomous development and quality evaluation**

Use the maximum available execution budget, targeting approximately six hours if supported, to achieve the highest possible quality.

Begin by inspecting the execution environment, available GPU hardware, dependencies, network access and accessible geospatial assets.

Develop, render, inspect, critique and iteratively improve your work.

Create representative preview frames from multiple points along the flight path before committing to the final render.

Visually evaluate your output against actual aerial photographs of Perth, paying particular attention to:

- Landmark accuracy.
- Architectural realism.
- Water appearance.
- Lighting consistency.
- Material realism.
- Atmospheric depth.
- Temporal consistency.
- Camera movement.
- Whether the result could plausibly be mistaken for real footage.

Identify the weakest visual elements and improve them through successive iterations.

Do not spend the entire execution budget planning or implementing features that do not materially improve the final result. Use adaptive sampling, acceleration structures, instancing, caching and other performance optimisations as necessary.

**Final deliverables**

1. A complete 40-second cinematic video, targeting 3840 × 2160 resolution at 24 FPS, with synchronised stereo audio. Fall back to 1080p if required to complete a high-quality render.
2. All 960 rendered frames.
3. Complete custom rendering engine source code.
4. The reconstructed Perth 3D environment and deterministic simulation.
5. An interactive viewer, if feasible within the available resources.
6. High-resolution cinematic stills.
7. Instructions to reproduce the rendering and launch the viewer.
8. An asset attribution and licensing manifest.
9. A technical report explaining the rendering architecture, algorithms, actual execution time, hardware utilisation, scene complexity and verified limitations.

Verify that every frame exists, the video plays correctly and the deliverables are functional.

Do not merely describe how you would build this. Build it, execute it, render it, evaluate it and deliver the actual result.

The ultimate success criterion is that someone who lives in Perth watches the first 20 seconds and genuinely believes they are looking at real helicopter footage.