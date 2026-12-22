"""Write streets/network.gz: directed lane links, junction movements, crossings, bridge decks and volumes.

Volumes start from Main Roads Western Australia's Metropolitan Traffic Digest (vehicles on an average
weekday, CC BY 4.0). Streets without a count take a typical figure for their class.
Usage: python streets/pack_network.py build/streets streets data/geo.bin
"""

import pickle
import sys
from pathlib import Path

import numpy as np
import shapely
from scipy.spatial import cKDTree

sys.path.insert(0, str(Path(__file__).parent))
from pack import text, write  # noqa: E402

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


def old_decks(path):
    """Top of the bridge decks in the baked scene, which keeps its Narrows, Causeway and Windan bridges."""
    t = np.memmap(path, "f4", "r").reshape(-1, 3, 16)
    deck = np.array(t[t[:, 0, 3] == 8][:, :, :3])
    return cKDTree(deck.mean(1)[:, [0, 2]]), deck


if __name__ == "__main__":
    build, out = Path(sys.argv[1]), Path(sys.argv[2])
    net, levels = (pickle.loads((build / f"{n}.pkl").read_bytes()) for n in ("network", "levels"))
    tree, deck = old_decks(sys.argv[3])
    ids = {l["id"]: i for i, l in enumerate(net["links"])}
    link, dims, pts, off, names = [], [], [], [], {}
    for l in net["links"]:
        p = np.asarray(shapely.LineString(l["p"]).segmentize(8.0).coords)
        line = levels[l["edge"]]
        track = shapely.LineString(line["q"])
        s = np.r_[0, np.cumsum(np.hypot(*np.diff(np.asarray(line["q"]), axis=0).T))]
        y = np.interp(shapely.line_locate_point(track, shapely.points(p)), s, line["y"])
        raised = l["bridge"]
        if raised:
            d, i = tree.query(p)
            on = d < 9
            if on.any():  # follow the deck that is drawn
                a = deck[i]
                n = np.cross(a[:, 1] - a[:, 0], a[:, 2] - a[:, 0])
                n[np.abs(n[:, 1]) < 1e-6, 1] = 1
                top = a[:, 0, 1] - ((p[:, 0] - a[:, 0, 0]) * n[:, 0] + (p[:, 1] - a[:, 0, 2]) * n[:, 2]) / n[:, 1] - .175
                y = np.where(on, top, y)
        name = l["name"] or ""
        spots = COUNTS.get(name)
        mid = p[len(p) // 2]
        both = TYPICAL.get(l["cls"], 600)
        if spots and l["cls"] != "service":
            w = np.array([1 / (np.hypot(mid[0] - x, mid[1] - z) + 60) ** 2 for x, z, _ in spots])
            both = float(w @ [v for *_, v in spots] / w.sum())
        # Freeway carriageways are mapped one way each; their counts cover both directions.
        flow = both if l["oneway"] and not l["cls"].startswith("motorway") and l["cls"] != "trunk" else both / 2
        flags = 1 * l["oneway"] + 2 * bool(raised) + 4 * bool(l["tunnel"]) + 8 * (l["cls"] == "service") + 16 * (l["cls"] == "busway") + 32 * l["cls"].startswith("motorway")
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
    # Decks and embankments that need their own mesh: polylines with widths, except the baked bridges.
    rows, line = [], []
    for l in levels:
        if not l["bridge"]:
            continue
        q, y = np.asarray(l["q"]), np.asarray(l["y"])
        d, _ = tree.query(q)
        if (d < 9).mean() > .4:
            continue
        rows.append((len(line), len(q), {"road": 0, "rail": 1}.get(l["kind"], 2)))
        line += [(x, h, z, l["w"]) for (x, z), h in zip(q, y)]
    blob, at = text(list(names))
    size = write(out / "network.gz", dict(
        link=np.array(link, "i4"), dims=np.array(dims, "f4"), point=np.array(pts, "f4"), offset=np.array(off, "f4"),
        turn=np.array(turns, "i4"), ends=np.array(ends, "f4"), joint=np.array(joints, "i4"),
        place=np.array([(j["x"], j["z"]) for j in net["junctions"]], "f4"), cross=np.array(cross, "i4"), crossat=np.array(where, "f4"),
        mid=np.array(mids, "i4"), midat=np.array(mids_s, "f4"), deck=np.array(rows, "i4"), deckline=np.array(line, "f4"), name=blob, nameat=at))
    print(len(link), "links", len(turns), "movements", len(joints), "junctions", kinds, len(rows), "decks", len(cross), "crossings", size)
