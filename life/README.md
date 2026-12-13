# Foliage, traffic, watercraft and sound

## Reproduction

The compiled engine loads the finished files from `data/`. The generation scripts use Python 3.12, NumPy, SciPy, Shapely and Pillow. Install FFmpeg and ffprobe on PATH. From the project root, first follow the geographic preprocessing instructions through creation of `geo/features.pkl`, `geo/river.wkb`, `geo/height.npy` and `geo/fill.pkl`. Then run the following commands in order.

```sh
uv venv --python 3.12 life/.venv
uv pip install --python life/.venv/bin/python numpy==2.5.5 scipy==1.18.1 shapely==2.2.0 pillow==13.0.0
life/.venv/bin/python life/trees.py
life/.venv/bin/python life/gardens.py
life/.venv/bin/python life/streets.py
life/.venv/bin/python life/sound.py
```

The trees pass also produces `data/geo_trees.npy` for the geography pass to bake canopy shadows. Regenerate the ground atlas and the landmark geometry after this step to include their tree dependencies. The gardens pass produces `life/parking.npy` for the streets pass. Each script initializes its own fixed random stream. Run them as separate processes.

## Geometry and animation

The 12 template files named `data/treeN.bin` pair with matching `.inst` buffers. The renderer draws 109,924 instances with 19,660,626 triangles. This includes 103,143 trees in the base placement pass, 479 additional verge trees, and 6,302 sections of hedge and native shrubs. Four high-detail broadleaf meshes use branched limbs, overlapping clusters, irregular foliage sprays, a per-vertex canopy gradient and layered material noise. Separate palm fronds and three lower-detail templates cover additional sites. Density follows mapped tree points, reserve types, roads and exclusion masks. The closest trees receive more geometry based on the minimum distance to the flight. The vegetation templates represent broad growth habits. Tree species, scales and garden layouts are inferred.

The combined `data/life.bin` contains 1,365,364 triangles. It includes 4,812 street vehicles, 79 moving vehicles on the Narrows Bridge, 7,938 parked vehicles, 2,329 lamps and 40 vessels. The vessel set includes two 21.7 × 5.5 m twin-hulled commuter ferries, cabin cruisers and sailing boats. Seventeen routes provide moving stern positions and beam values for the water shader in `data/wakes.txt`. The code checks the route buffers against the river polygon and checks static berths against pier geometry. Timing and vessel placement are staged for the shot.

For ordinary movement, the shader uses elapsed seconds and a velocity stored in each vertex. Streets follow simplified straight sections of the mapped carriageways. The generator shortens journeys over uneven terrain. The bridge has a separate repeating flow, with a shared vehicle centre packed as 1000 plus its initial z coordinate in the auxiliary channel. The shader uses this value to wrap the vehicle within the deck and evaluate the deck height. Individual vehicles may appear at the end of a bridge lane as another leaves. Short road sections can show slow traffic. The simulation omits intersection negotiation, articulated wheels, collision avoidance and wave-induced boat pitch. Approximate road widths, areal parking layouts and terrain interpolation can cause placement errors.

## Sound

The stereo tracks are synthesized from scratch with no music or recorded samples. A variable-speed four-blade rotor model drives harmonic pressure pulses and modulates several bands of turbulent noise. A separate tail and gearbox layer, correlated and decorrelated air turbulence, passing vehicle tones, short cabin reflections and gain envelopes follow the flight. The longer mix reduces rotor sound through the freeze and emphasizes distant urban noise during the orbit. Sound automation follows the edit. Moving the interactive camera does not remix these files.

Both WAVs use 48 kHz stereo, 24-bit PCM. FFmpeg EBU R128 analysis measured the following.

| File | Duration | Integrated loudness | True peak |
| --- | ---: | ---: | ---: |
| `data/audio40.wav` | 40 s | −17.2 LUFS | −3.8 dBTP |
| `data/audio.wav` | 60 s | −18.0 LUFS | −3.8 dBTP |

## Verification

Run the checker on the 40-second master, substituting the actual file paths.

```sh
life/.venv/bin/python life/verify.py FRAME_DIRECTORY MOVIE_FILE --json verification.json
```

The checker decodes all 960 JPEGs, enforces contiguous numbering from 0000 through 0959, checks dimensions, and measures mean brightness and contrast. Adjacent 160 × 90 luminance thumbnails screen for duplicates and unusually abrupt changes relative to local motion. FFprobe reports the stream and container properties. FFmpeg fully decodes both streams and compares each video thumbnail with its corresponding JPEG. The check exits nonzero for structural failures or flagged frames requiring review. Visual inspection remains necessary for subtle texture flicker, geometry and lighting defects.

## Attribution and usage

- Road, park, tree, pier, river and building inputs derive from © OpenStreetMap contributors under the Open Database License 1.0. Retain attribution with published media. The geographic preparation notes describe the dataset and subsequent transformations. [OpenStreetMap copyright](https://www.openstreetmap.org/copyright) · [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/)
- Additional building exclusions use Microsoft Global ML Building Footprints, CDLA Permissive 2.0. [Dataset and terms](https://github.com/microsoft/GlobalMLBuildingFootprints) · [Licence](https://cdla.dev/permissive-2-0/)
- Elevation comes from the common terrain sampler. See the geographic attribution notes for the Copernicus DEM source and notices.
- The WA Government's published ferry dimensions and Transperth service information informed the procedural models and routes. [Vessel dimensions](https://www.wa.gov.au/government/media-statements/Barnett-Liberal-National-Government/New-ferry-named-after-popular-former-South-Perth-MP-20090503) · [Ferry service](https://www.transperth.wa.gov.au/using-transperth/visiting-perth)
- The vehicle, ship, foliage and lamp geometry and sound synthesis are original to this project. All reference photography, diagrams and vessel branding are excluded from these assets.
