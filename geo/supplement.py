"""Add Microsoft building predictions in OSM coverage gaps and recover estimated roof heights."""

from pathlib import Path
import json, gzip, pickle
import numpy as np
import shapely
from shapely.geometry import Polygon

ROOT = Path(__file__).resolve().parent


def predictions():
    with gzip.open(ROOT / "raw/ms.geojsonl.gz") as stream:
        for i, line in enumerate(stream):
            data = json.loads(line)
            points = data["geometry"]["coordinates"][0]
            lon, lat = points[0]
            if not (115.7734 < lon < 115.9366 and -32.0294 < lat < -31.8906):
                continue
            p = data["properties"]
            h = p.get("height") or 0
            poly = Polygon([((x - 115.855) * 94500, (-31.96 - y) * 110890) for x, y in points])
            if not poly.is_valid or poly.area < 22 or poly.area > 18000:
                continue
            yield poly, (-1000000 - i), float(h)


def supplement():
    d = pickle.load(open(ROOT / "features.pkl", "rb"))
    assigned = {}
    base = np.asarray([g for g, t in d["building"]])
    ids = np.array([t["id"] for g, t in d["building"]])
    candidate = list(predictions())
    points = np.array([g for g, i, h in candidate])
    print(len(points), "Microsoft polygons in extent", flush=True)
    tree = shapely.STRtree(base)
    m, o = tree.query(points, predicate="intersects")
    areas = shapely.area(shapely.intersection(points[m], base[o]))
    a = shapely.area(points)
    b = shapely.area(base)
    iou = areas / np.maximum(1, a[m] + b[o] - areas)
    best = np.zeros(len(base), dtype=float)
    for mi, oi, score in zip(m, o, iou):
        h = candidate[mi][2]
        if score >= 0.38 and score > best[oi] and 2.2 < h <= 145:
            best[oi] = score
            assigned[int(ids[oi])] = round(h, 2)
    # Existing outlines win in all ambiguous cases. Exclude waterways, road pavement and parks.
    blocked = np.zeros(len(points), bool)
    blocked[m[areas > 5]] = True
    left = np.where(~blocked)[0]
    river = shapely.from_wkb((ROOT / "river.wkb").read_bytes())
    shapely.prepare(river)
    ok = ~shapely.intersects(river, points[left])
    left = left[ok]
    roads = [
        g
        for g, t in d["road"]
        if t.get("highway")
        in ["motorway", "trunk", "primary", "secondary", "tertiary", "residential", "motorway_link"]
    ]
    tree = shapely.STRtree(roads)
    blocked[left[tree.query(points[left], predicate="dwithin", distance=2.0)[0]]] = True
    left = left[~blocked[left]]
    fill = []
    for i in left:
        g, idx, h = candidate[i]
        x, z = g.centroid.coords[0]
        if abs(x) < 1150 and -1450 < z < 850:
            continue
        if g.area < 46 and abs(x) > 2700:
            continue
        if g.area < 28 or (abs(x) < 500 and 950 < z < 1750 and h > 25):
            continue
        tags = {"building": "yes", "id": idx, "source": "Microsoft"}
        if 2.2 < h < 110:
            tags["height"] = f"{h:.2f}"
        fill.append((g, tags))
    print(
        "Matches",
        len(assigned),
        "new features",
        len(fill),
        "central matches",
        sum(k in assigned for k in ids[:50]),
    )
    print("percentiles", np.percentile(list(assigned.values()), [5, 25, 50, 75, 95, 99]))
    (ROOT / "ms_heights.json").write_text(json.dumps(assigned))
    with open(ROOT / "fill.pkl", "wb") as file:
        pickle.dump(fill, file, protocol=5)


if __name__ == "__main__":
    supplement()
