"""Building footprints with heights, use, roof form and street frontage.

Heights come from OpenStreetMap tags first, then matched Microsoft predictions, then use and area.
Each wall knows whether it faces a street and whether a neighbour covers it, so the app can put
shopfronts and awnings on frontages and leave party walls blank.
Usage: python streets/buildings.py build/streets geo, then pack_buildings.py
"""

import gzip
import json
import math
import pickle
import random
import re
import struct
import sys
from collections import Counter
from pathlib import Path

import numpy as np
import shapely
from shapely.geometry import LineString, Point, Polygon, box

sys.path.insert(0, str(Path(__file__).parent))
from ground import PARK, URBAN  # noqa: E402
from osm import X0, X1, Z0, Z1  # noqa: E402

BLOCK = 1024
KINDS = ["house", "walkup", "tower", "curtain", "ribbon", "grid", "shop", "heritage", "shed", "civic", "church",
         "parking", "canopy", "hotel", "warehouse", "special"]
K = {k: i for i, k in enumerate(KINDS)}
ROOFS = {"flat": 0, "hip": 1, "gable": 2, "mono": 3, "saw": 4, "dome": 5}
LANDMARK = json.loads((Path(__file__).parent / "landmarks.json").read_text())
OLD = Polygon([(-330, -1180), (420, -960), (520, -560), (-60, -560), (-420, -720), (-600, -1500), (100, -1760), (760, -1560), (560, -1050), (420, -960)]).buffer(0)


def number(v):
    m = re.search(r"\d+(?:\.\d+)?", str(v or ""))
    return float(m.group()) if m else 0.0


def rectangles(g, most=5):
    """Cover a mostly right-angled footprint with overlapping rectangles, the wings of its roof."""
    ring = np.asarray(g.exterior.coords)
    e = np.diff(ring, axis=0)
    n = np.hypot(*e.T)
    if n.sum() < 1:
        return []
    a = np.arctan2(e[:, 1], e[:, 0]) % (math.pi / 2)
    best = max(a, key=lambda t: (n * (np.abs(np.sin(2 * (a - t))) < .12)).sum())
    c, s = math.cos(-best), math.sin(-best)
    r = ring[:-1] @ np.array([[c, s], [-s, c]])
    q = Polygon(r).buffer(0)
    if q.is_empty:
        return []

    def snap(v):
        v = np.sort(v)
        out = [v[0]]
        for x in v[1:]:
            if x - out[-1] > .9:
                out.append(x)
        return np.array(out)
    xs, ys = snap(r[:, 0]), snap(r[:, 1])
    if len(xs) < 2 or len(ys) < 2 or len(xs) > 14 or len(ys) > 14:
        return []
    cx, cy = (xs[1:] + xs[:-1]) / 2, (ys[1:] + ys[:-1]) / 2
    inside = np.array([[q.contains(Point(x, y)) for x in cx] for y in cy])
    area = np.outer(np.diff(ys), np.diff(xs))
    left, out = inside.copy(), []
    while left.any() and len(out) < most:
        win = None
        for i0 in range(len(cx)):
            for i1 in range(i0, len(cx)):
                run = inside[:, i0:i1 + 1].all(1)
                j = 0
                while j < len(cy):
                    if not run[j]:
                        j += 1
                        continue
                    k = j
                    while k + 1 < len(cy) and run[k + 1]:
                        k += 1
                    gain = (area[j:k + 1, i0:i1 + 1] * left[j:k + 1, i0:i1 + 1]).sum()
                    size = area[j:k + 1, i0:i1 + 1].sum()
                    if gain > 0 and (win is None or gain + .02 * size > win[0]):
                        win = (gain + .02 * size, i0, i1, j, k)
                    j = k + 1
        _, i0, i1, j0, j1 = win
        left[j0:j1 + 1, i0:i1 + 1] = False
        out.append((xs[i0], xs[i1 + 1], ys[j0], ys[j1 + 1]))
        if (area * left).sum() < .035 * (area * inside).sum():
            break
    cover = shapely.union_all([box(a, c2, b, d) for a, b, c2, d in out])
    if cover.symmetric_difference(q).area > .22 * q.area:
        return []
    inv = np.array([[c, -s], [s, c]])
    res = []
    for a, b, c2, d in out:
        m = np.array([(a + b) / 2, (c2 + d) / 2]) @ inv
        res.append((float(m[0]), float(m[1]), float(b - a), float(d - c2), float(best)))
    return res


def classify(t, a, x, z, h, floors, rng):
    """Use and age class. Unmapped uses follow the character of the district."""
    b = t.get("building", "yes")
    p = Point(x, z)
    urban = URBAN.contains(p)
    core = -640 < x < 1120 and -1080 < z < -150
    old = OLD.contains(p)
    if b in ("church", "cathedral", "chapel"):
        return "church"
    if b in ("garage", "garages", "carport", "shed", "toilets", "service", "hut", "outbuilding", "kiosk", "gatehouse", "storage") and a < 420:
        return "canopy" if b == "carport" else "shed"
    if b == "roof" or t.get("amenity") == "shelter":
        return "canopy"
    if b in ("parking",) or t.get("parking") == "multi-storey":
        return "parking"
    if b in ("warehouse", "industrial"):
        return "warehouse"
    if b == "hotel" or t.get("tourism") == "hotel":
        return "hotel" if h > 14 else "heritage" if old else "shop"
    if b in ("apartments", "residential", "dormitory") and (h > 13 or a > 900 and h > 9):
        return "tower" if h > 21 else "walkup"
    if b in ("detached", "house", "terrace", "semidetached_house", "bungalow", "attached"):
        return "house"
    if b in ("hospital", "school", "university", "college", "government", "civic", "public", "library", "healthcare"):
        return "civic" if h < 40 else "grid"
    if b == "train_station" or b == "transportation":
        return "canopy" if h < 8 else "civic"
    if h > 34:
        if x > 1000 or z > 500:
            return "tower" if rng.random() < .75 else "curtain"
        return rng.choice(["curtain", "curtain", "ribbon", "grid", "grid"])
    if urban and core and h > 15:
        return rng.choice(["ribbon", "grid", "grid", "curtain", "grid"])
    if urban and a > 60:
        if old and h < 15 and a < 1900:
            return "heritage" if rng.random() < .62 else "shop"
        if h < 9.5:
            return "shop"
        return rng.choice(["ribbon", "grid", "shop", "walkup"])
    if a < 48 and h < 4.2:
        return "shed"
    if a < 620 and h < 9.5:
        return "house"
    if h > 21:
        return "tower"
    if h > 8.4 and a < 1600:
        return "walkup"
    return "civic" if b in ("commercial", "office", "retail") else "walkup" if h > 6 and a < 1500 else "warehouse" if a > 2500 else "shop" if b == "retail" else "civic"


def keep_streets_open(items, links):
    """Lift buildings that span a street clear of the traffic, leave a passage where a lane runs through one, and cut
    back those that only reach into the road."""
    ways = [(LineString(l["p"]), l) for l in links if not l["tunnel"] and l["len"] > 3]
    strips = [w.buffer(max(l["w"] / 2, 1.6) + .35, cap_style="flat") for w, l in ways]
    tree = shapely.STRtree(strips)
    count, out = Counter(), []
    for q in items:
        out.append(q)
        through, cut, fast = 0, [], False
        for n in tree.query(q["g"], predicate="intersects") if q["low"] < 3 else ():
            line, l = ways[n]
            if strips[n].intersection(q["g"]).area < 1 or l["bridge"] and q["h"] < 8:
                continue
            lane = l["cls"] == "service"
            if lane and (q["g"].contains(Point(l["p"][0])) or q["g"].contains(Point(l["p"][-1]))):
                continue  # the way into its own garage
            through = max(through, line.intersection(q["g"]).length * (.5 if lane else 1))
            fast |= l["cls"].startswith("motorway")
            cut.append(strips[n])
        if not cut:
            continue
        g, taken = q["g"], shapely.union_all(cut)
        share = taken.intersection(g).area / g.area
        rest = sorted((r for r in shapely.get_parts(g.difference(taken)) if r.geom_type == "Polygon"), key=lambda r: -r.area)
        if fast and share > .5 and not q["bridge"]:
            out.pop()
            count["left out"] += 1
        elif q["h"] > 7.4 and (q["bridge"] or g.area > 400 and through > 5 and (share > .45 or rest[0].area < .8 * g.area)):
            q["low"] = 5.4
            count["lifted"] += 1
            if share <= .45 and not q["bridge"]:  # the ground floor stays beside the passage
                for k, r in enumerate(r for r in rest if not r.buffer(-4).is_empty):
                    out.append(q | dict(id=q["id"] + 10 ** 14 * (k + 1), g=shapely.orient_polygons(Polygon(r.exterior)), h=5.5, low=0.0, roof="flat", wings=[], name=""))
                    count["ground floors"] += 1
        elif rest and rest[0].area > max(12, .35 * g.area):
            q["g"] = shapely.orient_polygons(Polygon(rest[0].exterior))
            if q["wings"]:
                q["wings"] = rectangles(q["g"])
                q["roof"] = q["roof"] if q["wings"] else "flat"
            count["cut back"] += 1
    items[:] = out
    print("beside and over streets:", dict(count))


def main(build, geo):
    feat = pickle.loads((geo / "features.pkl").read_bytes())
    ms = json.loads((geo / "ms_heights.json").read_text())
    fill = pickle.loads((geo / "fill.pkl").read_bytes())
    G = pickle.loads((build / "ground.pkl").read_bytes())
    osm = pickle.loads((build / "osm.pkl").read_bytes())
    from pack_ground import heights
    grid = heights(build).astype("f4") / 128

    def ground(x, z):
        f, g = np.clip((x - X0) / 4, 0, grid.shape[1] - 1.01), np.clip((z - Z0) / 4, 0, grid.shape[0] - 1.01)
        i, j = np.floor(f).astype(int), np.floor(g).astype(int)
        u, v = f - i, g - j
        return (grid[j, i] * (1 - u) + grid[j, i + 1] * u) * (1 - v) + (grid[j + 1, i] * (1 - u) + grid[j + 1, i + 1] * u) * v

    region = box(X0 + 2, Z0 + 2, X1 - 2, Z1 - 2)
    parts = [(g, t) for g, t in feat["part"] if region.contains(g.representative_point())]
    ptree = shapely.STRtree([g for g, _ in parts])
    road = G["road"]
    shapely.prepare(road)
    walk = shapely.union_all([G["paths"]["mall"], G["paths"]["paver"], G["paths"]["concrete"], road])
    front = shapely.STRtree([q for q in shapely.get_parts(walk)])
    fparts = list(shapely.get_parts(walk))
    items, used, count, places = [], Counter(), Counter(), set()
    source = [(g, t, False) for g, t in feat["building"] + fill] + [(g, t, True) for g, t in parts]
    drop = set(LANDMARK["drop"])
    for g, t, part in source:
        if not g.is_valid or not region.contains(g.representative_point()) or t["id"] in drop:
            continue
        b = t.get("building", "yes")
        if b in ("no", "underground", "ruins", "demolished") or t.get("location") == "underground" or t.get("tunnel"):
            continue
        if b == "construction" and g.area > 900 and str(t["id"]) not in LANDMARK["styles"]:
            continue
        if not part:
            hit = [k for k in ptree.query(g, predicate="intersects") if parts[k][0].intersection(g).area > .6 * parts[k][0].area]
            if hit and shapely.union_all([parts[k][0] for k in hit]).intersection(g).area > .62 * g.area:
                continue  # its parts describe it better
        # One mapped building can have several outlines. The first keeps the plain number.
        uid = t["id"] + 10 ** 12 * used[t["id"]]
        used[t["id"]] += 1
        a = g.area
        if a < 7:
            continue
        x, z = g.representative_point().coords[0]
        if (place := (round(x), round(z), round(a))) in places:
            continue  # the same outline in two relations
        places.add(place)
        rng = random.Random(t["id"])
        own = LANDMARK["styles"].get(str(t["id"]), {})
        floors, h = number(t.get("building:levels")), number(t.get("height"))
        urban = URBAN.contains(Point(x, z))
        cls = b if not part else t.get("building:part", "yes")
        small = cls in ("garage", "carport", "shed", "roof", "toilets", "service", "hut", "outbuilding", "kiosk") and a < 420
        apt = cls in ("apartments", "hotel", "dormitory", "residential") and a > 300
        house = cls in ("detached", "house", "terrace", "semidetached_house") or (cls in ("yes", "residential") and not urban and a < 460)
        if h > 20 and part and not floors:
            floors = h / 3.9
        if not h and not floors and str(t["id"]) in ms:
            e = ms[str(t["id"])]
            if house or not urban and a < 700:
                h = max(2.9, e - (.8 if house else .15))
            elif e > 11:
                h = e
        if not h:
            if not floors:
                if small or a < 48:
                    floors = 1
                elif house:
                    floors = rng.choice((1, 1, 1, 1, 2))
                elif apt:
                    floors = rng.choice((3, 3, 4, 4, 5, 6))
                elif urban and a > 420:
                    floors = rng.choice((2, 2, 3, 3, 4, 4, 5, 6))
                else:
                    floors = rng.choice((1, 1, 2, 2, 3)) if urban else rng.choice((1, 1, 1, 2))
            h = floors * (2.95 if house else 3.12 if apt else 3.65) + rng.uniform(.3, .9)
        h = own.get("h", h)
        if small:
            h = min(h, 4.2)
        if h > 270 or h < 1.8:
            continue
        low = number(t.get("min_height")) if t.get("min_height") else own.get("min", 0)
        kind = own.get("kind") or classify(t, a, x, z, h, floors, rng)
        want = own.get("roof")
        if part and h > 34 and kind not in ("tower", "hotel") and "kind" not in own:
            kind = "curtain"
        s = shapely.orient_polygons(g.simplify(.12 if a < 6000 else .2))
        if s.geom_type != "Polygon" or s.area < 6:
            continue
        holes = [r for r in s.interiors if Polygon(r).area > 18]
        s = Polygon(s.exterior, holes)
        shape = t.get("roof:shape", "")
        roof, wings = "flat", []
        if kind in ("house", "church") or shape in ("hipped", "gabled", "pyramidal", "side_hipped", "half-hipped", "hipped-and-gabled", "cross_gabled", "round_gabled", "gabled_row", "saltbox") \
                or kind in ("walkup", "shed", "heritage", "civic", "warehouse") and h < 11 and a < 900 and rng.random() < {"walkup": .62, "shed": .4, "heritage": .25, "civic": .3, "warehouse": .7}[kind]:
            if shape != "flat" and not holes:
                wings = rectangles(s)
                if wings:
                    roof = "gable" if "gable" in shape or kind == "church" or kind == "warehouse" or shape == "" and rng.random() < .24 else "hip"
        if shape == "sawtooth":
            roof = "saw"
        if want:
            roof, wings = want, [] if want == "flat" else wings or rectangles(s)
            roof = roof if wings else "flat"
        if kind == "house" and roof == "flat" and rng.random() < .5 and a < 260:
            kind = "shed" if h < 3.4 and a < 60 else "house"
        items.append(dict(id=uid, g=s, h=float(h), low=float(low), kind=kind, roof=roof, wings=wings, floors=int(round(floors)) or 0,
                          bridge=b == "bridge" or bool(t.get("bridge")), name=t.get("name", ""), x=x, z=z, own=own, seed=rng.randrange(256), urban=urban, area=a))
        count[kind] += 1
    print(len(items), "buildings", dict(count))
    keep_streets_open(items, pickle.loads((build / "network.pkl").read_bytes())["links"])
    # Neighbours and frontages, wall by wall.
    geoms = [i["g"] for i in items]
    tree = shapely.STRtree(geoms)
    out_d, sign = 0.7, []
    for q in items:
        rings = [np.asarray(q["g"].exterior.coords)] + [np.asarray(r.coords) for r in q["g"].interiors]
        flags, base = [], []
        for r in rings:
            e = np.diff(r, axis=0)
            n = np.hypot(*e.T)
            nrm = np.c_[e[:, 1], -e[:, 0]] / np.maximum(n, 1e-6)[:, None]
            mid = (r[1:] + r[:-1]) / 2
            for k in range(len(e)):
                f = 0
                probe = [r[k] + e[k] * u + nrm[k] * out_d for u in (.2, .5, .8)]
                cover = 0
                for p in probe:
                    near = [items[m]["h"] for m in tree.query(Point(p), predicate="within") if items[m] is not q]
                    cover += bool(near) and max(near) > q["h"] * .55
                if cover >= 2:
                    f |= 2
                elif n[k] > 2.2:
                    look = Point(mid[k] + nrm[k] * 3.4)
                    if len(front.query(look, predicate="intersects")) and any(fparts[m].contains(look) for m in front.query(look, predicate="intersects")):
                        f |= 1
                    far = Point(mid[k] + nrm[k] * 9)
                    if road.contains(far) or road.contains(Point(mid[k] + nrm[k] * 13)):
                        f |= 4
                flags.append(f)
            base.append(ground(r[:, 0], r[:, 1]))
        q["rings"], q["flags"] = rings, flags
        b = np.concatenate(base)
        q["base"], q["high"] = float(b.min()), float(b.max())
    # Names for signs: mapped businesses beside a street frontage.
    names = []
    for i, x, z, t in osm["points"]:
        if t.get("name") and t.get("amenity") in ("restaurant", "cafe", "bar", "pub", "fast_food", "bank", "pharmacy", "nightclub", "ice_cream", "post_office", "clinic", "dentist", "doctors") and str(t.get("level", "0")).split(";")[0] in ("0", ""):
            names.append((x, z, t["name"][:28], t["amenity"]))
    shops = []
    for x, z, name, use in names:
        hit = tree.query(Point(x, z).buffer(2.5), predicate="intersects")
        best = None
        for m in hit:
            q = items[m]
            r = q["rings"][0]
            for k in range(len(r) - 1):
                if not q["flags"][k] & 1:
                    continue
                a, b = r[k], r[k + 1]
                ab = b - a
                L = np.hypot(*ab)
                u = np.clip(((x, z) - a) @ ab / (L * L), 0, 1)
                d = np.hypot(*(a + ab * u - (x, z)))
                if d < 16 and L > 3 and (best is None or d < best[0]):
                    best = (d, q["id"], k, float(u * L))
        if best:
            shops.append(dict(b=best[1], e=best[2], at=round(best[3], 1), n=name, u=use))
    print(len(shops), "named frontages")
    (build / "buildings.pkl").write_bytes(pickle.dumps(items, protocol=5))
    (build / "shops.json").write_text(json.dumps(shops, separators=(",", ":"), ensure_ascii=False))
    print("named", len({q["name"] for q in items if q["name"]}))


if __name__ == "__main__":
    main(Path(sys.argv[1]), Path(sys.argv[2]))
