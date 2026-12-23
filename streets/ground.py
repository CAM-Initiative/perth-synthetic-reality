"""Turn streets, paths, parks and water into ground surfaces: carriageways with rounded kerb
returns, medians, footpaths, a 1 m land-cover raster, kerb lines, bridge decks and shorelines.

Output: build/streets/ground.pkl. All polygons are in project metres. pack.py cuts them into tiles.
"""

import pickle
import sys
from pathlib import Path

import cv2
import numba as nb
import numpy as np
import shapely
from shapely.geometry import LineString, MultiPolygon, Point, Polygon, box

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).parent))
from footbridges import Ground  # noqa: E402
from levels import across, length  # noqa: E402
from network import PARK  # noqa: E402
from osm import X0, X1, Z0, Z1  # noqa: E402
from tunnel import mouths  # noqa: E402

REGION = box(X0, Z0, X1, Z1)
# Central streets are paved from kerb to frontage. Elsewhere a verge separates path and kerb.
URBAN = shapely.union_all([
    Polygon([(-560, -170), (-640, -560), (-700, -1010), (-470, -1530), (120, -1720), (760, -1560), (1130, -1150),
             (1460, -760), (1830, -330), (1700, -160), (760, -430), (420, -140), (150, 60), (-330, 40)]),
    Polygon([(-330, 1020), (-150, 1010), (-40, 1270), (-120, 1640), (-330, 1640), (-420, 1300)]),  # Mends Street
    Polygon([(-1720, -1040), (-1660, -1240), (-700, -1010), (-690, -760), (-1500, -880)]),  # Hay Street west
])
# Grass avenues through the bush of Kings Park, and the clear half width judged from photographs taken from
# the DNA Tower. The other mapped grass ways are mown strips.
VISTAS = {"Broadwalk": 14, "Long Vista": 7, "Short Vista": 6}
VOID, PAVING, YARD, LAWN, DRY, BUSH, BED, SAND, LOT, BALLAST, DECK, COURT, DIRT, ROCK, GRAVEL, POOL, ROAD, PATH = range(18)


def parts(g):
    return [q for q in shapely.get_parts(g) if q.geom_type == "Polygon"] if not g.is_empty else []


def clean(g, least=1.0, hole=.8):
    """Drop slivers and pinholes that would stall the triangulator."""
    out = []
    for q in parts(g):
        if q.area < least:
            continue
        rings = [r for r in q.interiors if Polygon(r).area > hole]
        out.append(Polygon(q.exterior, rings))
    return MultiPolygon(out)


def carriageways(net, river):
    edges = [e for e in net["edges"] if not e["bridge"] and not e["tunnel"]]
    shapes = [LineString(e["p"]).buffer(e["w"] / 2, quad_segs=5) for e in edges]
    road = shapely.union_all(shapes)
    fill, between = [], []
    for j in net["junctions"]:
        arms = [net["links"][k] for k in j["into"] + j["out"]]
        streets = {l["edge"] for l in arms}
        if len(streets) < 3 or all(l["cls"].startswith("motorway") for l in arms):
            continue
        rank = max(l["rank"] for l in arms)
        r = 6.0 if j["signal"] else 4.6 if rank >= 2 else 3.2
        disc = Point(j["x"], j["z"]).buffer(max(l["w"] for l in arms) * .9 + r + 7)
        near = road.intersection(disc)
        round_ = near.buffer(r, quad_segs=6).buffer(-r, quad_segs=6).intersection(disc.buffer(-.5))
        fill.append(round_)
        if rank >= 2:
            # What lies between two carriageways, or a street and its slip road, is an island. In the middle, where the
            # streets cross, it is not.
            middle = shapely.MultiPoint([net["links"][k]["p"][-1] for k in j["into"]] + [net["links"][k]["p"][0] for k in j["out"]]).convex_hull.buffer(1)
            for g in parts(round_.difference(road)):
                rest = g.boundary.difference(near.buffer(.05))  # where the verge or the median carries on
                if g.area > 5 and rest.length < .2 * g.length and g.intersection(middle).area < .5 * g.area:
                    between.append((g, rest.buffer(1.3)))
    road = shapely.union_all([road, *fill])
    road = road.buffer(-.35, quad_segs=3).buffer(.35, quad_segs=3)
    return edges, road, between


def noses(between, swept):
    """The islands that are left at junctions once vehicles have room, with round ends."""
    lanes = parts(swept.buffer(.25))
    tree, out = shapely.STRtree(lanes), []
    for g, rest in between:
        b = g.envelope.buffer(1)
        h = g.difference(shapely.union_all([lanes[k].intersection(b) for k in tree.query(g, predicate="intersects")]))
        h = shapely.union_all([h.buffer(-.55, quad_segs=4).buffer(.55, quad_segs=4), h.intersection(rest)])
        out += [q for q in parts(h) if q.area > max(3, .2 * g.area)]
    return shapely.union_all(out)


def flush(lines, build):
    """The ends of bridges and raised approaches. The ground there is as high as they are, so it is carriageway too."""
    ground, out = Ground(build), []
    for l in lines:
        if not l["bridge"] or l["kind"] != "road":
            continue
        u = np.linspace(0, length(l), max(2, int(length(l) // 1.5) + 1))
        x, z, y, _ = across(l, u, l["w"] / 2 + .5, l["w"] / 4)
        near = (y - ground(x, z)).min(0) < .7
        mid = len(x) // 2
        for k in np.flatnonzero(near[:-1] | near[1:]):
            out.append(LineString([(x[mid, k], z[mid, k]), (x[mid, k + 1], z[mid, k + 1])]).buffer(l["w"] / 2 + .5, cap_style="square"))
    return shapely.union_all(out)


@nb.njit
def trail(p, base, out):
    """Where the back axle goes while the front one follows a path and then runs straight on for its own distance."""
    t = p[1] - p[0]
    r = p[0] - t / max(np.hypot(t[0], t[1]), 1e-6) * base
    e = p[-1] - p[-2]
    e = e / max(np.hypot(e[0], e[1]), 1e-6) * base / 5
    most = 0.
    for i in range(len(out)):
        f = p[i] if i < len(p) else p[-1] + e * (i - len(p) + 1)
        d = f - r
        r = f - d / max(np.hypot(d[0], d[1]), 1e-6) * base
        out[i] = r
        if 0 < i < len(p):
            t = p[i] - p[i - 1]
            most = max(most, abs(t[0] * d[1] - t[1] * d[0]) / max(np.hypot(t[0], t[1]) * np.hypot(d[0], d[1]), 1e-6) * base / 2)
    return most


def driven(build):
    """What the wheels of a car sweep along the lanes and turning paths of paths.cpp, where those are on the ground: those in
    front along the path, those behind inside the bend. Buses are longer. Kerbs keep clear of it."""
    x, y, z, line = np.fromfile(build / "paths.f32", "f4").reshape(-1, 4).astype(float).T
    low = np.abs(y - Ground(build)(x, z)) < .7
    first = np.flatnonzero(np.r_[True, (line[1:] != line[:-1]) | (low[1:] != low[:-1])])
    out = []
    for a, b in zip(first, np.r_[first[1:], len(x)]):
        p = np.c_[x[a:b], z[a:b]]
        if not low[a] or b - a < 2 or np.ptp(p, axis=0).max() < .3:
            continue
        out.append(LineString(p).simplify(.02).buffer(1.15, cap_style="flat"))
        back = np.empty((b - a + 5, 2))
        if trail(p, 6. if line[a] < 0 else 2.8, back) > .12:
            out.append(LineString(back).simplify(.02).buffer(1.15 if line[a] < 0 else 1., cap_style="flat"))
    return shapely.union_all(out)


def fill_raster(img, g, value):
    for q in parts(g):
        rings = [np.asarray(q.exterior.coords)] + [np.asarray(r.coords) for r in q.interiors]
        pts = [np.rint((r - [X0, Z0]) * 16).astype(np.int32) for r in rings]
        cv2.fillPoly(img, pts, int(value), lineType=cv2.LINE_8, shift=4)


def mown(osm):
    """Ways on grass: part of the land cover, not of the paths."""
    for _, nodes, t in osm["ways"]:
        if t.get("surface") == "grass" and t["highway"] in ("path", "footway", "track"):
            yield LineString([(x, z) for _, x, z in nodes]), VISTAS.get(t.get("name"), 1.3)


def landcover(feat, osm, road, medians, buildings):
    solids = [g for g, _ in feat["building"]]
    index = shapely.STRtree(solids)

    def built(g):
        """A site that is mapped as under construction although its buildings stand."""
        return sum(solids[k].intersection(g).area for k in index.query(g, predicate="intersects")) > .3 * g.area

    cols, rows = int(X1 - X0), int(Z1 - Z0)
    img = np.full((rows, cols), YARD, np.uint8)
    fill_raster(img, URBAN, PAVING)
    layers = []
    for g, t in feat["green"] + feat["other"]:
        if not g.intersects(REGION):
            continue
        n, l, le, a = t.get("natural"), t.get("landuse"), t.get("leisure"), t.get("amenity")
        m, r = t.get("man_made"), t.get("railway")
        v = None
        if n in ("wood",):
            v = BUSH if g.area > 1500 else BED
        elif n in ("scrub", "heath", "shrubbery", "wetland"):
            v = BUSH if g.area > 900 else BED
        elif n in ("beach", "sand"):
            v = SAND
        elif n == "bare_rock":
            v = ROCK
        elif l in ("grass", "village_green", "recreation_ground", "meadow") or n in ("grass", "grassland"):
            v = LAWN
        elif le == "garden" or l == "flowerbed":
            v = BED if g.area < 900 else LAWN
        elif le in ("park", "golf_course", "common", "dog_park"):
            v = LAWN
        elif le == "nature_reserve":
            v = None
        elif le == "pitch":
            v = LAWN if g.area > 1600 else COURT
        elif le == "playground":
            v = COURT if g.area < 6000 else BUSH  # the big one is Naturescape, in the bush of Kings Park
        elif le == "track":
            v = COURT
        elif le == "swimming_pool":
            v = POOL
        elif a == "parking" and t.get("parking", "surface") in ("surface", "street_side", "lane"):
            v = LOT
        elif r == "platform":
            v = PAVING
        elif l == "railway":
            v = BALLAST
        elif m == "pier":
            v = DECK
        elif l in ("construction", "brownfield"):
            v = PAVING if built(g) else DIRT
        elif l in ("commercial", "retail") and g.area < 60000:
            v = PAVING
        elif l == "industrial":
            v = LOT
        elif t.get("highway") == "pedestrian" or t.get("place") == "square" or m == "courtyard":
            v = PAVING
        elif t.get("highway") in ("service",):
            v = LOT
        elif l == "cemetery" or t.get("tourism") == "zoo":
            v = LAWN
        elif a in ("school", "hospital", "college"):
            v = PAVING
        if v is not None:
            layers.append((-g.area, v, g))
    layers += [(-g.area, LOT, g) for g, t in feat["building"] if t.get("amenity") == "bus_station" and g.intersects(REGION)]
    order = {LAWN: 0, PAVING: 0, LOT: 1, BUSH: 1, DIRT: 1, BALLAST: 1, COURT: 2, BED: 2, SAND: 2, POOL: 3, DECK: 3, ROCK: 2}
    for area, v, g in sorted(layers, key=lambda q: (order[q[1]], q[0])):
        fill_raster(img, g, v)
    # The bush reserve between the mapped woods and lawns of Kings Park.
    park = np.zeros_like(img)
    fill_raster(park, PARK.difference(shapely.union_all([g for g, t in feat["green"] if t.get("landuse") == "grass" or t.get("leisure") in ("pitch", "garden")])), 1)
    mask = (park > 0) & np.isin(img, (YARD,))
    img[mask] = BUSH
    for line, half in mown(osm):
        fill_raster(img, line.buffer(half), LAWN)
    for g in medians:
        thin = g.area / max(g.length, 1)
        fill_raster(img, g, PAVING if thin < .8 else BED if thin < 2.4 and URBAN.contains(g.centroid) else LAWN)
    # Rail corridors that have no land-use polygon.
    for wid, nodes, t in osm["rails"]:
        if t["railway"] == "rail" and t.get("tunnel", "no") == "no" and t.get("bridge", "no") == "no":
            fill_raster(img, LineString([(x, z) for _, x, z in nodes]).buffer(2.4, cap_style="flat"), BALLAST)
    return img


def footpaths(net, osm, road, water, buildings, medians):
    """Path polygons by finish. Mapped footways first, then a kerbside strip where none exists."""
    solid = shapely.union_all([road, water, buildings])
    town = road.buffer(4.4, quad_segs=3).difference(road).intersection(URBAN)
    kinds = {"paver": [town], "concrete": [], "asphalt": [], "red": [], "gravel": [], "steps": [], "mall": []}
    lines = []
    for wid, nodes, t in osm["ways"]:
        h = t["highway"]
        if h not in ("footway", "cycleway", "path", "pedestrian", "steps", "track") or t.get("indoor") == "yes":
            continue
        if t.get("tunnel", "no") != "no" or t.get("bridge", "no") != "no" or t.get("surface") == "grass":
            continue
        if str(t.get("level", "0")).split(";")[0] not in ("0", "", "1"):
            continue
        p = [(x, z) for _, x, z in nodes]
        s = t.get("surface", "")
        if t.get("area") == "yes" and len(p) > 3 and p[0] == p[-1]:
            g = Polygon(p).buffer(0)
            kinds["mall"].append(g)
            continue
        line = LineString(p)
        if h == "pedestrian":
            kinds["mall"].append(line.buffer(7.5 if URBAN.intersects(line) else 2.5, cap_style="flat"))
            continue
        half = {"footway": .95, "cycleway": 1.55, "path": .8, "steps": 1.3, "track": 1.5}[h]
        kind = ("steps" if h == "steps" else "red" if h == "cycleway" and s in ("asphalt", "") else
                "gravel" if s in ("gravel", "fine_gravel", "compacted", "dirt", "ground", "unpaved", "sand", "woodchips") or h in ("track", "path") and not s else
                "paver" if s in ("paving_stones", "bricks", "tiles", "sett") else
                "asphalt" if s == "asphalt" else "concrete")
        kinds[kind].append(line.buffer(half, cap_style="round", quad_segs=3))
        lines.append(line)
    mapped = shapely.union_all([l.buffer(5.5, quad_segs=2) for l in lines])
    plain = [LineString(e["p"]).buffer(e["w"] / 2 + 2.75, cap_style="flat") for e in net["edges"]
             if e["cls"] in ("residential", "tertiary", "secondary", "primary", "unclassified") and not e["bridge"]
             and not PARK.contains(Point(e["p"][0]))]
    strip = shapely.union_all(plain).difference(shapely.union_all([road.buffer(1.2, quad_segs=2), mapped, URBAN]))
    kinds["concrete"].append(strip.buffer(-.3).buffer(.3))
    out, taken = {}, solid
    for k in ("steps", "mall", "paver", "red", "asphalt", "concrete", "gravel"):
        g = shapely.union_all(kinds[k]).intersection(REGION).difference(taken) if kinds[k] else MultiPolygon()
        g = clean(g.simplify(.06), 1.2)
        out[k] = g
        taken = shapely.union_all([taken, g.buffer(.02)])
        print("  path", k, len(g.geoms), round(g.area))
    return out


if __name__ == "__main__":
    build, geo = Path(sys.argv[1]), Path(sys.argv[2])
    net, osm, lines = (pickle.loads((build / f"{n}.pkl").read_bytes()) for n in ("network", "osm", "levels"))
    feat = pickle.loads((geo / "features.pkl").read_bytes())
    river = shapely.from_wkb((geo / "river.wkb").read_bytes()).intersection(REGION.buffer(400))
    lakes = [g for g, t in feat["water"] if t.get("natural") == "water" and g.area < 110000 and g.intersects(REGION) and g.area > 30]
    water = shapely.union_all([river, *[g for g in lakes if not river.contains(g.representative_point())]])
    edges, road, between = carriageways(net, river)
    swept = driven(build)
    road = shapely.union_all([road, flush(lines, build)])
    islands = [g for g, t in feat["other"] if t.get("area:highway") == "traffic_island"]
    left = noses(between, swept)
    print("islands at junctions", len(parts(left)), round(left.area), "m2")
    road = shapely.union_all([road.difference(shapely.union_all([*islands, left])), swept]).difference(water.buffer(-.2)).intersection(REGION)
    road = road.buffer(.35, quad_segs=2).buffer(-.35, quad_segs=2)  # no strip of kerb is thinner than that
    # The cuttings at the mouths of the Northbridge Tunnel have walls and a road of their own (tunnel.py).
    cuttings = shapely.union_all([m.floor for m in mouths(net["edges"])])
    road = clean(shapely.set_precision(road.simplify(.07).difference(cuttings), .01), 3, 1.2)
    # A gap of a few square metres between two carriageways is an accident of their widths, unless an island is mapped there.
    mapped = shapely.STRtree([*islands, *parts(left)])
    road = MultiPolygon([Polygon(q.exterior, [r for r in q.interiors if Polygon(r).area > 5 or len(mapped.query(Polygon(r), predicate="intersects"))]) for q in road.geoms])
    print("road", len(road.geoms), round(road.area), "m2", shapely.get_num_coordinates(road), "points")
    closed = road.buffer(5.2, quad_segs=3).buffer(-5.2, quad_segs=3).difference(road.buffer(.05))
    solids = [g for g, t in feat["building"] if g.intersects(REGION)]
    buildings = shapely.union_all(solids)
    medians = [g for g in parts(closed) if g.area > 5 and g.area / g.length < 3.1 and not buildings.intersects(g)]
    print("medians", len(medians))
    paths = footpaths(net, osm, shapely.union_all([road, cuttings]), water, buildings, medians)
    cover = landcover(feat, osm, road, medians, buildings)
    # Bits 5 and 6 mark paths and carriageways. The class underneath stays readable.
    for bit, shapes in ((32, list(paths.values())), (64, [road, cuttings])):
        mask = np.zeros_like(cover)
        for g in shapes:
            fill_raster(mask, g, 1)
        cover |= mask * np.uint8(bit)
    fill_raster(cover, water, VOID)
    for g, t in feat["other"]:
        if t.get("man_made") == "pier":
            fill_raster(cover, g, DECK)
    print("cover", np.bincount(cover.ravel() & 31, minlength=18))
    land = clean(shapely.set_precision(REGION.difference(shapely.union_all([road, water, cuttings])), .01), 2, 1)
    piers = [(g, t) for g, t in feat["other"] if t.get("man_made") == "pier" and g.intersects(REGION)]
    (build / "ground.pkl").write_bytes(pickle.dumps(dict(
        road=road, land=land, water=water, river=river, medians=medians, paths=paths, cover=cover, piers=piers,
        islands=islands, cuttings=cuttings, vistas=[(line, half) for line, half in mown(osm) if half > 2]), protocol=5))
