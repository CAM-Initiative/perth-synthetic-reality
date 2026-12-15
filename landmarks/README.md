# Perth landmark geometry

The Python generator constructs static triangle geometry for the waterfront and the towers that dominate the flight. All dimensions follow the local metre grid in [the mesh specification](../FORMAT.md). The renderer calculates sky, light, glass reflections and surface detail at render time. All baked positions are independent of camera and time.

## Rebuild

Run from the project root after the terrain and foliage builds. The generator reads `geo/height.npy`, `geo/river.wkb`, `geo/terrain.py`, the five near-field tree meshes in `data/tree0.bin` through `data/tree4.bin`, and the bundled landmark outlines. The geographic city generator uses `landmarks/exclude.json` to omit these shapes from the generic buildings and piers.

```sh
geo/.venv/bin/python landmarks/build.py
```

Use the [geography environment](../geo/README.md#rebuild) with Python 3.12, NumPy 2.5.5 and Shapely 2.2.0. The program writes a temporary file and atomically replaces `data/landmarks.bin`. Run it in a separate checkout to preserve an existing release file. It uses seed 417062 and preserves the original random sequence for the gardens, furniture and roof details.

| Version | Triangles | Bytes | SHA-256 |
| --- | ---: | ---: | --- |
| v1.0.0 release | 965,979 | 185,467,968 | `5e34b6cb949b00a07cc9b0ca63cd17afbfd542a433ebbfc477c2de7210a12bff` |
| Current build without visitors | 947,235 | 181,869,120 | `faa747a4cee4869a60fb86f0ecbe6df9aabc94ac78da25dd29bfb797a929f167` |

Run `./scripts/assets.sh scene --verify` to check the local scene offline. Both landmark hashes are recognised. The [release manifest](../data/SHA256SUMS) and archive checksums remain pinned to the original download.

The native loader recognises the v1 file by size and SHA-256. It removes 18,744 visitor triangles in memory and verifies the resulting digest. The [range list](v1-visitors.txt) gives zero-based start and exclusive end triangle indices. The portable exporter and app packager use [upgrade.py](upgrade.py) to make a separate copy with the same change. Custom meshes bypass this conversion. If you need a standalone copy, run the following from the repository root with the original release installed.

```sh
mkdir -p build
python3 landmarks/upgrade.py data/landmarks.bin build/landmarks-clean.bin
shasum -a 256 build/landmarks-clean.bin
```

## Data and credits

**© OpenStreetMap contributors**. The coordinate database in `footprints.json`, the related identifier list, and the derived geographic data are available under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). See [OpenStreetMap copyright and attribution](https://www.openstreetmap.org/copyright). Keep this attribution and make the corresponding adapted geographic database available with public releases.

The 95 keyed map features include compound sites, their individual parts and ancillary roof structures. The data was extracted on 13 December 2026 from the [CBD](https://api.openstreetmap.org/api/0.6/map?bbox=115.851,-31.96,115.86,-31.952) and [Mends Street](https://api.openstreetmap.org/api/0.6/map?bbox=115.852,-31.973,115.855,-31.968) OpenStreetMap API bounds, supplemented with features from the project's [regional geographic extract](../geo/). OSM way IDs are retained as keys. Each value is an ordered list of local east and south coordinate pairs rounded to the nearest millimetre in the project's approximate projection. That rounding describes storage precision. The footprints themselves vary in positional accuracy.

The project supplies the procedural tree models and terrain samples used in this mesh. Ground heights follow the regional model. The building, furnishing and architectural detail geometry was written for this project. External photographs were used for visual reference only. The rooftop lettering uses simple original line geometry representing tenant names. Names and marks belong to their respective owners.

## Architectural references and modeling choices

| Site | Geometry in the scene | Sources |
| --- | --- | --- |
| Central Park | Square core rotated to the street frontage, four asymmetrical triangular setbacks at 66, 102, 141 and 177 m, open roof framing, a 226 m mechanical crown and a 252.9 m antenna tip. | [Central Park](https://www.centralparktower.com.au/the-tower/the-transformation/), [tower profile](https://en.wikipedia.org/wiki/Central_Park_(skyscraper)), OSM building parts |
| Brookfield Place | Two open tapered roof portals to 244 m, braced side frames, two halves of the glass river elevation, roof plant and the second tower. | [Council on Vertical Urbanism](https://www.skyscrapercenter.com/perth/brookfield-place/686/), [building profile](https://en.wikipedia.org/wiki/Brookfield_Place_(Perth)) |
| 108 St Georges Terrace | Stepped triangular OSM outline, glazed terraces, pale concrete shear walls, a 214 m main roof and a 247 m antenna tip. | [Palace Tower history and construction](https://en.wikipedia.org/wiki/108_St_Georges_Terrace) |
| Elizabeth Quay | The Ritz-Carlton and The Towers use separate OSM podium and curved tower outlines. Other modeled sites include One The Esplanade, Nine The Esplanade, EQ West, DoubleTree and the waterfront piers. | [Ritz-Carlton engineer](https://hera.net.au/projects/elizabeth-quay-perth-ritz-carlton-hotel/), [complex heights](https://www.skyscrapercenter.com/complex/2185), [Nine The Esplanade](https://cbusproperty.com.au/perths-premium-waterfront-address-at-nine-the-esplanade-attracts-new-tenant/), [aerial reference](https://www.comohotels.com/stories/como-the-treasury-three-day-itinerary) |
| Swan Bells and quay bridge | Two copper sails, ringed glass spire to 82.5 m, curved deck following the mapped bridge path and two leaning arches rising to 22 m with steel stays. | [Hames Sharley](https://www.hamessharley.com.au/project/swan-bells-tower), [Arup](https://www.arup.com/en-us/projects/elizabeth-quay-pedestrian-bridge/), [Decmil](https://decmil.com/project/elizabeth-quay-pedestrian-bridge/) |
| The Landing and island | A simplified silhouette of Christian de Vietri's 29 m public artwork Spanda, the red-roofed Florence Hummerston kiosk, smaller planted beds and cafe terraces. | [DevelopmentWA public art walk](https://developmentwa.com.au/projects/redevelopment/elizabeth-quay/public-art-walk) |
| South Perth | Mends Street Jetty and its roofed restaurant, Civic Heart's 37- and 20-level towers with balcony railings and roof screens, and Aurelia's residential slab. | [Finbar completion announcement and photograph](https://www.finbar.com.au/post/civic-heart-reaches-completion-perth-s-tallest-residential-building), [Civic Heart height](https://en.wikipedia.org/wiki/Civic_Heart), [Aurelia reference](https://www.propertyguru.com.sg/property-management-news/2015/3/86359/prime-perth-project-gets-sg-sales-launch) |

Other individually processed footprints include QV1, Allendale Square, 140 and 240 St Georges Terrace, Exchange Tower, St Martins Tower, David Malcolm Justice Centre, Bankwest Place, Mia Yellagonga and Perth Convention and Exhibition Centre. The exhibition roof is a curved approximation over its measured plan.

## The Civic Heart study

The high tower uses outline 1178701732. The shorter neighbour uses 1178701731. The generator rotates into each tower’s own grid before creating the curtain wall, shared podium, walkway and planted pool deck. A semicircular glazed nose, vertical service screens, illuminated horizontal bands and thin fins above a sloping crown distinguish Mill Point. The lower Mends tower has a recessed top storey and wraparound balcony edges.

Four separate reference angles informed these proportions. The photographs are excluded from distribution. Glass curvature, fin spacing, rooftop details, lighting and site furniture are visual estimates. Select **5** in the native app or **Civic Heart** in the portable viewer. The [four camera studies](../README.md#a-closer-look-at-civic-heart) use the same geometry.

## Scope and verification

The reconstruction combines documented overall dimensions with estimated floor heights, facade rhythms, glazing, component proportions, colors, crowns, mechanical equipment, terraces and rooftop amenities. It represents a composite development state. For example, the mesh shows the full proposed EQ West envelope despite a [construction programme extending into 2027](https://www.systra.com/en/projects/elizabeth-quay-west-australia/). The office and apartment blocks have exterior shells. Site furniture and planted gardens are deterministic approximations. The projected edges of different source polygons can meet imperfectly, and close inspection reveals repeated plant, window and balcony details.

QA included isolated views of the rooflines, bridge, Bell Tower and ferry district, then native Metal previews through the South Perth approach, river crossing and tower flyby. Checks on the final binary found finite numeric values throughout, no zero-area faces, maximum unit-normal error under 0.000001, and elevations from −0.5 to 268.05 m above the river. A final close approach render verified the Aurelia fins after the podium and tower outlines were separated.

A separate in-memory rebuild matched the v1.0.0 SHA-256 digest. Removing the recorded triangle ranges from that release reproduced the current digest. A C++ clearance check evaluated the native flight and reveal functions at 480 Hz. For each camera position it queried the closest point on the triangle surfaces, using a bounding-volume hierarchy to skip distant geometry. The shortest sampled flight distance was 50.36 m at 27.2125 seconds, near the tip of the 108 St Georges Terrace antenna. The shortest reveal distance to the landmark mesh was 183.23 m. These are virtual clearances to this scene's geometry.
