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

## Instances and lighting

Each `treeN.bin` template has an origin at the trunk base and a matching `treeN.inst` buffer. A 32-byte record holds eight float32 values in the order X, Y, Z, scale, heading in radians, and three tint multipliers. Twelve template pairs represent trees, palms, hedges and shrubs.

The text file `wakes.txt` holds one row per wake with space-separated stern X and Z at time zero, horizontal VX and VZ, and vessel beam. The GPU reads up to 32 rows.

The `sky.rgba16` texture is 8192 × 2051 pixels of little-endian RGBA half floats in linear light. The upper hemisphere includes three extra rows for the horizon. The 16,384 × 16,384 JPEG ground texture uses sRGB sampling. Both textures have GPU-generated mip chains.
