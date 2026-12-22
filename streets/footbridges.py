"""Join every bridge to the ground: raised approaches for streets, and ramps and stairs for footbridges.

levels.py sets the height of streets and carves the terrain, which has no walls. Where a street stands above that
terrain, beside an abutment or a lower street, it becomes a raised piece with walls of its own. Footbridges get the
lowest deck that clears whatever passes beneath, or the level of the road bridge that they run beside, and come down
over the paths and stairs that OpenStreetMap maps at their ends. Where decks split, merge or change width, their edges
are drawn together so that no lane crosses a gap.
Output: more lines in build/streets/levels.pkl. Usage: python streets/footbridges.py build/streets, after levels.py
"""

import heapq
import pickle
import sys
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np
import shapely
from shapely.geometry import LineString, Point

sys.path.insert(0, str(Path(__file__).parent))
from levels import APART, across, length, smoothstep  # noqa: E402
from osm import WALK, X0, X1, Z0, Z1  # noqa: E402

FLUSH = .06            # a path this close to the ground is on it
NEAR, EASE = .3, 12.   # a street this close bends down to the ground, over this many metres
SINK = .08             # and ends this far under it, so that it comes up without an edge
EDGE, CLOSE = .55, 4.  # metres of deck beyond the carriageway, and the widest gap that a split may leave
WIDEST = 6.            # the widest gap between decks side by side that is closed
STEP = 2.5             # metres between the points of a footbridge
SLAB = .1              # the deck of a footbridge stands this far above its line, and paving .125 above a street
CLEAR = {"rail": 6.3, "motorway": 5.7, "motorway_link": 5.7}  # from a street to the deck above it
OVER_ROAD, OVER_PATH = 5.4, 2.9
SLOPE = {"steps": .6, "cycleway": .085}
WALKWAY = .105         # one in nine and a half
STEEP = .2             # anything steeper is a stair
STAIR = .62            # and this is as steep as one gets


class Ground:
    def __init__(self, build):
        from pack_ground import heights
        self.h = heights(build).astype("f4") / 128

    def __call__(self, x, z):
        h = self.h
        f, g = np.clip((np.asarray(x) - X0) / 4, 0, h.shape[1] - 1.01), np.clip((np.asarray(z) - Z0) / 4, 0, h.shape[0] - 1.01)
        i, j = np.floor(f).astype(int), np.floor(g).astype(int)
        u, v = f - i, g - j
        return (h[j, i] * (1 - u) + h[j, i + 1] * u) * (1 - v) + (h[j + 1, i] * (1 - u) + h[j + 1, i + 1] * u) * v


def inside(p, margin=6):
    p = np.asarray(p)
    return (p[:, 0] > X0 + margin) & (p[:, 0] < X1 - margin) & (p[:, 1] > Z0 + margin) & (p[:, 1] < Z1 - margin)


def raised(lines, ground):
    """Stretches of street and railway on the ground that the terrain leaves in the air.

    They start at a bridge, or where a street runs above another, and go on until the terrain is close. Over the last
    metres their surface bends down to it, edge by edge.
    """
    on = [k for k, l in enumerate(lines) if not l["bridge"] and not l["tunnel"] and length(l) >= 1]
    ends = {n for l in lines if l["bridge"] for n in (l["ids"][0], l["ids"][-1])}
    view, arms, todo = {}, defaultdict(list), []
    for k in on:
        l = lines[k]
        l.pop("raised", None)
        u = np.linspace(0, length(l), max(2, int(np.ceil(length(l) / 2)) + 1))
        x, z, y, _ = across(l, u, l["w"] / 2, l["w"] / 4)
        gap = (y - ground(x, z)).max(0)
        gap[~inside(np.c_[x[len(x) // 2], z[len(z) // 2]])] = 0
        view[k] = dict(u=u, gap=gap, high=gap >= NEAR, use=np.zeros(len(u), bool))
        arms[l["ids"][0]].append((k, 0))
        arms[l["ids"][-1]].append((k, len(u) - 1))
        for i in (0, len(u) - 1):
            if l["ids"][0 if i == 0 else -1] in ends and gap[i] > .03:
                view[k]["high"][i] = True
                todo.append((k, i))
        todo += [(k, int(i)) for i in np.flatnonzero(gap > APART)]
    while todo:
        k, i = todo.pop()
        v = view[k]
        if v["use"][i] or not v["high"][i]:
            continue
        a = b = i
        while a and v["high"][a - 1]:
            a -= 1
        while b + 1 < len(v["u"]) and v["high"][b + 1]:
            b += 1
        v["use"][a:b + 1] = True
        for end, node in ((a == 0, lines[k]["ids"][0]), (b == len(v["u"]) - 1, lines[k]["ids"][-1])):
            if end:
                todo += [q for q in arms[node] if q[0] != k and lines[q[0]]["kind"] == lines[k]["kind"]]
    out, metres = [], 0
    for k in on:
        l, v = lines[k], view[k]
        u, i = v["u"], 0
        while i < len(u):
            if not v["use"][i]:
                i += 1
                continue
            j = i
            while j + 1 < len(u) and v["use"][j + 1]:
                j += 1
            # An end that meets a bridge or another raised piece stays level. The others come down to the ground.
            free = []
            for at, node, step in ((i, l["ids"][0], -1), (j, l["ids"][-1], 1)):
                if at == (0 if step < 0 else len(u) - 1) and (node in ends or any(q[0] != k and view[q[0]]["use"][q[1]] for q in arms[node])):
                    free.append(False)
                    continue
                free.append(True)
                while (at > 0 if step < 0 else at < len(u) - 1) and abs(u[at] - u[i if step < 0 else j]) < EASE - 1:
                    at += step
                if step < 0:
                    i0 = at
                else:
                    j0 = at
            a, b = (i0 if free[0] else i), (j0 if free[1] else j)
            if b == a:
                a, b = max(0, a - 1), min(len(u) - 1, b + 1)
            p = u[a:b + 1]
            x, z, y, _ = across(l, p, l["w"] / 2 + EDGE, l["w"] / 2 + EDGE)
            floor = ground(x, z)
            down = np.zeros(len(p))
            for is_free, d in ((free[0], p - p[0]), (free[1], p[-1] - p)):
                if is_free:
                    down = np.maximum(down, 1 - smoothstep(np.clip(d / min(EASE, max(2., p[-1] - p[0])), 0, 1)))
            y = y + (floor - y) * down - SINK * down ** 2
            out.append(dict(kind=l["kind"], ids=[], q=np.c_[x[1], z[1]], y=y[1].copy(), tilt=np.c_[y[2] - y[1], y[0] - y[1]], w=l["w"], bridge=True,
                            tunnel=False, rank=l["rank"], cls=l["cls"], approach=True))
            l.setdefault("raised", []).append((float(p[0]), float(p[-1])))
            metres += p[-1] - p[0]
            i = j + 1
    print(len(out), "raised approaches,", round(metres), "m")
    return out


class Walkways:
    def __init__(self, osm, lines, ground):
        self.ground, self.lines = ground, lines
        self.xy, self.key, self.ways = [], {}, []
        self.near = defaultdict(list)  # node: (node, metres, slope)
        ways = [(w, n, t) for w, n, t in osm["ways"] if t["highway"] in WALK and t["highway"] != "corridor" and t.get("indoor") != "yes" and t.get("tunnel", "no") == "no"]
        ways = [(w, n, t) for w, n, t in ways if inside([(x, z) for _, x, z in n]).all()]
        over = [w for w in ways if w[2].get("bridge", "no") != "no"]
        # Paths that meet a footbridge, and the ones after them while the ramp may still be in the air.
        reach = {n[0]: 0. for _, nodes, _ in over for n in nodes}
        rest, use = [w for w in ways if w[2].get("bridge", "no") == "no"], []
        for _ in range(5):
            grown = False
            for w in rest[:]:
                if w[2].get("level", "0") not in ("0", "0;1", "-1;0", "0;0.5"):
                    continue
                touch = [reach[n[0]] for n in w[1] if n[0] in reach]
                if touch and min(touch) < 70:
                    rest.remove(w)
                    use.append(w)
                    grown = True
                    at = dict((n[0], (n[1], n[2])) for n in w[1])
                    for i, a in at.items():
                        reach[i] = min([reach.get(i, 1e9)] + [reach[j] + np.hypot(a[0] - b[0], a[1] - b[1]) for j, b in at.items() if j in reach])
            if not grown:
                break
        for w, nodes, t in over + use:
            self.add(w, nodes, t)
        self.p = np.array(self.xy)
        self.land = ground(self.p[:, 0], self.p[:, 1])
        n = len(self.p)
        self.need, self.cap = np.full(n, -np.inf), np.full(n, np.inf)
        self.roads = [(k, l) for k, l in enumerate(lines) if not l.get("approach")]
        self.tree = shapely.STRtree([LineString(l["q"]) for _, l in self.roads])

    def node(self, key, p):
        if key not in self.key:
            self.key[key] = len(self.xy)
            self.xy.append(p)
        return self.key[key]

    def add(self, wid, nodes, t):
        slope = SLOPE.get(t["highway"], WALKWAY)
        ids = [self.node(nodes[0][0], nodes[0][1:])]
        for (a, ax, az), (b, bx, bz) in zip(nodes, nodes[1:]):
            d = np.hypot(bx - ax, bz - az)
            n = max(1, int(round(d / STEP)))
            for q in range(1, n + 1):
                f = q / n
                ids.append(self.node(b, (bx, bz)) if q == n else self.node((wid, a, b, q), (ax + (bx - ax) * f, az + (bz - az) * f)))
                if ids[-1] != ids[-2]:
                    self.near[ids[-2]].append((ids[-1], d / n, slope))
                    self.near[ids[-1]].append((ids[-2], d / n, slope))
        self.ways.append(dict(id=wid, ids=ids, over=t.get("bridge", "no") != "no", cls=t["highway"], level=t.get("level"), line=LineString([(x, z) for _, x, z in nodes])))

    def level_crossings(self):
        """Paths that share a point with a raised street or a road bridge cross it on its surface."""
        self.on = np.zeros(len(self.p), bool)
        for l in self.lines:
            if not l["bridge"] or l["kind"] != "road":
                continue
            q = np.asarray(l["q"])
            line = LineString(q)
            s = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]
            box = line.buffer(l["w"] / 2 + EDGE)
            for w in self.ways:
                if not w["line"].intersects(box):
                    continue
                ids = np.asarray(w["ids"])
                d = shapely.distance(line, shapely.points(self.p[ids]))
                for k in np.flatnonzero(d < .05):
                    a = b = k
                    while a and d[a - 1] < l["w"] / 2 + .4:
                        a -= 1
                    while b + 1 < len(ids) and d[b + 1] < l["w"] / 2 + .4:
                        b += 1
                    i = ids[a:b + 1]
                    h = np.interp(shapely.line_locate_point(line, shapely.points(self.p[i])), s, l["y"])
                    self.on[i], self.need[i], self.cap[i] = True, h, h

    def crossings(self):
        """How high each footbridge must be, from the streets and railways under or beside it."""
        odd = []
        for w in self.ways:
            if not w["over"]:
                continue
            ids, p = w["ids"], self.p[w["ids"]]
            box = w["line"].buffer(16)
            close = [self.roads[i] for i in self.tree.query(box, predicate="intersects")]
            beside = np.full(len(ids), np.nan)
            for _, l in close:
                if l["tunnel"]:
                    continue
                q, y = np.asarray(l["q"]), np.asarray(l["y"])
                line = LineString(q)
                s = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]
                at = shapely.line_locate_point(line, shapely.points(p))
                d = shapely.distance(line, shapely.points(p))
                level = np.interp(at, s, y)
                if l["bridge"] and l["kind"] == "road":
                    # Beside a road bridge, on its level: a footpath of that bridge.
                    ahead = shapely.line_interpolate_point(line, np.minimum(at + 1, s[-1]))
                    back = shapely.line_interpolate_point(line, np.maximum(at - 1, 0))
                    r = shapely.get_coordinates(ahead) - shapely.get_coordinates(back)
                    t = np.gradient(p, axis=0)
                    along = np.abs((r * t).sum(1)) / np.maximum(np.hypot(*r.T) * np.hypot(*t.T), 1e-6)
                    near = (d < l["w"] / 2 + 6) & (along > .94) & (at > .5) & (at < s[-1] - .5)
                    if near.sum() * STEP > .4 * min(w["line"].length, 60):
                        beside = np.where(near & ~(beside > level + .1), level, beside)
                        continue
                hit = w["line"].intersection(line)
                for c in shapely.get_parts(hit) if not hit.is_empty else []:
                    c = c.representative_point()
                    if d.min() < .01 and min(c.distance(Point(*p[k])) for k in np.flatnonzero(d < .01)) < 1 and l["kind"] == "road":
                        continue  # the path joins the street here
                    k = int(np.argmin(np.hypot(*(p - (c.x, c.y)).T)))
                    t, r = p[min(k + 1, len(p) - 1)] - p[max(k - 1, 0)], line.interpolate(min(line.project(c) + 1, s[-1])).coords[0] - np.array(line.interpolate(max(line.project(c) - 1, 0)).coords[0])
                    sine = abs(t[0] * r[1] - t[1] * r[0]) / max(np.hypot(*t) * np.hypot(*r), 1e-6)
                    far = min(16., (l["w"] / 2 + .9) / max(sine, .25))
                    y0 = float(np.interp(line.project(c), s, y))
                    room = CLEAR.get(l["kind"] if l["kind"] == "rail" else l["cls"], OVER_ROAD)
                    if l["bridge"]:
                        odd.append((w["id"], l["cls"], round(c.x), round(c.y), round(y0 - float(self.ground(c.x, c.y)), 1)))
                        if y0 - float(self.ground(c.x, c.y)) > 3.4:
                            continue  # the path runs under this deck
                    on = np.hypot(*(p - (c.x, c.y)).T) < far
                    on[k] = True
                    for i in np.asarray(ids)[on]:
                        self.need[i] = max(self.need[i], y0 + room)
            for i, h in zip(ids, beside):
                if not np.isnan(h):
                    self.need[i] = self.cap[i] = h + SLAB * .5
        if odd:
            print("footbridges that meet a road bridge:", odd)

    def settle(self):
        """The lowest profile that meets every need and falls no faster than each path allows."""
        y = np.maximum(self.need, self.land)
        y = np.where(np.isfinite(self.cap), self.cap, y)
        heap = [(-y[i], i) for i in np.flatnonzero(np.isfinite(self.need))]
        heapq.heapify(heap)
        while heap:
            h, i = heapq.heappop(heap)
            if -h < y[i] - 1e-6:
                continue
            for j, d, slope in self.near[i]:
                v = -h - d * slope
                if v > y[j] + 1e-6 and not np.isfinite(self.cap[j]):
                    y[j] = v
                    heapq.heappush(heap, (-v, j))
        return y

    def landings(self):
        """The highest each path on the ground can be if it has to be down at the next street, or where it stops."""
        streets = [l for l in self.lines if l["kind"] == "road" and not l["bridge"] and not l["tunnel"]]
        tree = shapely.STRtree([LineString(l["q"]).buffer(l["w"] / 2, cap_style="flat") for l in streets])
        path = {i for w in self.ways if not w["over"] for i in w["ids"]}
        deck = {i for w in self.ways if w["over"] for i in w["ids"]}
        most = np.full(len(self.p), np.inf)
        for i in path - deck:
            stops = len({j for j, _, _ in self.near[i]}) < 2
            crosses = len(tree.query(Point(*self.p[i]), predicate="within")) > 0
            if stops or crosses:
                most[i] = self.land[i]
            if crosses:  # a stair or ramp ends at the kerb, not in the lane
                for j, _, _ in self.near[i]:
                    if j not in deck and len(tree.query(Point(*self.p[j]), predicate="dwithin", distance=1.6)):
                        most[j] = self.land[j]
        heap = [(most[i], i) for i in np.flatnonzero(np.isfinite(most))]
        heapq.heapify(heap)
        while heap:
            h, i = heapq.heappop(heap)
            if h > most[i] + 1e-6:
                continue
            for j, d, _ in self.near[i]:
                v = h + d * STAIR
                if v < most[j] - 1e-6 and j not in deck:
                    most[j] = v
                    heapq.heappush(heap, (v, j))
        return np.maximum(most, self.land)

    def solve(self):
        self.crossings()
        self.level_crossings()
        joined = set()  # nodes that a path on the ground, or a street, reaches
        for w in self.ways:
            if not w["over"]:
                joined |= {w["ids"][0], w["ids"][-1], *w["ids"]}
        # A link between two buildings, or between upper floors, stays level.
        group = {}

        def find(i):
            while group.setdefault(i, i) != i:
                group[i] = group[group[i]]
                i = group[i]
            return i
        for w in self.ways:
            if w["over"]:
                for a, b in zip(w["ids"], w["ids"][1:]):
                    group[find(a)] = find(b)
        landed = {find(i) for i in list(group) if i in joined}
        for w in self.ways:
            if w["over"] and find(w["ids"][0]) not in landed:
                for i in w["ids"]:
                    self.near[i] = [(j, d, .004) for j, d, _ in self.near[i]]
        self.level = {w["id"] for w in self.ways if w["over"] and find(w["ids"][0]) not in landed}
        y = self.settle()
        for _ in range(3):
            # Footbridges that cross each other, or themselves on a spiral ramp.
            over = [w for w in self.ways if w["over"]]
            for a, b in ((a, b) for m, a in enumerate(over) for b in over[m:]):
                if not a["line"].intersects(b["line"]) or a is b and a["line"].is_simple:
                    continue
                for i0, i1 in zip(a["ids"], a["ids"][1:]):
                    for j0, j1 in zip(b["ids"], b["ids"][1:]):
                        if {i0, i1} & {j0, j1}:
                            continue
                        if not LineString(self.p[[i0, i1]]).crosses(LineString(self.p[[j0, j1]])):
                            continue
                        ya, yb = max(y[i0], y[i1]), max(y[j0], y[j1])
                        hi, lo = ((i0, i1), yb) if ya >= yb else ((j0, j1), ya)
                        for i in hi:
                            self.need[i] = max(self.need[i], lo + OVER_PATH)
            # A deck is as straight as it can be between its ends and whatever it clears.
            for w in over:
                ids = np.asarray(w["ids"])
                if not 6 < w["line"].length < 170 or np.isfinite(self.cap[ids]).mean() > .3:
                    continue
                s = np.r_[0, np.cumsum(np.hypot(*np.diff(self.p[ids], axis=0).T))]
                hull = []
                for k in range(len(ids)):
                    h = max(y[ids[k]], self.land[ids[k]])
                    while len(hull) > 1 and (hull[-1][1] - hull[-2][1]) * (s[k] - hull[-2][0]) <= (h - hull[-2][1]) * (hull[-1][0] - hull[-2][0]):
                        hull.pop()
                    hull.append((s[k], h))
                top = np.interp(s, *np.array(hull).T)
                self.need[ids] = np.maximum(self.need[ids], top)
            y = self.settle()
        self.y = np.where(self.on, y, np.minimum(y, self.landings()))
        return self.y

    def streets(self):
        """True for each point where a street, on the ground or raised, is the floor."""
        on = self.on.copy()
        for l in self.lines:
            if l["kind"] != "road" or l["tunnel"]:
                continue
            q = np.asarray(l["q"])
            line = LineString(q)
            i = np.asarray(self.points.query(line, predicate="dwithin", distance=l["w"] / 2 + .4))
            if len(i):
                s = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]
                at = shapely.line_locate_point(line, shapely.points(self.p[i]))
                on[i] |= np.abs(self.y[i] - np.interp(at, s, l["y"])) < .5
        return on

    def pieces(self):
        """Cut the ways into decks, ramps and stairs, leaving out what lies on the ground."""
        out, count = [], Counter()
        self.points = shapely.STRtree(shapely.points(self.p))
        street = self.streets()
        for w in self.ways:
            ids = np.asarray(w["ids"])
            p, y = self.p[ids], self.y[ids]
            up = y - self.land[ids]
            if up.max() < .3:
                continue
            s = np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]
            slope = np.abs(np.diff(y)) / np.maximum(np.diff(s), .01)
            on = street[ids]
            kind = np.where((up[1:] < FLUSH) & (up[:-1] < FLUSH) | on[1:] & on[:-1], 0, np.where(slope > STEEP, 2, 1))
            i = 0
            while i < len(kind):
                j = i
                while j + 1 < len(kind) and kind[j + 1] == kind[i]:
                    j += 1
                if kind[i]:
                    name = "stairs" if kind[i] == 2 else "walk"
                    out.append(dict(kind=name, ids=[], q=p[i:j + 2].copy(), y=y[i:j + 2].copy(), w=2.4 if w["cls"] == "steps" else 3.0, bridge=True,
                                    tunnel=False, rank=1, cls=w["cls"], way=int(w["id"]), approach=not w["over"]))
                    count[name + ("" if w["over"] else " to it")] += s[j + 1] - s[i]
                i = j + 1
        print("footbridges, metres:", {k: round(v) for k, v in count.items()})
        return out


def resample(l, step):
    q, y = np.asarray(l["q"], float), np.asarray(l["y"], float)
    s = np.r_[0, np.cumsum(np.hypot(*np.diff(q, axis=0).T))]
    keep = np.r_[True, np.diff(s) > .01]
    s, q, y = s[keep], q[keep], y[keep]
    u = np.unique(np.r_[s, np.arange(0, s[-1], step)].round(3))
    u = u[np.r_[True, np.diff(u) > .4]]
    u[-1] = s[-1]
    tilt = l["tilt"] if "tilt" in l else np.outer(l.get("lean", np.zeros(len(keep))), [1, -1]) * (l["w"] / 2 + EDGE)
    l["tilt"] = np.c_[np.interp(u, s, tilt[keep, 0]), np.interp(u, s, tilt[keep, 1])]
    if "lean" in l:
        l["lean"] = np.interp(u, s, np.asarray(l["lean"])[keep])
    l["q"], l["y"] = np.c_[np.interp(u, s, q[:, 0]), np.interp(u, s, q[:, 1])], np.interp(u, s, y)
    return u




def lengthen(l, back, by, level):
    """Carry one end of a deck on in its own direction, to a level."""
    d = l["q"][-1] - l["q"][-2] if back else l["q"][0] - l["q"][1]
    p = (l["q"][-1 if back else 0] + d / max(np.hypot(*d), 1e-6) * by)[None]
    for name, v in (("q", p), ("y", [level]), ("half", l["half"][-1 if back else 0][None]), ("met", l["met"][-1 if back else 0][None]), ("tilt", l["tilt"][-1 if back else 0][None])):
        l[name] = np.concatenate([l[name], v] if back else [v, l[name]])
    if "lean" in l:
        l["lean"] = np.pad(l["lean"], (0, 1) if back else (1, 0), mode="edge")


def edges(lines):
    """Half widths of every road deck, left and right at each point, and which edges run into another deck."""
    decks = [l for l in lines if l["bridge"] and l["kind"] == "road"]
    joints = defaultdict(list)
    for l in decks:
        l["raw"] = {k: l[k] for k in ("q", "y", "lean") if k in l}  # so that this step can run again
        l["s"] = resample(l, 4)
        l["half"] = np.full((len(l["q"]), 2), l["w"] / 2 + EDGE)
        l["met"] = np.zeros((len(l["q"]), 2), bool)
        l["line"] = LineString(l["q"])
        joints[tuple(np.round(l["q"][0], 0))].append((l, False))
        joints[tuple(np.round(l["q"][-1], 0))].append((l, True))
    count, longer = Counter(), []
    for at, arms in joints.items():
        if len(arms) < 2:
            continue
        # Each arm as seen from the joint: distances, points and half widths run outwards.
        out = []
        for l, back in arms:
            q = l["q"][::-1] if back else l["q"]
            s = l["s"][-1] - l["s"][::-1] if back else l["s"]
            k = int(np.searchsorted(s, min(14, s[-1])))
            d = q[max(1, k)] - q[0]
            out.append(dict(l=l, back=back, q=q, s=s, d=d / max(np.hypot(*d), 1e-6), base=l["w"] / 2 + EDGE))
        wide = max(out, key=lambda a: a["base"])
        full = wide["base"]

        def side(a, which):
            """View of an arm's half widths (and joined flags) on its left (0) or right (1), outwards."""
            k = which ^ 1 if a["back"] else which
            step = -1 if a["back"] else 1
            return a["l"]["half"][::step, k], a["l"]["met"][::step, k]

        for sign in (1, -1):
            group = [a for a in out if (a["d"] @ wide["d"]) * sign > .5]
            if not group:
                continue
            axis = wide["d"] * sign
            left = np.array([axis[1], -axis[0]])
            group.sort(key=lambda a: -(a["d"] @ left))
            for a, which in ((group[0], 0), (group[-1], 1)):
                extra = full - a["base"]
                if extra > .15:
                    h, _ = side(a, which)
                    h[:] = np.maximum(h, a["base"] + extra * np.clip(1 - a["s"] / np.clip(extra * 7, 12, 45), 0, 1))
                    count["tapers"] += 1
            for a, b in zip(group, group[1:]):
                for me, other, which in ((a, b, 1), (b, a, 0)):
                    d = shapely.distance(other["l"]["line"], shapely.points(me["q"]))
                    gap = d - me["base"] - other["base"]
                    end = int(np.argmax(gap > CLOSE)) if (gap > CLOSE).any() else len(gap)
                    h, met = side(me, which)
                    h[:end] = np.maximum(h[:end], d[:end] / 2 + .15)
                    met[:max(0, end)] = True
                count["splits"] += 1
        # Streets that turn off the bridge: a flare on both sides for the corners.
        for a in out:
            if abs(a["d"] @ wide["d"]) <= .5:
                u = np.clip(1 - (a["s"] - full) / 7, 0, 1) * (a["s"] < full + 7)
                for which in (0, 1):
                    h, _ = side(a, which)
                    h[:] = np.maximum(h, a["base"] + 6 * u ** 2)
                count["corners"] += 1
        # Square ends leave a wedge open on the outside of a bend: overlap them.
        for a in out:
            turns = sorted(((np.arccos(np.clip(-(a["d"] @ b["d"]), -1, 1)), k) for k, b in enumerate(out) if b is not a), key=lambda t: t[0])
            on = [t for t in turns if t[0] < .7] or [t for t in turns if t[0] < 1.8][:1]
            if on:
                by, b = min(full, .25 + full * np.tan(on[-1][0] / 2)), out[on[-1][1]]
                y = b["l"]["y"][::-1] if b["back"] else b["l"]["y"]
                longer.append((a["l"], a["back"], by, float(np.interp(by, b["s"], y))))
    for l, *end in longer:
        lengthen(l, *end)
    for l in decks:
        l["tilt"] = l["tilt"] * l["half"] / (l["w"] / 2 + EDGE)
    beside(decks, count)
    for l in decks:
        del l["s"], l["line"]
    print("deck edges:", dict(count))


def beside(decks, count):
    """Close the narrow gaps between decks that run side by side at about one level, such as an island in a junction
    on a bridge. Both edges move to the middle of the gap, and to the height half way between the two."""
    tree = shapely.STRtree([l["line"] for l in decks])
    for m, l in enumerate(decks):
        q, y = l["q"], l["y"]
        t = np.gradient(q, axis=0)
        t /= np.maximum(np.hypot(*t.T), 1e-6)[:, None]
        for n in tree.query(l["line"], predicate="dwithin", distance=l["w"] / 2 + 16):
            o = decks[n]
            if n == m:
                continue
            at = shapely.line_locate_point(o["line"], shapely.points(q))
            d = shapely.distance(o["line"], shapely.points(q))
            gap = d - (l["w"] + o["w"]) / 2 - 2 * EDGE
            s = np.r_[0, np.cumsum(np.hypot(*np.diff(o["q"], axis=0).T))]
            level = np.interp(at, s, o["y"])
            off = shapely.get_coordinates(shapely.line_interpolate_point(o["line"], at)) - q
            across = t[:, 1] * off[:, 0] - t[:, 0] * off[:, 1]  # positive to the left
            good = (at > .3) & (at < s[-1] - .3) & (gap > -1) & (gap < WIDEST) & (np.abs(level - y) < 1.2) & (np.abs(across) > .8 * d)
            for k, side in ((0, across > 0), (1, across < 0)):
                i = np.flatnonzero(good & side)
                if not len(i):
                    continue
                # Decks on one level overlap, so that no wedge stays open where both of them bend.
                wide = d[i] * l["w"] / (l["w"] + o["w"]) + np.where(np.abs(level[i] - y[i]) < .7, 1.4, .1)
                l["half"][i, k] = np.maximum(l["w"] / 2 + .1, wide)
                l["tilt"][i, k] = (level[i] - y[i]) * wide / np.maximum(d[i], .1)
                l["met"][i, k] = True
                count["side by side"] += len(i)


def main(build):
    lines = [l for l in pickle.loads((build / "levels.pkl").read_bytes()) if l["kind"] in ("road", "rail") and not l.get("approach")]
    for l in lines:
        l.update(l.pop("raw", {}))
        for name in ("tilt", "half", "met"):
            l.pop(name, None)
    osm = pickle.loads((build / "osm.pkl").read_bytes())
    ground = Ground(build)
    more = raised(lines, ground)
    walks = Walkways(osm, lines + more, ground)
    walks.solve()
    decks = walks.pieces()
    edges(lines + more)
    (build / "levels.pkl").write_bytes(pickle.dumps(lines + more + decks, protocol=5))
    return walks, decks


if __name__ == "__main__":
    main(Path(sys.argv[1]))
