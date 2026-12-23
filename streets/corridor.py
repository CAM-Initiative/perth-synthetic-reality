"""The strip along the foreshore whose road, paths and verges are modelled by hand in src/motor_*.hpp.

Everything outside it comes from ground.py. Input: the triangle dumps listed below, taken from the
drive scene by build/native, and network.pkl. Output: streets/corridor.json, one list of rings per polygon: the strip, and
the older roads in it.
"""

import json
import pickle
import sys
from collections import defaultdict
from pathlib import Path

import numpy as np
import shapely
import shapely.ops
from scipy import ndimage as nd
from shapely.geometry import LineString, Polygon, box

# The hand-made part of Riverside Drive ends in the middle of the road, a lane's width beside the mapped one. The general
# streets join the two east of Victoria Avenue.
JOIN = Polygon([(899.5, 32), (950.5, 57), (915.5, 129), (864.5, 104)])
# The older roads run across each other where they meet: every one brings its gutters along. Only the junctions between these
# two, along the straight of Riverside Drive, were modelled by hand. All others go to the general streets.
MADE = (300, 1655)
ROOM = 1.0  # of ground beside the kerb of a general street, before the strip begins


def carriageways(net, strip):
    """The carriageways that touch the strip, places every two metres along them, the way to the left there, and the share
    of the width inside the strip."""
    shapely.prepare(strip)
    near = strip.buffer(8)
    for l in net["links"]:
        if l["tunnel"] or l["bridge"] or not l["oneway"] and l["twin"] is not None and l["twin"] < l["id"]:
            continue
        line = LineString(l["p"])
        if not line.intersects(near):
            continue
        s = np.arange(0, l["len"] + .01, 2)
        i = np.clip(np.searchsorted(l["s"], s, side="right") - 1, 0, len(l["s"]) - 2)
        t = np.diff(l["p"], axis=0)
        t /= np.maximum(np.hypot(*t.T), 1e-9)[:, None]
        q, n = l["p"][i] + t[i] * (s - l["s"][i])[:, None], np.stack([t[i, 1], -t[i, 0]], 1)
        o = np.linspace(.2 - l["w"] / 2, l["w"] / 2 - .2, 15)
        across = q[:, None] + n[:, None] * o[None, :, None]
        yield l, line, q, n, shapely.contains_xy(strip, across[..., 0], across[..., 1]).mean(1)


def runs(flags):
    """First and one past the last of each run that holds."""
    f = np.r_[False, flags, False]
    return np.flatnonzero(f[1:] != f[:-1]).reshape(-1, 2)


def tidy(strip, net):
    """End the strip at the kerb where only scraps of a footway follow behind it, and then nothing else of the strip."""
    out, roads = [], []
    for l, line, q, n, inside in carriageways(net, strip):
        roads.append(line.buffer(l["w"] / 2 + .55, cap_style="flat"))
        for side in (1, -1):
            o = l["w"] / 2 + np.arange(.6, 8, .2)
            p = q[:, None] + n[:, None] * (side * o)[None, :, None]
            on = shapely.contains_xy(strip, p[..., 0], p[..., 1])
            deep = np.where(on.all(1), 9, on.argmin(1) * .2)
            ragged = nd.maximum_filter1d(deep, 9) - nd.minimum_filter1d(deep, 9) > .7
            for a, b in runs((inside >= .86) & (deep < 4.6) & (on.sum(1) * .2 < deep + .1) & ragged):
                if b - a > 3:
                    near, far = (q[a:b] + n[a:b] * side * (l["w"] / 2 + d) for d in (.55, 5.4))
                    out.append(Polygon(np.r_[near, far[::-1]]).buffer(0))
    out = shapely.union_all(out).difference(shapely.union_all(roads))
    return strip.difference(out).buffer(-.4, join_style="mitre").buffer(.4, join_style="mitre")


def junctions(net):
    """The carriageways around each place where streets meet or change their width, but for those made by hand: 36 metres of
    each, and as far as it still runs into another one."""
    ends, at = defaultdict(list), {}
    for e in net["edges"]:
        if e["tunnel"] or e["bridge"]:
            continue
        at.update(zip(e["ids"], e["p"]))
        ends[e["ids"][0]].append((e, False))
        ends[e["ids"][-1]].append((e, True))
    out = []
    for n, arms in ends.items():
        if MADE[0] < at[n][0] < MADE[1] or len(arms) == 1 or len(arms) == 2 and abs(arms[0][0]["w"] - arms[1][0]["w"]) < .8:
            continue
        away = [(LineString(e["p"][::-1] if end else e["p"]), e["w"]) for e, end in arms]
        for i, (line, w) in enumerate(away):
            reach = 36
            for other, v in away[:i] + away[i + 1:]:
                while reach < min(160, line.length) and line.interpolate(reach).distance(other) < (w + v) / 2 + 1.2:
                    reach += 4
            out.append(shapely.ops.substring(line, 0, reach).buffer(w / 2 + ROOM, cap_style="flat"))
    return shapely.union_all(out).buffer(3, quad_segs=2).buffer(-3, quad_segs=2)


def long(strip, net, made, least=110):
    """Without the pieces of road that are left between two junctions."""
    roads = shapely.union_all([LineString(l["p"]).buffer(l["w"] / 2 + .3) for l in net["links"] if not l["tunnel"] and not l["bridge"]])
    out = []
    for q in shapely.get_parts(strip.intersection(roads)):
        x, z = q.centroid.coords[0]
        if q.geom_type == "Polygon" and not MADE[0] < x < MADE[1] and q.length / 2 < least:
            out.append(q.buffer(ROOM, join_style="mitre"))
    return strip.difference(shapely.union_all(out).difference(made))


def whole(strip, net, made):
    """Leave no road half inside. Where the edge runs along a carriageway, all of it goes to the general streets, but for
    stretches of 120 metres and more that lie inside entirely."""
    for _ in range(4):
        out = []
        for l, line, _, _, inside in carriageways(net, strip):
            if ((inside > .04) & (inside < .86)).sum() < 12:
                continue
            full = inside >= .86
            keep = np.zeros(len(inside), bool)
            for a, b in runs(full):
                long = (b - a - 1) * 2
                keep[a:b] = full.mean() >= .93 or long >= 250 or long >= 120 and full.mean() >= .6
            for a, b in runs(~keep):
                out.append(shapely.ops.substring(line, max(0, a * 2 - 1), min(line.length, b * 2 - 1)).buffer(l["w"] / 2 + ROOM, cap_style="flat"))
        if not out:
            break
        strip = strip.difference(shapely.union_all(out).difference(made)).buffer(-1.2, join_style="mitre").buffer(1.2, join_style="mitre")
    return strip


if __name__ == "__main__":
    big, road = pickle.loads(Path(sys.argv[1]).read_bytes())
    route = LineString(np.fromfile(sys.argv[2], "f4").reshape(-1, 2))
    net = pickle.loads(Path(sys.argv[3]).read_bytes())
    # The city blocks of The Esplanade and William Street use the general streets.
    city = box(-400, -520, 700, -178)
    big = big.difference(city)
    keep = shapely.union_all([big, road.difference(city).intersection(route.buffer(17))])
    keep = keep.buffer(1.6, join_style="mitre").buffer(-1.6, join_style="mitre")
    # The verges and paths made by hand are always drawn, so they stay. Older roads go where the drive does not come along.
    made = big.difference(JOIN)
    keep = keep.difference(JOIN).difference(junctions(net).difference(made))
    keep = long(whole(keep, net, made), net, made)
    # Verges and medians without a surface of their own belong to the general ground.
    bare = keep.difference(shapely.union_all([big, road]).buffer(.15, join_style="mitre").buffer(-.13, join_style="mitre"))
    keep = keep.difference(shapely.union_all([q for q in shapely.get_parts(bare) if q.area > .4]))
    keep = tidy(keep, net)
    out = [q for q in shapely.get_parts(keep) if q.area > 4 and (q.intersection(big).area > .3 * q.area or q.area > 400 and route.intersection(q).length > 60)]
    out = shapely.set_precision(shapely.union_all(out).simplify(.12), .01)
    older = shapely.set_precision(out.difference(big.buffer(.2)).buffer(-.3).buffer(.3).simplify(.1), .01)
    rows = [[[[[round(x, 2), round(z, 2)] for x, z in r.coords[:-1]] for r in (q.exterior, *[h for h in q.interiors if Polygon(h).area > 6])]
             for q in shapely.get_parts(g) if q.geom_type == "Polygon" and q.area > 1] for g in (out, older)]
    Path(sys.argv[4]).write_text(json.dumps(dict(strip=rows[0], roads=rows[1]), separators=(",", ":")))
    print(*[f"{len(r)} polygons {round(sum(Polygon(q[0], q[1:]).area for q in r))} m2" for r in rows])
