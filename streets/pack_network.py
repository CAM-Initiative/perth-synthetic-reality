"""Write streets/network.gz: directed lane links, junction movements, crossings, bridge decks and volumes.

Volumes start from Main Roads Western Australia's Metropolitan Traffic Digest (vehicles on an average
weekday, CC BY 4.0). Streets without a count take a typical figure for their class, and the slip roads of the
Northbridge Tunnel a share of its count.
Usage: python streets/pack_network.py build/streets streets data/geo.bin
"""

import pickle
import sys
from collections import defaultdict
from pathlib import Path

import numpy as np
import shapely

sys.path.insert(0, str(Path(__file__).parent))
from footbridges import Ground  # noqa: E402
from levels import Baked  # noqa: E402
from pack import text, write  # noqa: E402
from tunnel import bored, mouths  # noqa: E402

# Street: (x, z, vehicles a day both ways or along a one-way street).
COUNTS = {
    "St Georges Terrace": [(-480, -800, 15460), (300, -560, 15000)], "Adelaide Terrace": [(950, -330, 16600)],
    "Hay Street": [(-500, -900, 4570), (1100, -430, 3450), (-1400, -1000, 8840)],
    "Murray Street": [(-450, -1050, 7090), (-1400, -1150, 9720)],
    "Wellington Street": [(1300, -700, 14490), (0, -1050, 20030), (-400, -1150, 19400), (-900, -1300, 11810), (-1500, -1250, 10490)],
    "William Street": [(200, -900, 9500), (330, -1500, 9120), (520, -2100, 14220)], "Beaufort Street": [(600, -1150, 14970)],
    "Barrack Street": [(430, -800, 9800)], "Mounts Bay Road": [(-1000, 100, 47760), (-2000, 1200, 42360), (-600, -450, 24000)],
    "Riverside Drive": [(900, 60, 20800)], "The Esplanade": [(200, -370, 20790)], "Kings Park Road": [(-1100, -1000, 19820)],
    "Thomas Street": [(-2000, -900, 38000)], "Malcolm Street": [(-650, -800, 16010)], "Victoria Avenue": [(850, -200, 4190)],
    "Lord Street": [(1100, -1200, 18600)], "Canning Highway": [(1800, 1500, 34000)], "Labouchere Road": [(-330, 1700, 13610)],
    "Mill Point Road": [(-300, 1200, 17000)], "Douglas Avenue": [(900, 2000, 7500)], "The Causeway": [(2300, 500, 44760)],
    "Causeway": [(2300, 500, 44760)], "Kwinana Freeway": [(-760, 400, 189110)], "Mitchell Freeway": [(-560, -1200, 100000)],
    "Graham Farmer Freeway": [(900, -1700, 118000)], "Newcastle Street": [(300, -1700, 12000)], "Roe Street": [(200, -1250, 11000)],
    "James Street": [(200, -1330, 5200)], "Milligan Street": [(-300, -950, 9000)], "Loftus Street": [(-1300, -2000, 29000)],
    "Plain Street": [(1700, 0, 12500)], "Hill Street": [(1050, -350, 5200)], "Bennett Street": [(1300, -350, 8200)],
    "Shepperton Road": [(2700, 700, 40000)], "Great Eastern Highway": [(2900, 400, 48000)], "Albany Highway": [(2800, 900, 17000)],
    "Elder Street": [(-560, -900, 16000)], "George Street": [(-600, -900, 12000)], "Havelock Street": [(-1300, -1100, 8000)],
    "Fraser Avenue": [(-1100, -350, 5200)], "Angelo Street": [(100, 2100, 6200)], "Mends Street": [(-300, 1300, 3400)],
}
TYPICAL = {"motorway": 60000, "motorway_link": 14000, "trunk": 36000, "trunk_link": 7000, "primary": 17000, "primary_link": 5000,
           "secondary": 9500, "secondary_link": 2800, "tertiary": 5200, "tertiary_link": 1500, "unclassified": 1900, "residential": 750,
           "living_street": 320, "service": 130, "busway": 900}
KINDS = {"S": 0, "L": 1, "R": 2, "U": 3}


def feeders(net, flow, deep=4):
    """The slip roads that feed the freeway's tunnel, and those that leave it, have no names to find a count by. Share out
    the count of the tunnel among them by their lanes. Returns vehicles a day by link."""
    links = {l["id"]: l for l in net["links"]}
    onward, back = defaultdict(set), defaultdict(set)
    for c in net["connectors"]:
        if c["kind"] != "U":
            onward[c["a"]].add(c["b"])
            back[c["b"]].add(c["a"])
    out = defaultdict(float)
    for ways in (onward, back):
        ends = {k: l["p"][-1 if ways is onward else 0] for k, l in links.items() if bored(l) and any(not links[q]["tunnel"] for q in ways[k])}
        # Several pieces of the tunnel may end side by side in one mouth.
        todo = [(k, flow * links[k]["lanes"] / sum(links[q]["lanes"] for q, at in ends.items() if np.hypot(*(at - p)) < 30), 0) for k, p in ends.items()]
        while todo:
            k, f, d = todo.pop()
            on = [q for q in ways[k] if links[q]["cls"].startswith("motorway") and not links[q]["tunnel"]]
            for q in on:
                part = f * links[q]["lanes"] / sum(links[i]["lanes"] for i in on)
                if d < deep and links[q]["name"] in ("", "Graham Farmer Freeway"):
                    out[q] += part
                    todo.append((q, part, d + 1))
    return out


def halves(l):
    """Half widths of a deck, left and right at each point."""
    return l["half"] if "half" in l else np.full((len(l["q"]), 2), l["w"] / 2 + {"rail": .55}.get(l["kind"], .2))


def edge(l):
    """Both edges of a deck, left then right: points, and how high they stand on the terrain."""
    q, half = np.asarray(l["q"]), halves(l)
    t = np.gradient(q, axis=0)
    t /= np.maximum(np.hypot(*t.T), 1e-6)[:, None]
    left = np.c_[t[:, 1], -t[:, 0]]
    p = [q + left * half[:, :1], q - left * half[:, 1:]]
    return p, [np.asarray(l["y"]) + l.get("tilt", np.zeros((len(q), 2)))[:, k] for k in (0, 1)]


def short_of(l, baked):
    """The deck to draw for a bridge: all of it, or only the ends that the baked bridge does not reach."""
    if baked.mean() <= .4:
        return [l]
    out, s = [], np.r_[0, np.cumsum(np.hypot(*np.diff(np.asarray(l["q"]), axis=0).T))]
    edge = np.flatnonzero(np.diff(np.r_[False, ~baked, False].astype(int)))
    for a, b in zip(edge[::2], edge[1::2] - 1):
        a, b = max(a - 1, 0), min(b + 1, len(s) - 1)
        if l["kind"] == "road" and s[b] - s[a] > 3 and (a == 0 or b == len(s) - 1):
            out.append(l | {n: np.asarray(l[n])[a:b + 1] for n in ("q", "y", "half", "tilt", "met", "lean") if n in l})
    return out


def barriers(rows, sides, levels):
    """Walls across the mouth of the gap between two carriageways, from the end of one parapet to the next."""
    streets = [shapely.LineString(l["q"]).buffer(l["w"] / 2 - .2, cap_style="flat") for l in levels if l["kind"] == "road" and not l["tunnel"]]
    tree = shapely.STRtree(streets)
    tips, at = [], 0
    for (_, l), n in zip(rows, (len(l["q"]) for _, l in rows)):
        if l["kind"] == "road":
            p, h = edge(l)
            for k in (0, 1):
                shut = (sides[at:at + n - 1] >> k & 1) == 0
                for i in np.flatnonzero(np.diff(np.r_[False, shut, False].astype(int))):
                    tips.append((*p[k][i], h[k][i]))
        at += n
    tips = np.array(tips)
    gap = np.hypot(*(tips[:, None, :2] - tips[None, :, :2]).transpose(2, 0, 1)) + np.eye(len(tips)) * 99
    alone = gap.min(1) > .9  # the parapet does not carry on along the next piece
    out, used = [], set()
    for i, j in sorted(((i, j) for i in range(len(tips)) for j in range(i) if 1 < gap[i, j] < 9 and alone[i] and alone[j]), key=lambda q: gap[q]):
        line = shapely.LineString([tips[i, :2], tips[j, :2]])
        if i in used or j in used or abs(tips[i, 2] - tips[j, 2]) > 1.2 or any(streets[k].intersection(line).length > .5 for k in tree.query(line)):
            continue
        used |= {i, j}
        out.append(dict(kind="barrier", q=tips[[i, j], :2], y=tips[[i, j], 2], w=.28))
    return out


def open_sides(rows, levels, ground):
    """Where a bridge needs no parapet, because it is on the ground, or another deck or street carries on at its edge.
    One value a point: 1 for the left side as far as the next point, 2 for the right."""
    lines = [shapely.LineString(l["q"]) for l in levels]
    tree = shapely.STRtree(lines)
    out = []
    for me, l in rows:
        q, y, half = np.asarray(l["q"]), np.asarray(l["y"]), halves(l)
        t = np.diff(q, axis=0)
        t /= np.maximum(np.hypot(*t.T), 1e-6)[:, None]
        left = np.c_[t[:, 1], -t[:, 0]]
        flags = np.zeros(len(q), "u1")
        foot = l["kind"] in ("walk", "stairs")
        rim, level = edge(l)
        for k, side in ((0, 1), (1, -1)):
            if not foot:
                high = level[k] - ground(*rim[k].T)
                flags[:-1] |= (np.maximum(high[1:], high[:-1]) < .4).astype("u1") << k
            if "met" in l:
                flags[:-1] |= (l["met"][1:, k] & l["met"][:-1, k]).astype("u1") << k
            for f in (.25, .75):
                h = half[:-1, k] + (half[1:, k] - half[:-1, k]) * f
                p = q[:-1] + (q[1:] - q[:-1]) * f + left * side * (h + .1)[:, None]
                level = y[:-1] + (y[1:] - y[:-1]) * f
                for i, n in zip(*tree.query(shapely.points(p), predicate="dwithin", distance=14)):
                    m = levels[n]
                    # A street keeps its parapet beside a footpath, but a footpath needs no rail inside a street.
                    if n == me or m["tunnel"] or m["kind"] in ("walk", "stairs") and not foot or (m["kind"] == "rail") != (l["kind"] == "rail"):
                        continue
                    at, d = lines[n].project(shapely.Point(p[i])), lines[n].distance(shapely.Point(p[i]))
                    if d > halves(m).max() or not 0 < at < lines[n].length:
                        continue
                    s = np.r_[0, np.cumsum(np.hypot(*np.diff(np.asarray(m["q"]), axis=0).T))]
                    if d < np.interp(at, s, halves(m).min(1)) and abs(np.interp(at, s, m["y"]) - level[i]) < 1.3:
                        flags[i] |= 1 << k
        out.append(flags)
    return np.concatenate(out)


if __name__ == "__main__":
    build, out = Path(sys.argv[1]), Path(sys.argv[2])
    net, levels = (pickle.loads((build / f"{n}.pkl").read_bytes()) for n in ("network", "levels"))
    baked = Baked(sys.argv[3])
    walled = shapely.union_all([m.floor for m in mouths(net["edges"])]).buffer(1.5)
    ids = {l["id"]: i for i, l in enumerate(net["links"])}
    link, dims, pts, off, names, aloft = [], [], [], [], {}, []
    fed = feeders(net, COUNTS["Graham Farmer Freeway"][0][2] / 2)
    for l in net["links"]:
        p = np.asarray(shapely.LineString(l["p"]).segmentize(8.0).coords)
        line = levels[l["edge"]]
        track = shapely.LineString(line["q"])
        s = np.r_[0, np.cumsum(np.hypot(*np.diff(np.asarray(line["q"]), axis=0).T))]
        y = np.interp(shapely.line_locate_point(track, shapely.points(p)), s, line["y"])
        raised = l["bridge"]
        if raised:  # follow the deck that is drawn
            top, on = baked(p)
            y = np.where(on, top, y)
        where = shapely.line_locate_point(track, shapely.points(p))
        through = bored(l)  # the freeway's tunnel can be driven through, unlike the ramps into car parks
        aloft += [through or any(a - .1 <= v <= b + .1 for a, b in line.get("raised", ())) or low for v, low in zip(where, shapely.contains_xy(walled, *p.T))]
        name = l["name"] or ""
        spots = COUNTS.get(name)
        mid = p[len(p) // 2]
        both = TYPICAL.get(l["cls"], 600)
        if spots and l["cls"] != "service":
            w = np.array([1 / (np.hypot(mid[0] - x, mid[1] - z) + 60) ** 2 for x, z, _ in spots])
            both = float(w @ [v for *_, v in spots] / w.sum())
        # Freeway carriageways are mapped one way each; their counts cover both directions.
        flow = both if l["oneway"] and not l["cls"].startswith("motorway") and l["cls"] != "trunk" else both / 2
        flow = flow if name else max(flow, fed.get(l["id"], 0))
        flags = 1 * l["oneway"] + 2 * bool(raised) + 4 * bool(l["tunnel"] and not through) + 8 * (l["cls"] == "service") + 16 * l["buses"] + 32 * l["cls"].startswith("motorway") + 64 * through
        link.append((l["a"], l["b"], l["lanes"], l["limit"], l["rank"], flags, len(pts), len(p), ids.get(l["twin"], -1) if l["twin"] is not None else -1,
                     names.setdefault(name, len(names)), len(off), round(flow), l["edge"]))
        dims.append((l["w"], l["lane"]))
        off += list(l["off"])
        pts += [(x, h, z) for (x, z), h in zip(p, y)]
    turns = [(ids[c["a"]], c["la"], ids[c["b"]], c["lb"], KINDS[c["kind"]], c["j"]) for c in net["connectors"]]
    ends = [(*c["p0"], *c["t0"], *c["p1"], *c["t1"], c["angle"]) for c in net["connectors"]]
    order = {j["id"]: i for i, j in enumerate(net["junctions"])}
    turns = [(*t[:5], order[t[5]]) for t in turns]
    link = [(order[r[0]], order[r[1]], *r[2:]) for r in link]
    kinds = sorted({j["kind"] for j in net["junctions"]})
    joints = [(int(j["signal"]), kinds.index(j["kind"])) for j in net["junctions"]]
    cross, where = [], []
    for c in net["crossings"]:
        for k, s in c["on"][:2]:
            cross.append((ids.get(k, -1), order.get(c["junction"], -1) if c["junction"] is not None else -1, int(c["midblock"]), len(where)))
            where.append((c["x"], c["z"], s))
    mids = [(i, ids.get(k, -1)) for i, (_, on) in enumerate(net["midblock"]) for k, s in on]
    mids_s = [(s,) for _, on in net["midblock"] for k, s in on]
    # Decks, ramps and stairs that need their own mesh: polylines with half widths, except the baked bridges.
    rows, line, drawn = [], [], []
    pieces = [(k, l) for k, l in enumerate(levels) if l["bridge"]]
    pieces = [(k, part) for k, l in pieces for part in (short_of(l, baked(np.asarray(l["q"]))[1]))]
    for k, l in pieces:
        q, y = np.asarray(l["q"]), np.asarray(l["y"])
        rows.append((len(line), len(q), {"road": 0, "rail": 1, "walk": 2, "stairs": 3}[l["kind"]]))
        line += [(x, h, z, *w, *t) for (x, z), h, w, t in zip(q, y, halves(l), l.get("tilt", np.zeros((len(q), 2))))]
        drawn.append((k, l))
    sides = open_sides(drawn, levels, Ground(build))
    for l in barriers(drawn, sides, levels):
        rows.append((len(line), 2, 4))
        line += [(x, h, z, .14, .14, 0, 0) for (x, z), h in zip(l["q"], l["y"])]
        sides = np.r_[sides, 0, 0].astype("u1")
    print(sum(r[2] == 4 for r in rows), "barriers between carriageways")
    blob, at = text(list(names))
    size = write(out / "network.gz", dict(
        link=np.array(link, "i4"), dims=np.array(dims, "f4"), point=np.array(pts, "f4"), offset=np.array(off, "f4"),
        turn=np.array(turns, "i4"), ends=np.array(ends, "f4"), joint=np.array(joints, "i4"),
        trim=np.array([(l["t0"], l["t1"]) for l in net["links"]], "f4"),
        place=np.array([(j["x"], j["z"]) for j in net["junctions"]], "f4"), cross=np.array(cross, "i4"), crossat=np.array(where, "f4"),
        mid=np.array(mids, "i4"), midat=np.array(mids_s, "f4"), deck=np.array(rows, "i4"), deckline=np.array(line, "f4"), deckside=sides,
        aloft=np.array(aloft, "u1"), name=blob, nameat=at))
    print(len(link), "links", len(turns), "movements", len(joints), "junctions", kinds, len(rows), "decks", len(cross), "crossings", size)
