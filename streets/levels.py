"""Heights for every street, railway and footbridge, then a terrain that meets them.

The 30 m surface model has no bridges or cuttings. This step keeps streets near the terrain,
gives each mapped bridge room above whatever passes beneath it, spreads the difference along the
approaches, and finally carves the ground to the at-grade carriageways.
Output: build/streets/levels.pkl (heights per edge point) and build/streets/ground.npy (2 m grid).
"""

import pickle
import sys
from collections import defaultdict
from pathlib import Path

import numba as nb
import numpy as np
import shapely
from scipy import ndimage as nd
from scipy.spatial import cKDTree
from shapely.geometry import LineString

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).parent))
from osm import X0, X1, Z0, Z1  # noqa: E402

STEP, CELL, PAD = 8.0, 2.0, 240
GX0, GZ0 = X0 - PAD, Z0 - PAD
COLS, ROWS = int((X1 - X0 + 2 * PAD) / CELL), int((Z1 - Z0 + 2 * PAD) / CELL)


class Terrain:
    def __init__(self, path):
        self.h = np.load(path)

    def __call__(self, x, z):
        f = np.clip((np.asarray(x, float) + 7800) / 4, 0, self.h.shape[1] - 1.001)
        g = np.clip((np.asarray(z, float) + 7800) / 4, 0, self.h.shape[0] - 1.001)
        i, j = f.astype(int), g.astype(int)
        u, v = f - i, g - j
        h = self.h
        return (h[j, i] * (1 - u) + h[j, i + 1] * u) * (1 - v) + (h[j + 1, i] * (1 - u) + h[j + 1, i + 1] * u) * v


# The top of the Mount Eliza escarpment as OpenStreetMap maps it, from south-west to north-east.
EDGE = (148255802, 148255034)


def sharpen(terrain, osm, net):
    """Put the edge of Kings Park back where it is.

    The 30 m surface model turns the escarpment into a slope 150 m long, with the war memorial and Fraser Avenue
    halfway down it. Carry the level of the park out to the mapped edge, then drop by a rock face and a steep bank
    to the old surface before the first road below.
    """
    cliffs = {i: np.array([(x, z) for _, x, z in nodes]) for i, nodes, _ in osm["cliffs"]}
    line = LineString(np.vstack([cliffs[i] for i in EDGE]))
    inland, step = 105., 4.
    s = np.arange(0, line.length, step)
    p = np.array([line.interpolate(q).coords[0] for q in s])
    smooth = nd.gaussian_filter1d(p, 6, axis=0, mode="nearest")
    t = np.gradient(smooth, axis=0)
    t /= np.linalg.norm(t, axis=1)[:, None]
    low = np.c_[-t[:, 1], t[:, 0]]  # maps draw a cliff with its low side on the right
    top = np.mean([terrain(*(p - low * d).T) for d in np.linspace(inland - 18, inland + 18, 7)], axis=0)
    top = nd.gaussian_filter1d(top, 10, mode="nearest")
    roads = shapely.union_all([LineString(e["p"]) for e in net["edges"] if not e["bridge"] and not e["tunnel"]])
    room = np.full(len(p), 90.)
    for k in range(len(p)):
        hit = roads.intersection(LineString([p[k] + low[k] * 5, p[k] + low[k] * 90]))
        if not hit.is_empty:
            room[k] = hit.distance(shapely.Point(p[k]))
    room = nd.gaussian_filter1d(np.clip(nd.minimum_filter1d(room, 9) - 12, 14, 62), 5, mode="nearest")
    # Every cell takes the station nearest to it.
    pad = 170
    i0, j0 = (np.array([p[:, 0].min(), p[:, 1].min()]) + 7800 - pad).astype(int) // 4
    i1, j1 = (np.array([p[:, 0].max(), p[:, 1].max()]) + 7800 + pad).astype(int) // 4
    x, z = np.meshgrid(np.arange(i0, i1) * 4. - 7800, np.arange(j0, j1) * 4. - 7800)
    dist, k = cKDTree(p).query(np.stack([x, z], -1))
    off = np.stack([x, z], -1) - p[k]
    below = (off * low[k]).sum(-1) > 0
    end = np.where((k == 0) | (k == len(p) - 1), np.abs((off * t[k]).sum(-1)), 0)
    ease = 1 - smoothstep(np.clip(end / 70, 0, 1))
    old = terrain.h[j0:j1, i0:i1].copy()
    u = np.clip(dist / room[k], 0, 1)
    ledge = top[k] - .16 * np.maximum(top[k] - old, 0)
    bank = old + np.maximum(ledge - old, 0) * (1 - u) * (1 - .35 * u) * ease
    plateau = old + (top[k] - old) * (1 - smoothstep(np.clip((dist / inland - .5) / .65, 0, 1))) * ease

    def soft(h, side, width):  # stations change at the bends of the edge: smooth each side by itself
        w = nd.gaussian_filter(side.astype(float), width)
        return old + nd.gaussian_filter((h - old) * side, width) / np.maximum(w, 1e-6)

    terrain.h[j0:j1, i0:i1] = np.where(below, soft(bank, below, 1.2), soft(plateau, ~below, 3.5))
    print("escarpment", round(line.length), "m, top", top.min().round(1), top.max().round(1), "raised by up to", float((terrain.h[j0:j1, i0:i1] - old).max().round(1)))


def smoothstep(t):
    return t * t * (3 - 2 * t)


def narrows(z):
    u = np.clip((z - 189) / 359, 0, 1)
    return 3.8 + 4.6 * 4 * u * (1 - u)


@nb.njit(cache=True)
def relax(y, dem, wd, start, neighbour, up, low, gap, ease, fixed, rounds):
    n = len(y)
    for r in range(rounds):
        for i in range(n):
            if fixed[i]:
                continue
            a, b = start[i], start[i + 1]
            if a == b:
                continue
            m = 0.0
            for k in range(a, b):
                m += y[neighbour[k]]
            m /= b - a
            y[i] += 1.55 * ((wd[i] * dem[i] + m) / (wd[i] + 1) - y[i]) if r % 4 else ((wd[i] * dem[i] + m) / (wd[i] + 1) - y[i])
        for c in range(len(up)):
            short = gap[c] - (y[up[c]] - y[low[c]])
            if short > 0:
                y[up[c]] += short * ease[c]
                y[low[c]] -= short * (1 - ease[c])
    return y


def polyline(p, step=STEP):
    seg = np.hypot(*np.diff(p, axis=0).T)
    out, src = [p[0]], [0]
    for i, d in enumerate(seg):
        k = max(1, int(round(d / step)))
        for q in range(1, k + 1):
            out.append(p[i] + (p[i + 1] - p[i]) * q / k)
            src.append(i + 1 if q == k else -1)
    return np.array(out), src


def solve(net, osm, terrain, river):
    lines = []  # roads, then railways, then footbridges
    for e in net["edges"]:
        lines.append(dict(kind="road", ids=e["ids"], p=e["p"], bridge=e["bridge"], tunnel=e["tunnel"], rank=e["rank"], w=e["w"], cls=e["cls"]))
    for wid, nodes, t in osm["rails"]:
        if t["railway"] not in ("rail", "light_rail", "subway"):
            continue
        lines.append(dict(kind="rail", ids=[n for n, _, _ in nodes], p=np.array([(x, z) for _, x, z in nodes]),
                          bridge=t.get("bridge", "no") != "no", tunnel=t.get("tunnel", "no") != "no", rank=6, w=4.4, cls="rail"))
    for wid, nodes, t in osm["ways"]:
        if t["highway"] in ("footway", "cycleway", "path", "pedestrian", "steps") and t.get("bridge", "no") != "no":
            lines.append(dict(kind="walk", ids=[n for n, _, _ in nodes], p=np.array([(x, z) for _, x, z in nodes]),
                              bridge=True, tunnel=False, rank=1, w=3.0, cls=t["highway"], way=wid))
    index, xy, near = {}, [], defaultdict(set)
    flags = []
    segs, owner = [], []
    for k, l in enumerate(lines):
        pts, src = polyline(l["p"])
        ids = []
        for q, s in zip(pts, src):
            if s >= 0:
                key = l["ids"][s]
                if key not in index:
                    index[key] = len(xy)
                    xy.append(q)
                    flags.append([0, 0, 0])
                ids.append(index[key])
            else:
                ids.append(len(xy))
                xy.append(q)
                flags.append([0, 0, 0])
        for a, b in zip(ids, ids[1:]):
            near[a].add(b)
            near[b].add(a)
            segs.append(LineString([xy[a], xy[b]]))
            owner.append((k, a, b))
        for i in ids:
            f = flags[i]
            f[0] += l["bridge"]
            f[1] += l["tunnel"]
            f[2] += not l["bridge"] and not l["tunnel"]
        l["nodes"], l["q"] = ids, pts
    xy = np.array(xy)
    flags = np.array(flags)
    dem = terrain(xy[:, 0], xy[:, 1])
    y = dem.copy()
    wd = np.full(len(y), .06)
    aloft = (flags[:, 0] > 0) & (flags[:, 2] == 0)
    under = (flags[:, 1] > 0) & (flags[:, 2] == 0)
    wd[aloft] = 0
    wd[under] = .02
    dem[under] -= 8.5
    # Crossings without a shared node.
    tree = shapely.STRtree(segs)
    ia, ib = tree.query(np.array(segs), predicate="crosses")
    up, low, gap, ease = [], [], [], []
    level = {}
    length = [np.hypot(*np.diff(l["p"], axis=0).T).sum() for l in lines]
    for a, b in zip(ia, ib):
        if a >= b:
            continue
        ka, a0, a1 = owner[a]
        kb, b0, b1 = owner[b]
        if ka == kb or {a0, a1} & {b0, b1}:
            continue
        la, lb = lines[ka], lines[kb]

        def score(l, k):
            s = 2 * l["bridge"] - 2 * l["tunnel"]
            if l["bridge"]:
                s += {"walk": .9, "rail": -.2}.get(l["kind"], 0) + min(length[k], 400) / 1000 - .25 * (l["cls"] == "motorway")
            return s
        sa, sb = score(la, ka), score(lb, kb)
        if not (la["bridge"] or lb["bridge"] or la["tunnel"] or lb["tunnel"]):
            if "walk" in (la["kind"], lb["kind"]) or la["rank"] == 0 or lb["rank"] == 0:
                continue
        if abs(sa - sb) < 1e-6:
            continue
        hi, lo = ((a0, a1), (b0, b1)) if sa > sb else ((b0, b1), (a0, a1))
        lh, ll = (la, lb) if sa > sb else (lb, la)
        g = 6.4 if ll["kind"] == "rail" else 6.0
        if ll["tunnel"]:
            g = 7.0
        # A street bridge stays near its own ground level and the road below drops.
        e = .35 if lh["cls"] in ("primary", "secondary", "tertiary", "residential", "unclassified") and ll["cls"].startswith(("motorway", "rail")) else .8
        for i in hi:
            for j in lo:
                up.append(i)
                low.append(j)
                gap.append(g)
                ease.append(e)
    # Let the approaches of a crossing depart from the terrain.
    seeds = set(up) | set(low)
    dist = {i: 0.0 for i in seeds}
    todo = list(seeds)
    while todo:
        nxt = []
        for i in todo:
            for j in near[i]:
                d = dist[i] + np.hypot(*(xy[i] - xy[j]))
                if d < 170 and d < dist.get(j, 1e9) - .01:
                    dist[j] = d
                    nxt.append(j)
        todo = nxt
    for i, d in dist.items():
        if wd[i] > 0:
            wd[i] = .0025 + .05 * (d / 170) ** 2
    fixed = np.zeros(len(y), bool)
    wet = shapely.contains(river, shapely.points(xy))
    for i in np.flatnonzero(wet & ~under):
        x, z = xy[i]
        if -880 < x < -640 and 170 < z < 570:
            y[i], fixed[i] = narrows(z), True
        else:
            dem[i], wd[i] = 4.6, .01
    start = np.zeros(len(y) + 1, np.int64)
    flat = []
    for i in range(len(y)):
        flat += sorted(near[i])
        start[i + 1] = len(flat)
    args = (dem, wd, start, np.array(flat, np.int64), np.array(up, np.int64), np.array(low, np.int64), np.array(gap), np.array(ease), fixed)
    y = relax(y, *args, 2500)
    y[~under] = np.maximum(y[~under], 1.2)
    print(len(y), "height points", len(up) // 4, "crossings; bridge span heights", np.percentile((y - terrain(*xy.T))[aloft], [5, 50, 95]).round(1))
    for l in lines:
        l["y"] = y[l["nodes"]]
    return lines


def carve(lines, terrain, river):
    """Meet the at-grade carriageways and railways, and ease back to the natural surface."""
    xs = GX0 + (np.arange(COLS) + .5) * CELL
    zs = GZ0 + (np.arange(ROWS) + .5) * CELL
    base = terrain(*np.meshgrid(xs, zs)).astype("f4")
    total, weight = np.zeros_like(base), np.zeros_like(base)
    for l in lines:
        if l["kind"] == "walk" or l["bridge"] or l["tunnel"]:
            continue
        q, y = l["q"], l["y"]
        seg = np.hypot(*np.diff(q, axis=0).T)
        s = np.r_[0, np.cumsum(seg)]
        if s[-1] < .1:
            continue
        u = np.arange(0, s[-1] + 1, 1.4)
        px, pz, py = np.interp(u, s, q[:, 0]), np.interp(u, s, q[:, 1]), np.interp(u, s, y)
        t = np.gradient(np.c_[px, pz], axis=0) if len(u) > 1 else np.array([[1., 0]])
        t /= np.maximum(np.linalg.norm(t, axis=1), 1e-6)[:, None]
        reach = l["w"] / 2 + 2.6
        for off in np.arange(-reach, reach + .1, 1.4):
            i = ((px + t[:, 1] * off - GX0) / CELL).astype(int)
            j = ((pz - t[:, 0] * off - GZ0) / CELL).astype(int)
            ok = (i >= 0) & (j >= 0) & (i < COLS) & (j < ROWS)
            w = (1.5 if l["rank"] >= 3 else 1) * np.exp(-(off / reach) ** 2 * 2)
            np.add.at(total, (j[ok], i[ok]), py[ok] * w)
            np.add.at(weight, (j[ok], i[ok]), w)
    on = weight > 0
    road = np.where(on, total / np.maximum(weight, 1e-6), 0)
    dist, near = nd.distance_transform_edt(~on, return_indices=True)
    dist *= CELL
    hr = road[near[0], near[1]]
    delta = nd.gaussian_filter(hr - base, 2.0)
    fall = np.exp(-(dist / (5 + 2.4 * np.abs(delta))) ** 2)
    out = base + delta * fall
    smooth = nd.gaussian_filter(np.where(on, road, out), 1.0)
    out = np.where(dist < 14, smooth, out)
    return out.astype("f4")


if __name__ == "__main__":
    build = Path(sys.argv[1])
    net = pickle.loads((build / "network.pkl").read_bytes())
    osm = pickle.loads((build / "osm.pkl").read_bytes())
    terrain = Terrain(sys.argv[2])
    river = shapely.from_wkb(Path(sys.argv[3]).read_bytes())
    shapely.prepare(river)
    sharpen(terrain, osm, net)
    lines = solve(net, osm, terrain, river)
    ground = carve(lines, terrain, river)
    np.save(build / "ground.npy", ground)
    (build / "levels.pkl").write_bytes(pickle.dumps(lines, protocol=5))
    print("ground", ground.shape, ground.min(), ground.max())
