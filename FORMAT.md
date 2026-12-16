# Scene buffers

The local grid uses metres, with east along X, elevation along Y and south along Z. Set X to `(longitude - 115.855) * 94500` and Z to `(-31.96 - latitude) * 110890`. The surface of the Swan River is at Y = 0. The shoreline triangulation leaves open water uncovered. The shader intersects the plane wherever a view ray reaches it before opaque geometry.

## Meshes

Each `data/*.bin` file is an unindexed triangle list. Three consecutive 64-byte vertices define a triangle. Each vertex consists of four groups of four little-endian 32-bit floating-point values. Meshes are double-sided and use unit outward normals.

| Byte offset | Four values | Interpretation |
| --- | --- | --- |
| 0 | x, y, z, material | World or template position and integer-valued material ID |
| 16 | nx, ny, nz, param | Normal and material-specific parameter |
| 32 | u, v, vx, vz | Local surface coordinates and horizontal velocity in metres per second |
| 48 | r, g, b, aux | sRGB albedo from 0 to 1 and a material or motion parameter |

Facade UVs use metres along the wall and upward from its base. The terrain atlas uses normalized UVs starting at the northwest corner. Ordinary moving objects use the auxiliary value as vertical velocity. Bridge vehicles store 1000 plus the starting centre Z, allowing the whole car to wrap and follow the deck arch. The shared simulation evaluates motion relative to the start of the shot.

| ID | Surface | Parameter and auxiliary values |
| --- | --- | --- |
| 0 | Matte solid | Unused |
| 1, 2 | Office glazing, residential windows | Floor height and bay width |
| 3 | Continuous reflective glass | Unused |
| 4 | Flat roof | Unused |
| 5 | Land-cover atlas | Multiplied by vertex colour |
| 6 | Foliage | Wind weighting, with values above 1.2 for porous sprays |
| 7, 14 | Night light, permanent light | Emissive multiplier |
| 8, 12 | Asphalt, paint | Unused |
| 9, 13 | Bright metal, vehicle paint | Auxiliary motion value for moving objects |
| 10, 11 | Roof tile, grass | Unused |

### Native driving additions

The street mesh, vehicle templates and dashboard are generated at runtime. They share the vertex format above.

| ID | Surface | Coordinates and parameters |
| --- | --- | --- |
| 15 | Riverside Drive asphalt and markings | Lateral and longitudinal distances in metres |
| 16, 17, 23 | Kerb, city asphalt, paving | On mapped roads U is signed distance left of the centre line, V is distance along the road, `param` is half the carriageway width and the magnitude of `aux` is the estimated lane width, all in metres. A negative sign indicates an odd number of lanes for tyre track placement |
| 18, 19, 21 | Cabin trim, polished accents, steering wheel leather | Local cabin coordinates |
| 20 | Instruments | Emissive multiplier |
| 22 | Rear-view texture | Mirror UV |
| 24, 25 | Shop glazing, masonry | Horizontal and vertical distances in metres on the facade |

A cockpit vertex with `vx = -50` uses `vz` to select a fixed part, wheel, speedometer or tachometer. Wheel vertices on the car body store the hub height and axle Z in UV.

The timed traffic heads use material 42. The sign of the normal’s fourth component selects the approach. The absolute value encodes the lens (green, amber, red) in groups of three for Riverside Drive (1–3), Barrack Street (4–6) and The Esplanade (7–9). A shared four-component uniform supplies the three phases. The fourth channel is unused.

The native fleet uses two float4 values per instance. The first holds X, ground height, Z and a role code (−1 traffic, −1.25 braking traffic, −2 player, −3 parked). The second holds heading, signed odometer in metres, front-wheel angle and road pitch. Angles are radians, clockwise from north for heading.

Both driving modes read [the portable data](portable/README.md#drive-through-the-city). The decompressed `drive.gz` starts with a little-endian uint32 JSON byte count, then JSON metadata and roads, the collision bitset, little-endian uint16 height grid, road triangles and the browser face mask. The road field `w` gives the full paved width in metres. Calibrated runs also carry `travel` (the span occupied by through lanes in metres) and `lanes` (the original count). Both viewers use this distinction to keep parked space separate from traffic. Each road vertex has three float32 coordinates and four RGBA bytes. The native loader converts these to 64-byte vertices, keeping the detailed film geometry on Riverside Drive.

### Street data

[The street generator](geo/streets.py) writes gzip streams. The JSON payloads use UTF-8. All positions below use the XZ grid in metres. The survey circle has a radius of 2,400 m around (0, −200). The renderer supplies elevations from the terrain and road meshes.

`geo/street.json.gz` is an object with three arrays of rows.

| Array | Row | Meaning |
| --- | --- | --- |
| `objects` | `[x,z,kind,u,v,node]` | Placement, type, unit direction towards the road, OpenStreetMap node ID. Traffic poles can be offset from the original node. |
| `fronts` | `[x0,z0,x1,z1,nx,nz,style,building,title,shop]` | Facade endpoints, outward unit normal, style, OSM way or relation ID, business name and OSM business node ID. An unnamed frontage has an empty title and shop ID 0. |
| `trees` | `[x,z,0,node]` | OSM tree position, unknown height and node ID |

Object types are 1 traffic signal, 2 bus stop, 3 street lamp, 4 give way, 5 stop, 6 bench, 7 waste bin, 8 post box and 9 bicycle parking. Type 10 is reserved for fire hydrants and is absent from the supplied snapshot. Facade styles are 0 generic, 1 retail, 2 Perth Station, 3 Parliament House, 4 Perth Mint and 5 Brass Monkey Hotel.

`geo/perth-trees.json.gz` is a separate array of City of Perth rows `[x,z,height,treeID,botanicalName]`. Zero means unknown height. Multiple trees at different positions can share a survey ID.

`geo/street-cover.gz` expands to 8,192 × 8,192 unsigned bytes with no header. Rows run north to south and columns west to east. Use `column = floor((x + 2400) * 8192 / 4800)` and `row = floor((z + 2600) * 8192 / 4800)`. Reject coordinates outside the array. Each byte at `row * 8192 + column` is one category.

| Value | Cover | Value | Cover |
| --- | --- | --- | --- |
| 1 | Default ground | 6 | Cycleway |
| 2 | Open green space | 7 | Construction |
| 3 | Woodland or scrub | 8 | Service road or living street |
| 4 | Surface parking | 9 | Residential land |
| 5 | Pedestrian or paved area | 10 | Building footprint |

The ground shader samples this mask with nearest-neighbour filtering. The parking filter accepts categories 4 and 8. See [regeneration instructions](geo/README.md#native-street-layer) for the source data and build order.

## Instances and lighting

Each `treeN.bin` template has an origin at the trunk base and a matching `treeN.inst` buffer. A 32-byte record holds eight float32 values in the order X, Y, Z, scale, heading in radians, and three tint multipliers. Twelve template pairs represent trees, palms, hedges and shrubs.

The text file `wakes.txt` holds one row per wake with space-separated stern X and Z at time zero, horizontal VX and VZ, and vessel beam. The GPU reads up to 32 rows.

The `sky.rgba16` texture is 8192 × 2051 pixels of little-endian RGBA half floats in linear light. The upper hemisphere includes three extra rows for the horizon. The 16,384 × 16,384 JPEG ground texture uses sRGB sampling. Both textures have GPU-generated mip chains.
