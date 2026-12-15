"""Derive the close driving layer from the release OSM extract and Perth tree survey."""

import argparse
import gzip
import itertools
import json
import math
import pickle
import struct
from pathlib import Path

import numpy as np
import osmium
import requests
import shapely as sh
from rasterio.features import rasterize
from rasterio.transform import from_bounds

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
SERVICE = (
    "https://services7.arcgis.com/v8XBa2naYNQGOjlG/arcgis/rest/services/"
    "PKS_AST_TREESMASTER_PV/FeatureServer/0/query"
)
AREA = sh.Point(0, -200).buffer(2400, quad_segs=128)
LIMITS = (-2400, -2600, 2400, 2200)
N = 8192


def save(path, data):
    if not isinstance(data, bytes):
        data = json.dumps(data, separators=(",", ":"), ensure_ascii=False).encode()
    path.write_bytes(gzip.compress(data, compresslevel=7, mtime=0))


def local(lon, lat):
    return round((lon - 115.855) * 94500, 2), round((-31.96 - lat) * 110890, 2)


def city_trees(cache):
    # City of Perth, Trees in the City. CC BY 4.0. Keep the subset and the
    # source IDs in the repository so normal builds never query a live service.
    rows = []
    cache.mkdir(exist_ok=True, parents=True)
    for i in range(0, 100000, 2000):
        path = cache / f"city{i}.json"
        if not path.exists():
            r = requests.get(
                SERVICE,
                params={
                    "where": "1=1",
                    "outFields": "TREE_ID,BOTANICAL_NAME,COMMON_NAME,TREE_HEIGHT,RETIRED",
                    "outSR": 4326,
                    "returnGeometry": "true",
                    "orderByFields": "OBJECTID",
                    "resultOffset": i,
                    "resultRecordCount": 2000,
                    "f": "json",
                },
                timeout=45,
            )
            r.raise_for_status()
            path.write_bytes(r.content)
        page = json.loads(path.read_bytes())
        for feature in page["features"]:
            a, pt = feature["attributes"], feature.get("geometry")
            if a.get("RETIRED") or not pt:
                continue
            x, z = local(pt["x"], pt["y"])
            if x * x + (z + 200) ** 2 < 2400**2:
                rows.append(
                    [
                        x,
                        z,
                        a["TREE_HEIGHT"] or 0,
                        a["TREE_ID"],
                        a["BOTANICAL_NAME"] or "",
                    ]
                )
        if not page.get("exceededTransferLimit"):
            break
    save(HERE / "perth-trees.json.gz", rows)
    print("City of Perth inventory", len(rows))


def cover(features):
    # Categorical material mask. No aerial image or baked sun/shadow in the layer.
    shapes = []
    for g, t in sorted(
        features["other"] + features["green"], key=lambda row: -row[0].area
    ):
        lu = t.get("landuse")
        if (
            t.get("leisure")
            in ("park", "garden", "pitch", "nature_reserve", "golf_course", "common")
            or lu in ("grass", "meadow", "recreation_ground", "village_green")
            or t.get("natural") == "grassland"
        ):
            kind = 2
        elif lu == "forest" or t.get("natural") in (
            "wood",
            "heath",
            "shrubbery",
            "scrub",
        ):
            kind = 3
        elif lu == "construction":
            kind = 7
        elif lu == "residential":
            kind = 9
        elif t.get("amenity") == "parking" and t.get("parking") not in (
            "underground",
            "multi-storey",
        ):
            kind = 4
        elif t.get("area:highway") or t.get("highway") in ("footway", "pedestrian"):
            kind = 5
        else:
            continue
        shapes.append((g, kind))
    paths = {
        "footway": (1.75, 5),
        "cycleway": (2.75, 6),
        "pedestrian": (4.0, 5),
        "path": (2.0, 5),
        "service": (4.0, 8),
        "living_street": (4.5, 8),
    }
    for g, t in features["road"]:
        what = paths.get(t.get("highway"))
        if (
            not what
            or t.get("indoor") == "yes"
            or "bridge" in t
            or "tunnel" in t
            or t.get("level", "0") != "0"
        ):
            continue
        try:
            width = float(t["width"])
        except (KeyError, ValueError):
            width = what[0]
        shapes.append((g.buffer(max(0.35, min(5, width / 2)), quad_segs=2), what[1]))
    for g, t in features["building"]:
        if t.get("building") not in ("roof", "canopy", "construction"):
            shapes.append((g.buffer(0.18, quad_segs=1), 10))
    pixels = rasterize(
        shapes,
        out_shape=(N, N),
        fill=1,
        transform=from_bounds(*LIMITS, N, N),
        dtype="uint8",
    )
    save(HERE / "street-cover.gz", pixels[::-1].tobytes())
    print("Cover", np.unique(pixels, return_counts=True))


def build():
    features = pickle.loads((HERE / "features.pkl").read_bytes())
    for k in features:
        shapes = np.asarray([r[0] for r in features[k]], dtype=object)
        features[k] = [
            features[k][i] for i in np.flatnonzero(sh.intersects(shapes, AREA))
        ]
    cover(features)
    with gzip.open(ROOT / "portable/drive.gz", "rb") as fp:
        roads = json.loads(fp.read(struct.unpack("<I", fp.read(4))[0]))["roads"]
    lines = [sh.LineString([(x, z) for x, z, _ in road["p"]]) for road in roads]
    index = sh.STRtree(lines)

    def closest(x, z):
        point = sh.Point(x, z)
        i = index.nearest(point)
        line = lines[i]
        t = line.project(point)
        a, b = line.interpolate(max(0, t - 1)), line.interpolate(t + 1)
        q = line.interpolate(t)
        d = point.distance(q)
        if d > 0.1:
            u, v = (q.x - x) / d, (q.y - z) / d
        else:
            length = math.hypot(a.x - b.x, a.y - b.y)
            u, v = (a.y - b.y) / length, (b.x - a.x) / length
        return q.x, q.y, d, round(u, 4), round(v, 4), roads[i]["w"] / 2

    objects = []
    keys = {
        "traffic_signals": 1,
        "bus_stop": 2,
        "street_lamp": 3,
        "give_way": 4,
        "stop": 5,
        "bench": 6,
        "waste_basket": 7,
        "post_box": 8,
        "bicycle_parking": 9,
        "fire_hydrant": 10,
    }
    shops = []
    for obj in osmium.FileProcessor(str(HERE / "raw/Perth.osm.pbf")).with_filter(
        osmium.filter.EntityFilter(osmium.osm.NODE)
    ):
        if not len(obj.tags):
            continue
        x, z = local(obj.lon, obj.lat)
        if (
            x * x + (z + 200) ** 2 > 2400**2
            or obj.tags.get("indoor") == "yes"
            or obj.tags.get("level", "0") != "0"
        ):
            continue
        what = obj.tags.get("highway", obj.tags.get("amenity"))
        if what in (
            "cafe",
            "restaurant",
            "bar",
            "pub",
            "fast_food",
            "bank",
            "pharmacy",
        ) and obj.tags.get("name"):
            shops.append((sh.Point(x, z), obj.tags.get("name"), obj.id))
        if what not in keys:
            continue
        kind = keys[what]
        a, b, d, u, v, r = closest(x, z)
        if d > (18 if kind < 6 else 36):
            continue
        # The signal node is usually in the travelled lane. Set its pole
        # back from the same carriageway, retaining the original node ID.
        if kind in (1, 4, 5):
            along = (v, -u)
            opt = min(
                ((x + along[0] * k, z + along[1] * k) for k in (-4, 4, 0)),
                key=lambda pos: abs(closest(*pos)[2] - r),
            )
            a, b, d, u, v, r = closest(*opt)
            x, z = a - u * (r + 0.95), b - v * (r + 0.95)
        objects.append([round(x, 2), round(z, 2), kind, u, v, obj.id])
    storefronts = []
    skip = set(json.loads((ROOT / "landmarks/exclude.json").read_text()))
    storeindex = sh.STRtree([q[0] for q in shops])
    styles = {8026162: 2, 1994658: 3, 18990831: 4, 147958698: 5}
    for poly, t in features["building"]:
        kind = t.get("building")
        if (
            kind
            in (
                "roof",
                "shed",
                "garage",
                "house",
                "detached",
                "residential",
                "apartments",
                "carport",
                "construction",
                "service",
                "hut",
                "toilets",
            )
            or "min_height" in t
            or t["id"] in skip
            or poly.area < 45
        ):
            continue
        style = styles.get(t["id"], 0)
        close = storeindex.query(poly, predicate="dwithin", distance=2.0)
        if (
            not style
            and not len(close)
            and kind
            not in (
                "commercial",
                "retail",
                "office",
                "hotel",
                "train_station",
                "supermarket",
            )
            and not (
                kind == "yes"
                and -1220 < poly.centroid.x < 1600
                and -1690 < poly.centroid.y < -164
                and poly.area > 150
            )
        ):
            continue
        edges = []
        ring = list(poly.exterior.coords)
        for (x, z), (X, Z) in itertools.pairwise(ring):
            length = math.hypot(X - x, Z - z)
            if length < (2.3 if style else 4.2):
                continue
            mx, mz = 0.5 * (x + X), 0.5 * (z + Z)
            a, b, d, u, v, r = closest(mx, mz)
            nx, nz = (Z - z) / length, (x - X) / length
            if poly.contains(sh.Point(mx + nx * 0.08, mz + nz * 0.08)):
                nx, nz = -nx, -nz
            if not style and (
                d > r + 13
                or nx * u + nz * v < 0.72
                or min(d - r, poly.distance(sh.Point(a, b)) - r) < 0.36
            ):
                continue
            if style and (d > r + 38 or nx * u + nz * v < 0.10):
                continue
            edges.append((x, z, X, Z, nx, nz, length))
        assigned = {}
        for k in close:
            if edges:
                point, name, identifier = shops[k]
                which = min(
                    range(len(edges)),
                    key=lambda i: point.distance(
                        sh.LineString([edges[i][:2], edges[i][2:4]])
                    ),
                )
                assigned.setdefault(which, (name, identifier))
        for i, edge in enumerate(edges):
            title, num = assigned.get(i, ("", 0))
            storefronts.append(
                [
                    *(round(v, 4) for v in edge[:6]),
                    style or int(len(close) > 0 or kind == "retail"),
                    t["id"],
                    title,
                    num,
                ]
            )
    trees = [[round(g.x, 2), round(g.y, 2), 0, t["id"]] for g, t in features["tree"]]
    data = {"objects": objects, "fronts": storefronts, "trees": trees}
    save(HERE / "street.json.gz", data)
    print(
        "OpenStreetMap",
        [(k, len(v)) for k, v in data.items()],
        sum(bool(v[8]) for v in storefronts),
        "signed fronts",
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--refresh-trees", type=Path, help="Cache directory for City of Perth pages"
    )
    args = parser.parse_args()
    if args.refresh_trees:
        city_trees(args.refresh_trees)
    build()
