# Perth geographic reconstruction

The release inputs cover central Perth and adjacent suburbs. All coordinates use metres with +X east, +Y up above the water reference, and +Z south. Longitude and latitude use a local linear approximation centred on 115.855° E, 31.960° S. The conversion is `x = (longitude - 115.855) * 94500`, `z = (-31.96 - latitude) * 110890`. See also [the engine mesh layout](../FORMAT.md).

## Geographic data and rights

- © OpenStreetMap contributors. The Perth extract is distributed under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). [Attribution and contributor information](https://www.openstreetmap.org/copyright). The input is the 5 December 2026 snapshot from [BBBike Perth](https://download.bbbike.org/osm/bbbike/Perth/Perth.osm.pbf). The moving URL may now serve a different revision. The original SHA-256 was `c8b38b5d53b8bf413d7e6e9da3146914f1b1db6b0e54dbd03562a27996487e75`. The release PBF omits edit history, contributor metadata and unused tags. Run `geo/.venv/bin/python geo/prepare_osm.py ORIGINAL.osm.pbf NEW.osm.pbf` to repeat the filtering. The packaged extract, local OSM feature collection, shoreline and adapted geographic database are offered under ODbL 1.0. Include the OpenStreetMap credit and link when publishing the film. Make the derivative database available with public releases as required by ODbL.
- Microsoft [Global ML Building Footprints](https://github.com/microsoft/GlobalMLBuildingFootprints) supplied extra outlines and height predictions. The project includes a [copy of CDLA-Permissive 2.0](CDLA-Permissive-2.0.txt) for reuse with these data. [Australia quadkey 310320100, February 2026](https://minedbuildings.z5.web.core.windows.net/global-buildings/2026-02-03/global-buildings.geojsonl/RegionName=Australia/quadkey=310320100/part-00041-4feead82-d499-422b-94cb-c036c212127a.c000.csv.gz).
- Surface data from the [Copernicus GLO-30 open collection](https://registry.opendata.aws/copernicus-dem/) supplied [S32 E115](https://copernicus-dem-30m.s3.amazonaws.com/Copernicus_DSM_COG_10_S32_00_E115_00_DEM/Copernicus_DSM_COG_10_S32_00_E115_00_DEM.tif) and [S33 E115](https://copernicus-dem-30m.s3.amazonaws.com/Copernicus_DSM_COG_10_S33_00_E115_00_DEM/Copernicus_DSM_COG_10_S33_00_E115_00_DEM.tif). The terrain is a modified surface model. [Attribution and licence](https://dataspace.copernicus.eu/explore-data/data-collections/copernicus-contributing-missions/collections-description/COP-DEM). The licensor, other entities involved in Copernicus and the providers of Copernicus information assume no liability for use of the model.

> produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved.

The filtered release retains the geometry and classification tags. [palms.json](palms.json) preserves 126 OSM node IDs with palm or Phoenix species clues from the original snapshot so the planted scene can be regenerated. The ODbL attribution above covers this list. The source checksums, including the HDR light source, are in [SHA256SUMS](SHA256SUMS). The terrain and street texture were generated locally. Landgate imagery and the [restricted Perth Metro LiDAR data](https://catalogue.data.wa.gov.au/dataset/perth-metro-lidar-data) were excluded.

## Rebuild

Run from the project root. The application can use the baked geometry and atlas directly. Rebuilding the geographical data requires Python 3.12 and the pinned dependencies. Run `./scripts/assets.sh inputs` from the repository root to populate `geo/raw` and `build/sunset.hdr` from the versioned release. The Python cache files are intermediate products derived by the commands below.

```sh
shasum -a 256 -c geo/SHA256SUMS
uv venv --python 3.12 geo/.venv
uv pip install --python geo/.venv/bin/python -r geo/requirements.txt
geo/.venv/bin/python geo/extract.py geo/raw/Perth.osm.pbf
geo/.venv/bin/python geo/elevation.py
geo/.venv/bin/python geo/supplement.py
geo/.venv/bin/python geo/lots.py
geo/.venv/bin/python geo/city.py
geo/.venv/bin/python geo/atlas.py 16384
```

The atlas uses `data/geo_trees.npy` for canopy contact shadows. Preserve the supplied file, or regenerate tree placement before running the last command. The geometry builder reads `landmarks/exclude.json` to reserve high-detail structures for their individual models. Preserve that file when rebuilding. The material map occupies 16,384 × 16,384 texels and needs a few GB of working memory. `data/geo.bin` and `data/ground.jpg` are published by atomic replacement once their respective writes finish.

## Coverage and modelling assumptions

The OSM extract contains 90,313 building outlines, 272 parts, 55,253 highway features including footpaths, 11,891 mapped trees, 4,126 vegetated polygons, and 321 water polygons in the working extent. A filtered union of large water bodies and named quays clips the terrain around the river. Shoreline vertices are resampled at up to 5 m intervals. A Delaunay mesh covers the inner ±7.8 km and follows a filtered elevation field. The outer terrain uses coarser DEM sampling and a repeated suburban texture to the horizon. Remote shorelines and distant neighbourhoods are approximate.

The final general-purpose mesh includes 110,173 buildings and parts after size, location, overlap and landmark exclusions. 22,452 are Microsoft infill features. Among OSM features, 4,611 carry height or storey tags and 29,291 receive Microsoft estimates. Remaining heights use type, area, district and seeded variation. Microsoft matches require intersecting polygons and a minimum intersection-over-union score of 0.38. Predictions in the central landmark cluster are suppressed for infill. Building parts, canopies and podiums can overlap. Heights are best estimates and some levels have been reconstructed artistically.

The terrain sampler smooths the 30 m surface model, uses low elevation quantiles to attenuate roof and canopy returns, and blends to designed grades in downtown streets and near the water. Its 4 m sampling interval describes interpolation resolution. The bridge decks follow mapped roads with reconstructed elevation profiles. The Narrows has separate freeway and rail decks, parapets, supports and lane markings. Residential lots, street finishes, 3,688 pitched roofs, 564 detailed service roofs, 3,581 garden layouts, awnings, fences, solar arrays, vents and pools are procedural visual details. The city includes 2,352,918 triangles in the geographical mesh alone. [Bake statistics](stats.json).
