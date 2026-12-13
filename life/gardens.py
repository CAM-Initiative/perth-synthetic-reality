"""Small native shrubs, verge trees, planted boundaries and occupied car parks."""

import pickle
from math import atan2, tau
from pathlib import Path
import numpy as np
import shapely
from shapely import Point, LineString, STRtree
from trees import DATA, ROOT, height, lobe, leaf_sprays, Mesh, scaled, broadleaf

RNG = np.random.default_rng(710844)
BOUNDS = shapely.box(-1150, 730, 850, 2350)
CAR_PARKS = shapely.box(-1550, -1850, 1600, 2420)


def bush(hedge):
    mesh = Mesh()
    if hedge:
        for i in range(3):
            pos = np.array([0.57 * (i - 1), 0.64, 0.045 * (-1) ** i])
            dims = (0.59, 0.69, 0.58)
            col = scaled((0.235, 0.321, 0.168), RNG.uniform(0.81, 1.17))
            lobe(mesh, pos, dims, col, 6, 3, 1.0)
            leaf_sprays(mesh, pos, dims, col, 0.99, 3)
    else:
        for i in range(4):
            a = 2.4 * i
            pos = np.array([0.51 * np.cos(a), 0.44 + i * 0.19, 0.43 * np.sin(a)])
            dims = (0.72, 0.72, 0.74)
            col = scaled((0.294, 0.343, 0.225), RNG.uniform(0.80, 1.15))
            lobe(mesh, pos, dims, col, 5, 3, 1.0)
            leaf_sprays(mesh, pos, dims, col, 0.96, 4)
    return mesh.array()


def lanes(t):
    kind = t.get("highway")
    width = {
        "primary": 10,
        "secondary": 9.5,
        "tertiary": 8,
        "residential": 6.9,
        "unclassified": 6.8,
        "living_street": 5,
        "footway": 1.7,
        "path": 2.1,
        "service": 4,
        "cycleway": 2.9,
    }.get(kind, 5.0)
    n = t.get("lanes", "").split(";")[0]
    if n.isdigit():
        width = 3.28 * int(n) + 1
    try:
        return float(t.get("width", width))
    except ValueError:
        return width


def boundaries(data):
    roads = []
    reserve = []
    for g, t in data["road"]:
        if not BOUNDS.intersects(g) or t.get("tunnel") == "yes" or t.get("indoor") == "yes":
            continue
        kind = t.get("highway")
        width = lanes(t)
        reserve.append(g.buffer(width * 0.5 + 0.34))
        if kind in ("primary", "secondary", "residential", "tertiary", "unclassified", "living_street"):
            roads.append((g, width, kind))
    extra = []
    if (ROOT / "geo/fill.pkl").exists():
        extra = pickle.loads((ROOT / "geo/fill.pkl").read_bytes())
    solids = [g for g, t in data["building"] + data["part"] + extra if CAR_PARKS.intersects(g)]
    water = shapely.from_wkb((ROOT / "geo/river.wkb").read_bytes())
    solid_index = STRtree(solids + [water])
    reserved = STRtree(
        reserve + [g for g, t in data["other"] if BOUNDS.intersects(g) and t.get("amenity") == "parking"]
    )
    return roads, solid_index, reserved


def gardens(data):
    roads, solids, clearance = boundaries(data)
    plants = {8: [], 9: [], 10: [], 11: []}
    parked = []

    def add(xz, kind, size, angle, tint):
        q = Point(*xz)
        pad = 0.33 * size if kind in [8, 9] else 1.72 * size
        if not BOUNDS.contains(q) or len(solids.query(q, predicate="dwithin", distance=pad)):
            return
        if len(clearance.query(q, predicate="dwithin", distance=pad * 0.49)):
            return
        plants[kind].append([xz[0], 0, xz[1], size, angle, *tint])

    def park(xz, heading):
        q = LineString([xz - heading * 2.14, xz + heading * 2.14])
        if not len(solids.query(q, predicate="dwithin", distance=1.03)):
            parked.append([*xz, *heading])

    for g, width, kind in roads:
        coords = np.asarray(g.simplify(0.54).coords)
        for p, q in zip(coords, coords[1:]):
            length = np.linalg.norm(q - p)
            if length < 12:
                continue
            axis = (q - p) / length
            cross = np.array([axis[1], -axis[0]])
            angle = atan2(axis[1], axis[0])
            for sign in (-1, 1):
                outward = cross * sign
                for s in np.arange(RNG.uniform(7, 18), length - 5, RNG.uniform(14, 24)):
                    base = p + axis * s + outward * (width * 0.5)
                    if RNG.random() < 0.69:
                        cover = RNG.uniform(0.73, 1.25)
                        tint = RNG.uniform(0.76, 1.22, 3)
                        start = base + outward * RNG.uniform(3.2, 5.3)
                        for delta in np.arange(-6, RNG.uniform(1, 7), 1.67 * cover):
                            add(start + axis * delta, 8, cover * RNG.uniform(0.9, 1.1), angle, tint)
                    if RNG.random() < 0.70:
                        size = RNG.uniform(0.63, 1.39)
                        tint = RNG.uniform(0.78, 1.25, 3)
                        start = base + outward * RNG.uniform(1.12, 2.56)
                        for j in range(RNG.integers(2, 5)):
                            add(
                                start + axis * (j * 1.58 * size),
                                9,
                                size * RNG.uniform(0.78, 1.1),
                                RNG.uniform(0, tau),
                                tint,
                            )
                    if RNG.random() < 0.56:
                        add(
                            base + outward * RNG.uniform(1.63, 2.41),
                            int(RNG.choice([10, 11])),
                            RNG.uniform(0.63, 1.18),
                            RNG.uniform(0, tau),
                            RNG.uniform(0.78, 1.20, 3),
                        )
                    elif (
                        kind in ("residential", "unclassified", "living_street") and RNG.random() < 0.74
                    ):
                        park(base + outward * 1.00, axis * sign)
    for g, t in data["other"]:
        if t.get("amenity") != "parking" or t.get("parking") in [
            "underground",
            "multi-storey",
            "rooftop",
        ]:
            continue
        if not CAR_PARKS.intersects(g) or g.area < 80:
            continue
        rect = np.asarray(g.minimum_rotated_rectangle.exterior.coords)
        edges = np.diff(rect, axis=0)
        lengths = np.linalg.norm(edges, axis=1)
        i = int(np.argmax(lengths))
        normal = edges[(i + 1) % 4] / lengths[(i + 1) % 4]
        along = edges[i] / lengths[i]
        inner = g.buffer(-0.70)
        for u in np.arange(1.60, lengths[i] - 1.3, 2.74):
            for v in np.arange(3.04, lengths[(i + 1) % 4] - 2.35, 8.20):
                if RNG.random() > 0.69:
                    continue
                xz = rect[i] + u * along + v * normal
                orient = normal if RNG.random() < 0.68 else -normal
                test = LineString([xz - orient * 2.02, xz + orient * 2.02])
                if inner.contains(test):
                    park(xz, orient)
    return plants, np.array(parked)


if __name__ == "__main__":
    with (ROOT / "geo/features.pkl").open("rb") as stream:
        data = pickle.load(stream)
    plants, parked = gardens(data)
    templates = [bush(True), bush(False), broadleaf(0), broadleaf(3)]
    total = 0
    for kind, mesh in enumerate(templates, 8):
        coords = np.array(plants[kind], dtype="<f4").reshape(-1, 8)
        coords[:, 1] = height(coords[:, 0], coords[:, 2]) - 0.08
        mesh.tofile(DATA / f"tree{kind}.bin")
        coords.tofile(DATA / f"tree{kind}.inst")
        total += len(mesh) // 3 * len(coords)
        print("plant type", kind, "sites", len(coords), "triangles", len(mesh) // 3 * len(coords))
    print("total additional instanced triangles", total)
    print("parked vehicles", len(parked))
    np.save(ROOT / "life/parking.npy", parked)
