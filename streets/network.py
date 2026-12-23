"""Build the drivable lane network: links, junctions, turn paths, crossings and signals.

Input: build/streets/osm.pkl (osm.py), portable/roads.json and geo/road-widths.json for surveyed widths,
geo/height.npy for terrain. Output: build/streets/network.pkl, shared by the ground, transit and export steps.

A link is one direction of one street between two junctions. Lane 0 is beside the kerb (left-hand
traffic). Junctions that OpenStreetMap maps as several nodes, for example where two divided roads
cross, become one junction. A connector is the path of one lane through a junction.
"""

import json
import math
import pickle
import sys
from collections import Counter, defaultdict
from pathlib import Path

import numpy as np
import shapely
from scipy.ndimage import gaussian_filter1d
from shapely.geometry import LineString, Point

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(Path(__file__).parent))
from osm import X0, X1, Z0, Z1  # noqa: E402

RANK = {"motorway": 7, "trunk": 6, "primary": 5, "secondary": 4, "tertiary": 3, "unclassified": 2,
        "residential": 2, "living_street": 1, "motorway_link": 6, "trunk_link": 5, "primary_link": 4,
        "secondary_link": 3, "tertiary_link": 2, "service": 0, "busway": 0}
LANES = {"motorway": 3, "trunk": 2, "primary": 2, "motorway_link": 1, "trunk_link": 1}
LIMIT = {"motorway": 80, "motorway_link": 70, "trunk": 60, "trunk_link": 60, "primary": 60, "primary_link": 50,
         "secondary": 60, "secondary_link": 50, "tertiary": 50, "tertiary_link": 50, "unclassified": 50,
         "residential": 50, "living_street": 20, "service": 20, "busway": 30}
LANE_W = 3.25
# Streets of the central 40 km/h area, and of Kings Park.
CORE = shapely.Polygon([(-560, -560), (-300, -900), (80, -1290), (700, -900), (980, -420), (420, -160), (-60, -230)])
PARK = shapely.Polygon([(-3000, -700), (-1050, -330), (-880, 60), (-1000, 700), (-2100, 1500), (-3000, 1000)])


def number(value, default=0):
    try:
        return int(float(str(value).split(";")[0]))
    except (TypeError, ValueError):
        return default


def heading(p, q):
    return math.atan2(q[0] - p[0], q[1] - p[1])  # 0 faces +z, as in portable/drive.js


def turn(a, b):
    """Signed change of heading from a to b in (-pi, pi]. Positive is left in this grid."""
    return (b - a + math.pi) % (2 * math.pi) - math.pi


# The hand-made part of Riverside Drive (src/drive.hpp) runs dead straight. Near Victoria Avenue it lies up to a lane's width beside
# the mapped road, and it has two lanes each way where the map has a third for turning. Start and end of a stretch, its lanes and
# width, and how far left of the map the middle of the drawn road is after so many metres.
DRAWN = [((941, 103), (867, 67), 2, 7.6, [(0, 0), (14, 0), (40, -.25), (66, -.35), (72, -.05), (78, .3), (82, .45)]),
         ((866, 55), (1673, 377), 2, 7.6, [(0, -1.3), (10, -1.15), (17, -.75), (40, -.2), (62, 0)]),
         ((804, 29), (857, 51), 2, 7.6, [(0, -.6), (57, -.7)])]


class Network:
    def __init__(self, osm):
        self.osm = osm
        self.links, self.junctions, self.connectors, self.crossings = [], [], [], []

    # -- streets -----------------------------------------------------------------------------
    def edges(self):
        """Split the ways at shared nodes. Returns undirected edges with their tags."""
        use, xy = Counter(), {}
        ways = []
        for wid, nodes, t in self.osm["ways"]:
            h = t["highway"]
            if h not in RANK or t.get("area") == "yes":
                continue
            if h == "service" and (t.get("service") or t.get("parking")):
                continue
            ways.append((wid, nodes, t))
            for n, x, z in nodes:
                use[n] += 1
                xy[n] = (x, z)
            use[nodes[0][0]] += 1
            use[nodes[-1][0]] += 1
        out = []
        for wid, nodes, t in ways:
            start = 0
            for i in range(1, len(nodes)):
                if use[nodes[i][0]] > 1 or i == len(nodes) - 1:
                    ids = [n for n, _, _ in nodes[start:i + 1]]
                    p = np.array([(x, z) for _, x, z in nodes[start:i + 1]])
                    if np.hypot(*np.diff(p, axis=0).T).sum() > 0.05:
                        out.append(dict(way=wid, ids=ids, p=p, t=t))
                    start = i
        return out, xy

    def measure(self, edges):
        """Lane counts from tags, widths from the City of Perth kerb survey where one exists."""
        graph = json.loads((ROOT / "portable/roads.json").read_text())["edges"]
        survey = json.loads((ROOT / "geo/road-widths.json").read_text())["widths"]
        lines = [LineString(e["p"]) for e in graph]
        tree = shapely.STRtree(lines)
        for e in edges:
            t = e["t"]
            h = t["highway"]
            line = LineString(e["p"])
            mid = line.interpolate(.5, normalized=True)
            oneway = t.get("oneway") in ("yes", "1", "true", "-1") or h in ("motorway", "motorway_link")
            if t.get("oneway") == "-1":
                e["p"], e["ids"] = e["p"][::-1], e["ids"][::-1]
            lanes = number(t.get("lanes"))
            wide, surveyed = None, False
            near = tree.query(mid, predicate="dwithin", distance=1.6)
            if len(near):
                a = e["p"][-1] - e["p"][0]
                best = None
                for k in near:
                    q = np.array(graph[k]["p"])
                    b = q[-1] - q[0]
                    c = abs(a @ b) / (np.linalg.norm(a) * np.linalg.norm(b) + 1e-6)
                    if c > .9 and (best is None or lines[k].distance(mid) < best[0]):
                        best = (lines[k].distance(mid), k)
                if best:
                    wide = graph[best[1]]["w"]
                    if str(best[1]) in survey:
                        wide, surveyed = survey[str(best[1])], True
            if oneway:
                fwd, bwd = lanes or LANES.get(h, 1), 0
                if not lanes and wide and wide >= 9.5:
                    fwd = 3
                elif not lanes and wide and wide >= 6.5 and h not in ("service", "motorway_link"):
                    fwd = max(fwd, 2)
            else:
                lanes = lanes or (4 if wide and wide >= 13.5 else 2)
                bwd = max(1, lanes // 2)
                fwd = max(1, lanes - bwd)
            total = fwd + bwd
            need = total * (3.5 if h.startswith("motorway") else 3.1 if total > 1 else 3.4) + (1.2 if h.startswith("motorway") else 0.3)
            if h in ("residential", "unclassified", "tertiary") and not surveyed:
                need = max(need, 7.0 if total > 1 else 4.4)  # room for kerbside parking
            if h == "service":
                need = 3.6 * total if total > 1 else 4.0
            w = wide if surveyed and wide >= total * 2.75 else need
            e.update(oneway=oneway, fwd=fwd, bwd=bwd, w=float(min(w, total * 3.7 + 7.5)), surveyed=surveyed,
                     cls=h, rank=RANK[h], name=t.get("name", ""), bridge=t.get("bridge", "no") != "no",
                     tunnel=t.get("tunnel", "no") not in ("no", ""), limit=LIMIT[h],
                     buses=h == "busway" or t.get("access") == "no")  # stations and ramps for buses only
            if h not in ("motorway", "motorway_link", "trunk") and CORE.contains(mid):
                e["limit"] = min(40, e["limit"])
            if PARK.contains(mid) and h not in ("motorway", "motorway_link", "trunk", "primary", "secondary"):
                e["limit"] = min(40, e["limit"])
            if h == "motorway" and mid.y > 700:
                e["limit"] = 100

    def ease(self, edges, near=45., far=85., soft=15.):
        """Lay the freeway through its tunnel in long curves. The map has corners of up to 14 degrees there, which
        nobody could drive round at 80 km/h."""
        def size(p):
            return np.r_[0, np.cumsum(np.hypot(*np.diff(p, axis=0).T))]

        def follow(end, pool, back, most):
            """The widest way on from an edge, or back from it, for `most` metres."""
            out = []
            while sum(size(o["p"])[-1] for o in out) < most:
                node = (out[-1] if out else end)["ids"][0 if back else -1]
                on = [o for o in pool if o["ids"][-1 if back else 0] == node]
                if not on:
                    break
                out.append(max(on, key=lambda o: (o["fwd"], o["cls"] == "motorway")))
            return out

        tube = [e for e in edges if e["tunnel"] and e["cls"].startswith("motorway")]
        roads = [e for e in edges if e["cls"].startswith("motorway") and not e["tunnel"]]
        starts = [e for e in tube if any(o["ids"][-1] == e["ids"][0] for o in roads)]
        for e in starts:
            if any(o is not e and o["ids"][-1] == e["ids"][-1] and (o["fwd"], o["cls"] == "motorway") > (e["fwd"], e["cls"] == "motorway") for o in starts):
                continue  # a slip road
            inside = [e, *follow(e, tube, False, 1e9)]
            before, after = follow(e, roads, True, far)[::-1], follow(inside[-1], roads, False, far)
            chain = [*before, *inside, *after]
            for o in chain:  # points close enough to follow a curve
                s = size(o["p"])
                extra = [(u, -(o["way"] * 1000 + int(u)), np.array([np.interp(u, s, o["p"][:, 0]), np.interp(u, s, o["p"][:, 1])]))
                         for u in np.arange(8, s[-1] - 4, 8) if np.abs(s - u).min() > 4]
                both = sorted([*zip(s, o["ids"], o["p"]), *extra], key=lambda q: q[0])
                o["ids"], o["p"] = [i for _, i, _ in both], np.array([p for *_, p in both])
            line = np.vstack([o["p"] for o in chain])
            line = line[np.r_[True, np.hypot(*np.diff(line, axis=0).T) > .01]]
            s, path = size(line), LineString(line)
            u = np.arange(0, s[-1] + 1, 1.)
            curve = gaussian_filter1d(np.c_[np.interp(u, s, line[:, 0]), np.interp(u, s, line[:, 1])], soft, axis=0, mode="nearest")
            a, b = path.project(Point(e["p"][0])), path.project(Point(inside[-1]["p"][-1]))
            moved = {}
            for o in chain:
                for k, (i, p) in enumerate(zip(o["ids"], o["p"])):
                    v = path.project(Point(p))
                    much = 1 - np.clip((max(a - v, v - b, 0) - near) / (far - near - 5), 0, 1)
                    much = much * much * (3 - 2 * much)
                    o["p"][k] = moved[i] = p + (np.array([np.interp(v, u, curve[:, 0]), np.interp(v, u, curve[:, 1])]) - p) * much
            for o in edges:  # whatever else joins it
                for k in (0, -1):
                    if o["ids"][k] in moved and not any(o is c for c in chain):
                        o["p"][k] = moved[o["ids"][k]]

    def align(self, edges, lane=3.6, fade=110.):
        """Let the lanes of the freeway run straight through the mouths of its tunnel.

        Where a slip road joins the freeway or leaves it, the map draws both into one point. Lay the slip road beside
        the lanes of the freeway instead, and move the carriageway that is wider for it over to that side.
        """
        def size(p):
            return np.hypot(*np.diff(p, axis=0).T).sum()

        tube = [e for e in edges if e["tunnel"] and e["cls"].startswith("motorway")]
        for first in (True, False):  # streams that join, then streams that part
            at, far = (0, -1) if first else (-1, 0)  # ends of the shared carriageway, and of the streams beside it
            for t in tube:
                near = [e for e in tube if e is not t and e["ids"][far] == t["ids"][at]]
                if len(near) != 2:
                    continue
                slip, main = sorted(near, key=lambda e: (e["fwd"], e["cls"] == "motorway"))
                for e in edges:  # as many lanes in the mouth as outside it
                    if e is not main and not e["tunnel"] and main["ids"][at] in (e["ids"][0], e["ids"][-1]) and e["fwd"] < main["fwd"]:
                        main.update(fwd=e["fwd"], w=e["w"])
                node = t["p"][at].copy()
                d = (t["p"][1] - t["p"][0]) if first else (t["p"][-1] - t["p"][-2])
                left = np.array([d[1], -d[0]]) / np.hypot(*d)
                side = np.sign((slip["p"][at] - node) @ left)
                extra = t["fwd"] - main["fwd"]
                beside = side * (main["fwd"] + slip["fwd"]) / 2 * lane
                # In the mouth it stays on the line that the portal makes.
                mouth, m = main["p"][at], main["p"][-1] - main["p"][0]
                along, across = slip["p"][at] - mouth, np.array([m[1], -m[0]]) / np.hypot(*m)
                new = mouth + along * (beside / (along @ across))
                for e in edges:
                    if e is not slip:
                        for k in (0, -1):
                            if e["ids"][k] == slip["ids"][at]:
                                e["p"][k] = new
                slip["p"][at] = new
                slip["p"][far] = node + left * (beside if extra >= slip["fwd"] else side * (main["fwd"] - slip["fwd"]) / 2 * lane)
                if not extra:
                    continue
                p, ids = t["p"], t["ids"]
                if size(p) > 150:  # and then back to its own line, too slowly to notice
                    line = LineString(p)
                    s = [line.project(Point(q)) for q in p]
                    more = [(u, -(t["way"] * 100 + i)) for i, u in enumerate(np.arange(10, fade, 10)) for u in [u if first else line.length - u] if min(abs(u - v) for v in s) > 3]
                    both = sorted([*zip(s, ids), *more])
                    p, ids = np.array([line.interpolate(u).coords[0] for u, _ in both]), [i for _, i in both]
                    u = np.array([u if first else line.length - u for u, _ in both])
                    much = 1 - np.clip(u / fade, 0, 1)
                    much = much * much * (3 - 2 * much)
                else:
                    much = np.ones(len(p))
                way = np.gradient(p, axis=0)
                way /= np.hypot(*way.T)[:, None]
                t["p"], t["ids"] = p + np.c_[way[:, 1], -way[:, 0]] * (side * extra / 2 * lane * much)[:, None], ids

    # -- junctions ---------------------------------------------------------------------------
    def cluster(self, edges, xy):
        """Give each junction node a cluster. Short links between the halves of a divided
        crossing are inside the junction."""
        ends = defaultdict(list)
        for i, e in enumerate(edges):
            ends[e["ids"][0]].append(i)
            ends[e["ids"][-1]].append(i)
        parent = {n: n for n in ends}

        def find(n):
            while parent[n] != n:
                parent[n] = parent[parent[n]]
                n = parent[n]
            return n

        signals = {i: (x, z) for i, x, z, t in self.osm["points"] if t.get("highway") == "traffic_signals"}
        self.signal_nodes = signals
        spots = shapely.points(np.array(list(signals.values()))) if signals else []
        tree = shapely.STRtree(spots)
        inside = set()
        for i, e in enumerate(edges):
            a, b = e["ids"][0], e["ids"][-1]
            if a == b or e["cls"] == "motorway":
                continue
            length = np.hypot(*np.diff(e["p"], axis=0).T).sum()
            mid = LineString(e["p"]).interpolate(.5, normalized=True)
            lit = len(tree.query(mid, predicate="dwithin", distance=26)) > 0
            if e["rank"] < 1 and not (lit and length < 22):
                continue
            if len(ends[a]) < 3 or len(ends[b]) < 3:
                if not (lit and length < 11 and (a in signals or b in signals)):
                    continue
            divided = sum(edges[k]["oneway"] for k in ends[a]) >= 1 and sum(edges[k]["oneway"] for k in ends[b]) >= 1
            if (divided and length < (34 if lit else 17)) or length < 7 or (lit and length < 16):
                inside.add(i)
                parent[find(a)] = find(b)
        # A piece that leaves a junction and comes straight back belongs to it, and so does a stub between it and a
        # point where the map merely splits a street in two.
        size = [float(np.hypot(*np.diff(e["p"], axis=0).T).sum()) for e in edges]
        changed = True
        while changed:
            changed = False
            for n in ends:
                near = defaultdict(list)
                for i in ends[n]:
                    e = edges[i]
                    m = e["ids"][0] if e["ids"][-1] == n else e["ids"][-1]
                    if i not in inside and m != n and e["cls"] != "motorway" and e["rank"] >= 1 and size[i] < 14:
                        near[find(m)].append((i, m))
                for g, pieces in near.items():
                    back = g == find(n) or len(pieces) > 1
                    stub = len(ends[n]) == 2 and size[pieces[0][0]] < 7 and len(ends[pieces[0][1]]) > 2
                    if back or stub:
                        inside.update(i for i, m in pieces)
                        parent[find(n)] = g
                        changed = True
                        break
        groups = defaultdict(list)
        for n in ends:
            groups[find(n)].append(n)
        self.ends, self.inside, self.xy = ends, inside, xy
        return groups, find

    def follow(self, edges):
        """Lay the lanes along the hand-made road where it strays from the map."""
        for start, end, lanes, wide, shift in DRAWN:
            e = next(e for e in edges if e["oneway"] and np.hypot(*(e["p"][0] - start)) < 3 and np.hypot(*(e["p"][-1] - end)) < 3)
            s = np.r_[0, np.cumsum(np.hypot(*np.diff(e["p"], axis=0).T))]
            at, left = np.array(shift, float).T
            extra = [u for u in np.arange(4, min(at[-1] + 4, s[-1] - 2), 4.) if abs(s - u).min() > 1]
            u = np.sort(np.r_[s, extra])
            known = dict(zip(s, e["ids"]))
            p = np.c_[np.interp(u, s, e["p"][:, 0]), np.interp(u, s, e["p"][:, 1])]
            way = np.gradient(p, axis=0)
            way /= np.hypot(*way.T)[:, None]
            e["p"] = p + np.c_[way[:, 1], -way[:, 0]] * np.interp(u, at, left)[:, None]
            e["ids"] = [known.get(v, -(e["way"] * 1000000 + int(v * 10) + int(start[0]) * 10000)) for v in u]
            e["fwd"], e["w"] = lanes, wide

    def build(self):
        edges, xy = self.edges()
        self.measure(edges)
        self.ease(edges)
        self.align(edges)
        self.follow(edges)
        groups, find = self.cluster(edges, xy)
        self.edges_ = edges
        order = {g: i for i, g in enumerate(groups)}
        node_of = {n: order[find(n)] for n in self.ends}
        for g, members in groups.items():
            c = np.mean([xy[n] for n in members], axis=0)
            self.junctions.append(dict(id=order[g], nodes=members, x=float(c[0]), z=float(c[1]), into=[], out=[],
                                       signal=False, kind="plain"))
        # Directed links.
        for i, e in enumerate(edges):
            if i in self.inside or e["rank"] < 1 and not e["name"] and False:
                continue
            pairs = [(e["p"], e["ids"], e["fwd"], 1)]
            if not e["oneway"]:
                pairs.append((e["p"][::-1], e["ids"][::-1], e["bwd"], -1))
            for p, ids, lanes, way in pairs:
                k = len(self.links)
                a, b = node_of[ids[0]], node_of[ids[-1]]
                self.links.append(dict(id=k, a=a, b=b, edge=i, way=way, p=np.array(p), ids=ids, lanes=int(lanes),
                                       w=e["w"], oneway=e["oneway"], cls=e["cls"], rank=e["rank"], name=e["name"],
                                       limit=e["limit"], bridge=e["bridge"], tunnel=e["tunnel"], buses=e["buses"], twin=None))
                self.junctions[a]["out"].append(k)
                self.junctions[b]["into"].append(k)
            if not e["oneway"]:
                self.links[-1]["twin"] = self.links[-2]["id"]
                self.links[-2]["twin"] = self.links[-1]["id"]
        self.inner_paths(edges, node_of)
        self.lane_lines()
        self.signalise()
        self.trim()
        self.connect()
        self.cross()
        return self

    def inner_paths(self, edges, node_of):
        """Which exits each entry can reach through the inside of its junction."""
        inner = defaultdict(list)
        for i in self.inside:
            e = edges[i]
            inner[e["ids"][0]].append(e["ids"][-1])
            if not e["oneway"]:
                inner[e["ids"][-1]].append(e["ids"][0])
        self.reach = {}
        for n in self.ends:
            seen, todo = {n}, [n]
            while todo:
                for m in inner[todo.pop()]:
                    if m not in seen:
                        seen.add(m)
                        todo.append(m)
            self.reach[n] = seen
        self.banned = defaultdict(set)
        ways = defaultdict(set)
        for i, e in enumerate(edges):
            ways[e["way"]].add(i)
        for members in self.osm["restrictions"]:
            a = [r for k, r, role in members if role == "from" and k == "w"]
            b = [r for k, r, role in members if role == "to" and k == "w"]
            via = [r for k, r, role in members if role == "via" and k == "n"]
            if len(a) == 1 and len(b) == 1 and len(via) == 1 and via[0] in self.ends:
                self.banned[via[0]].add((a[0], b[0]))

    def lane_lines(self):
        """Offsets of the lane centres to the left of the way's own line, in metres."""
        for l in self.links:
            n, w = l["lanes"], l["w"]
            if l["oneway"]:
                lane = min(3.6 if l["cls"].startswith("motorway") else 3.45, (w - .3) / n)
                # Extra width on a one-way street is kerbside parking on the left.
                left = n * lane / 2 if w - n * lane < 1.6 else w / 2 - (w - n * lane) * .55
                l["lane"], l["off"] = lane, [left - lane * (k + .5) for k in range(n)]
            else:
                twin = self.links[l["twin"]]["lanes"]
                lane = min(3.45, (w - .3) / (n + twin))
                shift = (n - twin) * lane / 2  # the centre line moves when one side has more lanes
                l["lane"], l["off"] = lane, [n * lane - shift - lane * (k + .5) for k in range(n)]
            seg = np.hypot(*np.diff(l["p"], axis=0).T)
            l["s"] = np.r_[0, np.cumsum(seg)]
            l["len"] = float(l["s"][-1])

    def signalise(self):
        spots = np.array(list(self.signal_nodes.values()))
        ids = list(self.signal_nodes)
        centre = np.array([(j["x"], j["z"]) for j in self.junctions])
        on_way = defaultdict(list)
        for l in self.links:
            for k, n in enumerate(l["ids"]):
                if n in self.signal_nodes:
                    on_way[n].append((l["id"], float(l["s"][k])))
        self.midblock = []
        for i, n in enumerate(ids):
            x, z = spots[i]
            hit = None
            for l, s in on_way.get(n, []):
                link = self.links[l]
                # A signal at a stop line belongs to the junction ahead of it.
                gap = link["len"] - s
                if gap < 42 and len(self.junctions[link["b"]]["into"]) + len(self.junctions[link["b"]]["out"]) >= 3:
                    if hit is None or gap < hit[0]:
                        hit = (gap, link["b"])
                if link["oneway"] is False and s < 42 and len(self.junctions[link["a"]]["into"]) + len(self.junctions[link["a"]]["out"]) >= 3:
                    if hit is None or s < hit[0]:
                        hit = (s, link["a"])
            if hit is None:
                d = np.hypot(centre[:, 0] - x, centre[:, 1] - z)
                j = int(np.argmin(d))
                if d[j] < 24 and len(self.junctions[j]["into"]) + len(self.junctions[j]["out"]) >= 3:
                    hit = (d[j], j)
            if hit:
                self.junctions[hit[1]]["signal"] = True
                self.junctions[hit[1]]["kind"] = "signal"
            elif n in on_way:
                self.midblock.append((n, on_way[n]))

    def at(self, l, s, off=0.0):
        """Point and unit tangent at distance s along link l, moved `off` metres to the left."""
        s = min(max(s, 0), l["len"])
        i = int(np.clip(np.searchsorted(l["s"], s, side="right") - 1, 0, len(l["s"]) - 2))
        a, b = l["p"][i], l["p"][i + 1]
        seg = max(l["s"][i + 1] - l["s"][i], 1e-9)
        t = (b - a) / max(np.hypot(*(b - a)), 1e-9)
        q = a + (b - a) * ((s - l["s"][i]) / seg)
        return q + np.array([t[1], -t[0]]) * off, t

    def trim(self):
        """Pull each link back from its junctions, to its stop line at the end."""
        for j in self.junctions:
            arms = [(k, True) for k in j["into"]] + [(k, False) for k in j["out"]]
            for k, end in arms:
                l = self.links[k]
                others = []
                for m, e2 in arms:
                    o = self.links[m]
                    if o["edge"] == l["edge"]:
                        continue
                    t1 = self.at(l, l["len"] if end else 0)[1] * (1 if end else -1)
                    t2 = self.at(o, o["len"] if e2 else 0)[1] * (1 if e2 else -1)
                    if abs(t1[0] * t2[1] - t1[1] * t2[0]) > .34:  # not the same road carrying on
                        others.append(LineString(o["p"]).buffer(o["w"] / 2 + .4, cap_style="flat"))
                clear = 0.0
                if others:
                    area = shapely.union_all(others)
                    shapely.prepare(area)
                    reach = min(34.0, l["len"] * .47)
                    for s in np.arange(0, reach + .01, .75):
                        u = l["len"] - s if end else s
                        side = [self.at(l, u, o)[0] for o in (-l["w"] / 2 + .6, 0, l["w"] / 2 - .6)]
                        if shapely.intersects(area, shapely.points(np.array(side))).any():
                            clear = s
                    clear = min(clear + (5.2 if j["signal"] else 1.4), reach)
                l["t1" if end else "t0"] = float(clear)
        for l in self.links:
            l.setdefault("t0", 0.0)
            l.setdefault("t1", 0.0)
            if l["t0"] + l["t1"] > l["len"] - 1.0:
                k = max(l["len"] - 1.0, 0) / (l["t0"] + l["t1"])
                l["t0"] *= k
                l["t1"] *= k

    def allowed(self, a, b):
        """Can link a turn into link b at the junction they share?"""
        n, m = a["ids"][-1], b["ids"][0]
        if m not in self.reach.get(n, ()):
            return False
        return (self.edges_[a["edge"]]["way"], self.edges_[b["edge"]]["way"]) not in self.banned[n] or n != m

    def exits(self, j, a):
        """The ways on from link a at junction j, as (angle, link), leftmost first."""
        for strict in (True, False):
            exits = []
            for kb in j["out"]:
                b = self.links[kb]
                if a["twin"] == kb or a["edge"] == b["edge"] or b["ids"][0] not in self.reach.get(a["ids"][-1], ()):
                    continue
                if strict and not self.allowed(a, b):
                    continue
                ta, tb = self.at(a, a["len"] - a["t1"])[1], self.at(b, b["t0"])[1]
                angle = turn(math.atan2(ta[0], ta[1]), math.atan2(tb[0], tb[1]))
                if abs(angle) <= 2.75:
                    exits.append((angle, kb))
            if exits:
                return sorted(exits, key=lambda q: -q[0])
        return []

    def weave(self, j):
        """Lanes for two streams that merge into one street, or part from one: {(link, link): [(lane, lane), ...]}.
        The stream on the left keeps the lanes on the left, and the one on the right those on the right."""
        out = {}
        if j["signal"]:
            return out
        ways = {k: [kb for angle, kb in self.exits(j, self.links[k]) if abs(angle) < .6] for k in j["into"]}
        for kb in j["out"]:
            b, near = self.links[kb], [k for k in j["into"] if kb in ways[k]]
            if len(near) != 2 or b["lanes"] < 2:
                continue
            node, t = self.at(b, 0)
            left = lambda k: float(np.dot(self.at(self.links[k], self.links[k]["len"] - 35)[0] - node, (t[1], -t[0])))
            l, r = sorted(near, key=left, reverse=True)
            if left(l) - left(r) < 2:
                continue
            m, nl, nr = b["lanes"], self.links[l]["lanes"], self.links[r]["lanes"]
            out[l, kb] = [(i, min(i, m - 1)) for i in range(nl)]
            out[r, kb] = [(i, max(m - nr + i, 0)) for i in range(nr)]
            spare = range(nl, m - nr)  # lanes that begin here belong to the wider stream
            out[(l, kb) if nl > nr else (r, kb)] += [(nl - 1 if nl > nr else 0, i) for i in spare]
        for ka in j["into"]:
            a, near = self.links[ka], ways[ka]
            if len(near) != 2 or a["lanes"] < 2 or any((ka, kb) in out for kb in near):
                continue
            node, t = self.at(a, a["len"])
            left = lambda k: float(np.dot(self.at(self.links[k], 35)[0] - node, (t[1], -t[0])))
            l, r = sorted(near, key=left, reverse=True)
            if left(l) - left(r) < 2:
                continue
            n, ml, mr = a["lanes"], self.links[l]["lanes"], self.links[r]["lanes"]
            out[ka, l] = [(min(i, n - 1), i) for i in range(ml)]
            out[ka, r] = [(max(n - mr + i, 0), i) for i in range(mr)]
            spare = range(ml, n - mr)  # lanes that end here follow the wider way
            out[(ka, l) if ml > mr else (ka, r)] += [(i, ml - 1 if ml > mr else 0) for i in spare]
        return out

    def connect(self):
        for j in self.junctions:
            weave = self.weave(j)
            for ka in j["into"]:
                a = self.links[ka]
                exits = self.exits(j, a)
                if not exits:
                    if a["twin"] is not None and len(j["out"]) == 1:
                        exits = [(math.pi, a["twin"])]  # a dead end: turn round
                    else:
                        continue
                straight = min(exits, key=lambda q: abs(q[0]))[1]
                n, used, first_of_a = a["lanes"], {}, len(self.connectors)
                for angle, kb in exits:
                    b = self.links[kb]
                    m = b["lanes"]
                    kind = "S" if kb == straight and abs(angle) < .85 or abs(angle) < .5 else "L" if angle > 0 else "R"
                    if abs(angle) > 2.8:
                        kind = "U"
                    lefts = [q for q in exits if q[0] > angle and q[1] != kb]
                    rights = [q for q in exits if q[0] < angle and q[1] != kb]
                    if (ka, kb) in weave:
                        kind, pairs = "S", weave[ka, kb]
                    elif kind == "S":
                        # Lanes carry straight on, less a turning lane where the road narrows.
                        spare = n - m
                        first = 1 if spare > 0 and lefts and n > 1 else 0
                        if spare > 0 and a["tunnel"] and len(exits) == 1:
                            first = spare  # a lane that a slip road brought along ends on its side
                        pairs = [(i, min(max(i - (first if spare > 0 else 0), 0), m - 1)) for i in range(n)]
                        if spare > 0:
                            pairs = [(i, i - first) for i in range(first, n) if 0 <= i - first < m]
                            if not pairs:
                                pairs = [(min(first, n - 1), 0)]
                        elif m > n:  # the road widens: the outer lane can choose
                            pairs += [(n - 1, i) for i in range(n, m)]
                    elif kind == "L":
                        k = 2 if n >= 3 and m >= 2 and not any(abs(q[0]) < .85 for q in exits) else 1
                        pairs = [(i, min(i, m - 1)) for i in range(min(k, n))]
                    else:
                        k = 2 if n >= 3 and m >= 2 and not any(abs(q[0]) < .85 for q in exits) else 1
                        pairs = [(n - 1 - i, max(m - 1 - i, 0)) for i in range(min(k, n))]
                    for la, lb in dict.fromkeys(pairs):
                        if kind == "S":
                            used[la] = (kb, lb, float(angle), kind)
                        p0, t0 = self.at(a, a["len"] - a["t1"], a["off"][la])
                        p1, t1 = self.at(b, b["t0"], b["off"][lb])
                        self.connectors.append(dict(id=len(self.connectors), j=j["id"], a=ka, la=la, b=kb, lb=lb,
                                                    kind=kind, angle=float(angle), p0=p0, t0=t0, p1=p1, t1=t1))
                # A lane that ends joins the one beside it.
                have = {c["la"] for c in self.connectors[first_of_a:]}
                for la in range(n) if used else ():
                    if la not in have:
                        kb, lb, angle, kind = used[min(used, key=lambda k: abs(k - la))]
                        p0, t0 = self.at(a, a["len"] - a["t1"], a["off"][la])
                        p1, t1 = self.at(self.links[kb], self.links[kb]["t0"], self.links[kb]["off"][lb])
                        self.connectors.append(dict(id=len(self.connectors), j=j["id"], a=ka, la=la, b=kb, lb=lb,
                                                    kind=kind, angle=angle, p0=p0, t0=t0, p1=p1, t1=t1))

    def cross(self):
        """Mapped pedestrian crossings, as (link, distance, node, signalised)."""
        marks = {i: (x, z) for i, x, z, t in self.osm["points"] if t.get("highway") == "crossing"}
        lit = {n for n, _ in self.midblock}
        seen = {}
        for l in self.links:
            if l["rank"] < 1:
                continue
            for k, n in enumerate(l["ids"]):
                if n in marks or n in lit:
                    seen.setdefault(n, []).append((l["id"], float(l["s"][k])))
        for n, on in seen.items():
            x, z = marks.get(n) or self.signal_nodes[n]
            near = min(self.junctions, key=lambda j: (j["x"] - x) ** 2 + (j["z"] - z) ** 2 if j["signal"] else 1e12)
            d = math.hypot(near["x"] - x, near["z"] - z)
            owner = near["id"] if d < 46 and any(self.links[l][e] == near["id"] for l, _ in on for e in "ab") else None
            self.crossings.append(dict(node=n, x=x, z=z, on=on, junction=owner, midblock=n in lit))


if __name__ == "__main__":
    osm = pickle.loads(Path(sys.argv[1]).read_bytes())
    net = Network(osm).build()
    data = {k: getattr(net, k) for k in ("links", "junctions", "connectors", "crossings", "midblock")}
    data["edges"] = net.edges_
    data["inside"] = net.inside
    Path(sys.argv[2]).write_bytes(pickle.dumps(data, protocol=5))
    L = net.links
    print(len(net.edges_), "edges", len(net.inside), "inside junctions", len(L), "links",
          round(sum(l["len"] for l in L) / 1000, 1), "km")
    print(len(net.junctions), "junctions,", sum(j["signal"] for j in net.junctions), "signalised;",
          len(net.midblock), "mid-block signals;", len(net.connectors), "connectors", Counter(c["kind"] for c in net.connectors))
    print(len(net.crossings), "crossings;", sum(c["junction"] is not None for c in net.crossings), "at signals")
