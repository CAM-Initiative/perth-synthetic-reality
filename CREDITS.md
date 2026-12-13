# Asset attribution and licensing manifest

## What the MIT licence covers

The original source code, shaders, build scripts, prompt and project documentation are available under [MIT](LICENSE). Keep the copyright and permission notice in copies or substantial portions of the software. Third-party data, their geographic derivatives, reference material, names and marks retain the terms below. The MIT grant does not relicense these inputs or the rendered films. Host libraries, system fonts and neural voice weights are external dependencies.

## Film and still credits

Map data © OpenStreetMap contributors, distributed under the Open Database License 1.0. [openstreetmap.org/copyright](https://www.openstreetmap.org/copyright)

Additional building geometry and estimates from Microsoft Global ML Building Footprints under CDLA-Permissive 2.0. [Microsoft source](https://github.com/microsoft/GlobalMLBuildingFootprints) · [Licence copy](geo/CDLA-Permissive-2.0.txt)

Terrain produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved. The original surface model was filtered, resampled and locally graded. [Copernicus data terms](https://dataspace.copernicus.eu/explore-data/data-collections/copernicus-contributing-missions/collections-description/COP-DEM)

Lighting from *Industrial Sunset (Pure Sky)* by Sergej Majboroda and Jarod Guest, Poly Haven, CC0. [Asset page](https://polyhaven.com/a/industrial_sunset_puresky) · [CC0 terms](https://polyhaven.com/license)

The video files contain these credits in their metadata. Use the credits above in the description or alongside any shared film or still, since platforms can strip metadata. Supply the corresponding adapted geographic data under ODbL for public distribution. The packaged source and data provide the inputs and procedures for rebuilding them.

## Geographic database and reconstruction inputs

The adapted OpenStreetMap database, including building geometry, simplified map animation, road placement and the browser geometry derived from it, is available under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). The [release](https://github.com/elcronos/perth-synthetic-reality/releases/tag/v1.0.0) offers the machine-readable scene, filtered map and supplementary inputs, together with this repository's rebuild instructions. Microsoft and Copernicus contributions retain their respective credits and terms. Attribute the database if you publish a downstream work. Keep the CDLA agreement with any redistribution of Microsoft's data.

Unmodified Copernicus GLO-30 tile notice

> © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved.

The modified terrain notice is in the film credits above. See [Copernicus DEM terms and credits](https://dataspace.copernicus.eu/explore-data/data-collections/copernicus-contributing-missions/collections-description/COP-DEM).

## Inventory

| Files or element | Origin and treatment |
| --- | --- |
| `geo/raw/Perth.osm.pbf`, `geo/palms.json`, `landmarks/footprints.json`, `landmarks/exclude.json` | Filtered BBBike Perth extract and selected OpenStreetMap API features. © OpenStreetMap contributors, ODbL 1.0. The derived geographic database, including transformed outlines, is offered under the same licence. [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/) |
| `geo/raw/ms.geojsonl.gz` | Microsoft Australia tile 310320100. CDLA-Permissive-2.0. The agreement accompanies the data. |
| `geo/raw/dem.tif`, `geo/raw/dem2.tif` | Copernicus DEM GLO-30 tiles S32 E115 and S33 E115. See above and the [source links, notices and transformations](geo/README.md). |
| `data/geo.bin`, `data/ground.jpg` | Derived terrain, buildings, streets, transport infrastructure and land cover from the geographic inputs. The ground atlas is procedurally painted from map features. |
| `data/landmarks.bin` | Bespoke meshes using map outlines, published dimensions and architectural references documented in [landmark notes](landmarks/README.md). Tenant names and marks belong to their respective owners. |
| `data/life.bin`, `data/wakes.txt`, `data/tree*`, `data/geo_trees.npy` | Original procedural models and animations placed using mapped routes, reserves and terrain. See [placement and design sources](life/README.md). |
| `build/sunset.hdr`, `data/sky.rgba16` | Poly Haven 8K HDR panorama, rotated, remapped in elevation and normalized. [Original download](https://dl.polyhaven.org/file/ph-assets/HDRIs/hdr/8k/industrial_sunset_puresky_8k.hdr). SHA-256 of the source file is `bbc9ac6d2bc103ad7f4b3db6e7736717e0f9c6dc9af3300c2e4fdda9b7a247e8`. |
| `data/audio40.wav`, `data/audio.wav` | Original deterministic stereo synthesis of rotor, transmission, airflow, cabin and urban layers. No music or third-party audio samples. |
| `src/quay-map.json` and `portable/` scene assets | Derived map and geometry © OpenStreetMap contributors, ODbL 1.0. Microsoft building data, Copernicus elevation and Poly Haven sky retain the terms above. |
| Narrated portrait edition | Synthetic `am_puck` voice from [Kokoro-82M](https://huggingface.co/hexgrad/Kokoro-82M) via [kokoro-onnx](https://github.com/thewh1teagle/kokoro-onnx). Weights downloaded separately. The Claude comparison is the creator’s experience. |
| GitHub invitation | An original end card with a QR code generated locally. The typography uses macOS system fonts. No fonts are distributed. |

The supplied reference photograph and the architectural photographs informed the visual comparison only. Government 3D meshes, Landgate aerial tiles and restricted LiDAR are absent from the scene. The raw geographic and baked asset digests are in [geo/SHA256SUMS](geo/SHA256SUMS) and [data/SHA256SUMS](data/SHA256SUMS).

The project compiles against Apple frameworks, SDL2 and libjpeg-turbo. Python dependencies and FFmpeg run externally. Their packages and source licences are maintained by their respective projects. The source package includes project-specific code and data, with installed dependencies supplied by the host.
