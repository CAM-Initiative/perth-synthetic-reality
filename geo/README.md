# Perth geographic reconstruction

The release inputs cover central Perth and adjacent suburbs. All coordinates use metres with +X east, +Y up above the water reference, and +Z south. Longitude and latitude use a local linear approximation centred on 115.855° E, 31.960° S. The conversion is `x = (longitude - 115.855) * 94500`, `z = (-31.96 - latitude) * 110890`. See also [the engine mesh layout](../FORMAT.md).

## Geographic data and rights

- © OpenStreetMap contributors. The Perth extract is distributed under the [Open Database License 1.0](https://opendatacommons.org/licenses/odbl/1-0/). [Attribution and contributor information](https://www.openstreetmap.org/copyright). The input is the 5 December 2026 snapshot from [BBBike Perth](https://download.bbbike.org/osm/bbbike/Perth/Perth.osm.pbf). The moving URL may now serve a different revision. The original SHA-256 was `c8b38b5d53b8bf413d7e6e9da3146914f1b1db6b0e54dbd03562a27996487e75`. The release PBF omits edit history, contributor metadata and unused tags. Run `geo/.venv/bin/python geo/prepare_osm.py ORIGINAL.osm.pbf NEW.osm.pbf` to repeat the filtering. The packaged extract, local OSM feature collection, shoreline and adapted geographic database are offered under ODbL 1.0. Include the OpenStreetMap credit and link when publishing the film. Make the derivative database available with public releases as required by ODbL.
- Microsoft [Global ML Building Footprints](https://github.com/microsoft/GlobalMLBuildingFootprints) supplied extra outlines and height predictions. The project includes a [copy of CDLA-Permissive 2.0](CDLA-Permissive-2.0.txt) for reuse with these data. [Australia quadkey 310320100, February 2026](https://minedbuildings.z5.web.core.windows.net/global-buildings/2026-02-03/global-buildings.geojsonl/RegionName=Australia/quadkey=310320100/part-00041-4feead82-d499-422b-94cb-c036c212127a.c000.csv.gz).
- City of Perth, [Trees in the City](https://services7.arcgis.com/v8XBa2naYNQGOjlG/arcgis/rest/services/PKS_AST_TREESMASTER_PV/FeatureServer/0), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The driving layer uses a local subset. We excluded retired records, projected locations onto the scene grid and retained the tree ID, botanical name and height where available.
- Surface data from the [Copernicus GLO-30 open collection](https://registry.opendata.aws/copernicus-dem/) supplied [S32 E115](https://copernicus-dem-30m.s3.amazonaws.com/Copernicus_DSM_COG_10_S32_00_E115_00_DEM/Copernicus_DSM_COG_10_S32_00_E115_00_DEM.tif) and [S33 E115](https://copernicus-dem-30m.s3.amazonaws.com/Copernicus_DSM_COG_10_S33_00_E115_00_DEM/Copernicus_DSM_COG_10_S33_00_E115_00_DEM.tif). The terrain is a modified surface model. [Attribution and licence](https://dataspace.copernicus.eu/explore-data/data-collections/copernicus-contributing-missions/collections-description/COP-DEM). The licensor, other entities involved in Copernicus and the providers of Copernicus information assume no liability for use of the model.

> produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved.

The filtered release retains the geometry and classification tags. [palms.json](palms.json) preserves 126 OSM node IDs with palm or Phoenix species clues from the original snapshot so the planted scene can be regenerated. The ODbL attribution above covers this list. The source checksums, including the HDR light source, are in [SHA256SUMS](SHA256SUMS). The terrain and street texture were generated locally. Landgate imagery and the [restricted Perth Metro LiDAR data](https://catalogue.data.wa.gov.au/dataset/perth-metro-lidar-data) were excluded.

## Rebuild

From a fresh checkout with `uv` and FFmpeg on the path, run `./scripts/rebuild.sh` to regenerate the native scene, including the street layer. The script verifies the release inputs, creates a Python 3.12 environment and runs the generators. Use `./scripts/assets.sh scene --verify` to check the files listed in [the scene manifest](../data/SHA256SUMS) offline. It recognises both [landmark versions](../landmarks/README.md#rebuild). Keep the original scene in a separate checkout if you need it for comparison.

For the geography stages alone, run the following from the project root. Only use pickle caches created locally from trusted inputs.

```sh
./scripts/assets.sh inputs
mkdir -p data
uv venv --python 3.12 geo/.venv
uv pip install --python geo/.venv/bin/python -r geo/requirements.txt
geo/.venv/bin/python geo/extract.py geo/raw/Perth.osm.pbf
geo/.venv/bin/python geo/streets.py
geo/.venv/bin/python geo/elevation.py
geo/.venv/bin/python geo/supplement.py
geo/.venv/bin/python geo/lots.py
geo/.venv/bin/python geo/city.py
geo/.venv/bin/python life/trees.py
geo/.venv/bin/python geo/atlas.py 16384
```

The atlas uses `data/geo_trees.npy` for canopy contact shadows. Preserve the supplied file, or regenerate tree placement before running the last command. The geometry builder reads `landmarks/exclude.json` to reserve high-detail structures for their individual models. Preserve that file when rebuilding. The material map occupies 16,384 × 16,384 texels and needs a few GB of working memory. `data/geo.bin` and `data/ground.jpg` are published by atomic replacement once their respective writes finish.

### Native street layer

[streets.py](streets.py) uses the verified `geo/raw/Perth.osm.pbf` and its `geo/features.pkl` cache for surface classes, building edges, named businesses, street furniture and mapped trees. The filtered extract retains the required names, IDs and modelling tags. The generator also reads `landmarks/exclude.json` and the road graph in `portable/drive.gz` from Git. The graph comes from the OpenStreetMap-based mapz Perth scene. It supplies the carriageway widths and centre lines used to face shopfronts towards streets and move traffic poles out of travel lanes.

Running `geo/.venv/bin/python geo/streets.py` after extraction writes [the two street files](../FORMAT.md#street-data) `geo/street.json.gz` and `geo/street-cover.gz`. These files have [separate offline tests](../tests/test_street_data.py) because they postdate the v1 scene manifest. The native rebuild uses the bundled road graph. If you change the road network or collision geometry, follow the [portable rebuild instructions](../portable/README.md#rebuild-the-portable-files) to regenerate `portable/drive.gz` first, then rerun `geo/streets.py`.

The checked-in snapshot contains 1,530 street objects, 1,904 frontage segments including 342 with business names, and 2,864 OpenStreetMap trees. The renderer also reads 12,550 City of Perth records from `geo/perth-trees.json.gz`. It filters duplicates and obstructions during loading, so the source counts exceed the visible counts. Placement, frontage selection and architectural details are estimates.

Ordinary builds reuse the City of Perth snapshot offline. To deliberately replace it with a new survey, run `geo/.venv/bin/python geo/streets.py --refresh-trees build/tree-pages` after extraction. Use a new cache directory for each survey date. The command reuses any existing pages in that directory and also regenerates both street files.

### Road widths and parking

The drive uses [City of Perth Kerb Lines](https://www.arcgis.com/home/item.html?id=a5412ab1df0045df87b748f644831ed2) and [Parking Bays Restrictions](https://www.arcgis.com/home/item.html?id=f0224db0c0784dd88fb5820676eced5f), both © City of Perth under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The bundled lookups work offline. Only a survey refresh contacts the City.

[road_widths.py](road_widths.py) samples across the road at four-metre intervals away from intersections. It uses a median of consistent measurements and checks clearance from other roads and building outlines. Divided streets need an opposing carriageway and room for a median. The generator widens undersized streets where supported and leaves uncertain blocks, freeway decks and the hand-built Riverside film segment alone. The same road graph supplies traffic lanes and centre lines. Kerb positions are symmetric estimates around those centre lines, so changes along a block and asymmetric parking strips are approximate.

There are 3,034 accepted cross-sections on 195 original edges. After clipping, 194 playable runs cover 21.03 km of the 182.3 km map. William Street between Wellington and Murray is 12.6 m across in the model, including 7 m of through lanes. Hay Street between William and King is 8.9 m across.

[parking_bays.py](parking_bays.py) retains general vehicle bays that fit a 4.95 × 1.90 m footprint outside travel lanes, excluding multiple restrictions and overlaps. Of 423 candidates, 148 also fit painted corner and end marks. The native viewer filters obstacles and selects a repeatable subset to occupy. The map represents a simulation of a particular data snapshot.

To refresh both from the repository root after running `geo/extract.py`, use the geo environment. Omit `--refresh` to reuse GeoJSON in `build/measurement/`. Updated online surveys may change the results. Rebuild both lookups after changing the source graph.

```sh
py=geo/.venv/bin/python
"$py" geo/road_widths.py --refresh
"$py" geo/parking_bays.py --refresh
"$py" portable/collision.py
"$py" geo/streets.py
"$py" -m unittest geo.test_road_widths
python3 portable/bundle.py
```

## Coverage and modelling assumptions

The OSM extract contains 90,313 building outlines, 272 parts, 55,253 highway features including footpaths, 11,891 mapped trees, 4,126 vegetated polygons, and 321 water polygons in the working extent. A filtered union of large water bodies and named quays clips the terrain around the river. Shoreline vertices are resampled at up to 5 m intervals. A Delaunay mesh covers the inner ±7.8 km and follows a filtered elevation field. The outer terrain uses coarser DEM sampling and a repeated suburban texture to the horizon. Remote shorelines and distant neighbourhoods are approximate.

The final general-purpose mesh includes 110,173 buildings and parts after size, location, overlap and landmark exclusions. 22,452 are Microsoft infill features. Among OSM features, 4,611 carry height or storey tags and 29,291 receive Microsoft estimates. Remaining heights use type, area, district and seeded variation. Microsoft matches require intersecting polygons and a minimum intersection-over-union score of 0.38. Predictions in the central landmark cluster are suppressed for infill. Building parts, canopies and podiums can overlap. Heights are best estimates and some levels have been reconstructed artistically.

The terrain sampler smooths the 30 m surface model, uses low elevation quantiles to attenuate roof and canopy returns, and blends to designed grades in downtown streets and near the water. Its 4 m sampling interval describes interpolation resolution. The bridge decks follow mapped roads with reconstructed elevation profiles. The Narrows has separate freeway and rail decks, parapets, supports and lane markings. Residential lots, street finishes, 3,688 pitched roofs, 564 detailed service roofs, 3,581 garden layouts, awnings, fences, solar arrays, vents and pools are procedural visual details. The city includes 2,352,918 triangles in the geographical mesh alone. [Bake statistics](stats.json).
