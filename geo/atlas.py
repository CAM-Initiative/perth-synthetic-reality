"""Bake a road and land-cover atlas in local coordinates, including soft contact occlusion."""

import pickle, sys, os, math
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
from terrain import EXTENT

ROOT = Path(__file__).resolve().parents[1]
N = int(sys.argv[1]) if len(sys.argv) > 1 else 16384
scale = N / (EXTENT * 2)
rng = np.random.default_rng(114566)
data = pickle.load(open(ROOT / "geo/features.pkl", "rb"))
data["building"] += pickle.load(open(ROOT / "geo/fill.pkl", "rb"))
atlas = Image.new("RGB", (N, N), (136, 135, 114))
draw = ImageDraw.Draw(atlas)


def pts(g):
    return ((np.asarray(g.coords) + EXTENT) * scale).ravel().tolist()


def color(c, amp):
    bias = rng.normal(0, amp)
    return tuple(np.clip(np.asarray(c) + bias, 0, 255).astype(int).tolist())


def poly(g, c):
    draw.polygon(pts(g.exterior), fill=c)


def roadline(seq, c, w):
    if w > 0:
        draw.line(seq, c, width=max(1, round(w * scale)), joint="curve")


def num(v, d):
    try:
        return float(v.split(";")[0].split(" ")[0])
    except:
        return d


def width(t):
    kind = t.get("highway")
    w = {
        "motorway": 12,
        "primary": 10,
        "motorway_link": 6,
        "trunk": 11,
        "secondary": 9.5,
        "tertiary": 8,
        "residential": 6.9,
        "service": 4,
        "living_street": 5,
        "unclassified": 6.8,
        "cycleway": 2.9,
        "track": 2.9,
        "footway": 1.7,
        "path": 2.1,
        "bridleway": 2,
        "pedestrian": 4,
        "steps": 2,
        "corridor": 1,
    }.get(kind, 4.8)
    if "lanes" in t:
        w = 3.28 * num(t["lanes"], 2) + 1.0
    return min(35, num(t.get("width"), w))


for g, t in sorted(data["other"], key=lambda item: -item[0].area):
    typ = t.get("landuse")
    lc = {
        "residential": (139, 134, 113),
        "industrial": (148, 145, 139),
        "construction": (165, 139, 111),
        "retail": (156, 152, 142),
        "commercial": (151, 148, 139),
        "railway": (104, 99, 86),
        "brownfield": (139, 119, 93),
        "flowerbed": (85, 95, 58),
        "conservation": (83, 98, 57),
    }.get(typ)
    if t.get("natural") in ("sand", "beach"):
        lc = (201, 184, 145)
    if t.get("amenity") in ["school", "hospital", "university", "place_of_worship"]:
        lc = (158, 153, 137)
    if t.get("leisure") == "swimming_pool":
        lc = (70, 148, 156)
    if lc:
        poly(g, color(lc, 8))
for g, t in sorted(data["green"], key=lambda item: -item[0].area):
    grass = (104, 121, 77)
    if t.get("natural") in ("wood", "scrub", "heath") or t.get("landuse") == "forest":
        grass = (76, 87, 54)
    if t.get("leisure") == "pitch":
        grass = (102, 131, 76)
    if t.get("leisure") == "garden":
        grass = (89, 111, 62)
    if t.get("leisure") == "golf_course":
        grass = (117, 137, 81)
    poly(g, color(grass, 8))
for g, t in data["water"]:
    if g.area < 110000:
        poly(g, (58, 83, 80))
for g, t in data["other"]:
    if t.get("amenity") == "parking" and t.get("parking") not in ["underground", "multi-storey"]:
        poly(g, color((96, 94, 88), 6))
    elif ("area:highway" in t or t.get("highway") in ["pedestrian", "footway"]) and t.get(
        "indoor"
    ) != "yes":
        poly(g, color((170, 161, 143), 7))


def plotpoints(q):
    return ((np.asarray(q) + EXTENT) * scale).ravel().tolist()


parcels = pickle.load(open(ROOT / "geo/parcels.pkl", "rb"))
for uid, corners, drive, pool in parcels:
    turf = [
        (111, 123, 80),
        (119, 124, 91),
        (135, 126, 95),
        (112, 126, 76),
        (145, 136, 112),
        (101, 116, 77),
    ]
    draw.polygon(plotpoints(corners), fill=color(turf[uid % len(turf)], 10))
for uid, corners, drive, pool in parcels:
    roadline(plotpoints(drive), color((163, 154, 138), 15), 3.6)
    if pool:
        draw.polygon(plotpoints(pool), fill=(84, 144, 154), outline=(203, 194, 175), width=1)
    roadline(plotpoints(corners[:3]), (84, 87, 62), 0.85)
    roadline(plotpoints(corners[3:] + corners[:1]), (89, 93, 66), 0.7)
# Soft and speckled verge texture under the kerbs.
roads = []
for g, t in data["road"]:
    if (
        t.get("tunnel") in ["yes", "building_passage"]
        or t.get("indoor") == "yes"
        or t.get("level", "0") not in ["0", "0;1"]
    ):
        continue
    if t.get("highway") in ["platform", "elevator", "construction", "proposed", "corridor", "raceway"]:
        continue
    w = width(t)
    typ = t["highway"]
    walk = typ in ["cycleway", "path", "steps", "footway", "pedestrian", "track", "bridleway"]
    col = (159, 151, 137) if walk else ((78, 79, 78) if w > 8 else (91, 90, 86))
    if walk and t.get("surface") in ["dirt", "sand", "gravel", "unpaved"]:
        col = (160, 134, 105)
    if typ == "cycleway":
        col = (134, 96, 80)
    if t.get("service") == "driveway":
        col = (142, 137, 126)
    roads.append((pts(g), w, color(col, 3), walk, typ, t))
roads.sort(key=lambda r: r[1])
for seq, w, c, walk, typ, t in roads:
    if walk:
        roadline(seq, c, w)
    else:
        roadline(seq, (112, 119, 92), w + 6.8)
        roadline(seq, (139, 136, 125), w + 3.8)
        roadline(seq, (167, 161, 147), w + 1.8)
        roadline(seq, (61, 61, 59), w + 0.7)
for seq, w, c, walk, typ, t in roads:
    if not walk:
        roadline(seq, c, w)
for seq, w, c, walk, typ, t in roads:
    if w >= 7.5 and not walk and typ != "service" and scale > 0.5:
        if typ in ("motorway", "primary", "trunk", "secondary") or t.get("lanes", "1") not in ["1", "2"]:
            xy = np.array(seq).reshape(-1, 2)
            nd = max(1, int(round(num(t.get("lanes"), 2))))
            for a, b in zip(xy, xy[1:]):
                delta = b - a
                ln = math.hypot(*delta)
                if ln < 3:
                    continue
                vec = delta / ln
                normal = np.array([-vec[1], vec[0]])
                for n in range(1, nd):
                    origin = a + normal * (n / nd - 0.5) * w * scale
                    for s in range(0, int(ln), max(4, round(scale * 10))):
                        draw.line(
                            [tuple(origin + vec * s), tuple(origin + vec * min(ln, s + 3 * scale))],
                            (136, 136, 127),
                            width=1,
                        )
        elif w > 8:
            roadline(seq, (128, 125, 115), 0.23)
for g, t in data["line"]:
    if t.get("railway") in ("rail", "light_rail") and "tunnel" not in t:
        seq = pts(g)
        roadline(seq, (86, 79, 70), 3.1)
        roadline(seq, (140, 136, 123), 1)
    elif t.get("barrier") in ["wall", "hedge", "fence"]:
        roadline(pts(g), (81, 80, 61), 0.45)
print("Completed land and transport", flush=True)
# Soft baked AO falls away from footprints and canopy centres. The render adds sun shadows separately.
aosize = min(N, 8192)
ao = Image.new("L", (aosize, aosize), 0)
ad = ImageDraw.Draw(ao)
ratio = aosize / (2 * EXTENT)
for g, t in data["building"]:
    xy = ((np.asarray(g.exterior.coords) + EXTENT) * ratio).ravel().tolist()
    ad.polygon(xy, fill=140)
    ad.line(xy, fill=121, width=max(1, int(ratio * 1.2)))
    if abs(g.centroid.x) > 4300 or abs(g.centroid.y) > 4300:
        # Preserve visible urban texture even where tiny geometry is culled.
        poly(g, color((145, 137, 124), 27))
trees = ROOT / "data/geo_trees.npy"
if trees.exists():
    for x, z, r in np.load(trees).astype(float) * ratio:
        a, b = x + aosize / 2, z + aosize / 2
        r = max(0.52, r * 0.67)
        ad.ellipse((a - r, b - r, a + r, b + r), fill=158)
ao = ao.filter(ImageFilter.GaussianBlur(radius=ratio * 1.95))
if aosize < N:
    ao = ao.resize((N, N), Image.Resampling.BILINEAR)
fields = []
for pitch, amplitude in [(180, 9), (32, 7), (9, 5), (3, 4)]:
    n = max(24, round(2 * EXTENT / pitch))
    noise = Image.fromarray(rng.normal(128, amplitude, size=(n, n)).clip(0, 255).astype("uint8"))
    fields.append(noise.resize((N, N), Image.Resampling.BICUBIC))
for z in range(0, N, 192):
    crop = (0, z, N, min(N, z + 192))
    tile = np.asarray(atlas.crop(crop), dtype="f4")
    shade = np.asarray(ao.crop(crop), dtype="f4")
    tile *= 1 - shade[..., None] / 320
    tex = rng.normal(0, 6.0, size=tile.shape[:2]).astype("f4")
    for noise in fields:
        tex += np.asarray(noise.crop(crop), dtype="f4") - 128
    tile += tex[..., None]
    atlas.paste(Image.fromarray(tile.clip(0, 255).astype("uint8")), (0, z))
dest = ROOT / "data/ground.jpg"
temp = ROOT / "data" / f"geo_atlas{N}.jpg"
atlas.save(temp, quality=94, subsampling=0)
os.replace(temp, dest)
atlas.resize((1400, 1400)).save(ROOT / "geo/overview.jpg", quality=95)
print("Wrote ground atlas", N, flush=True)
