"""Generate plausible residential gardens from building axes and local streets."""

import math, random, pickle
from pathlib import Path
import numpy as np
import shapely
from shapely.ops import nearest_points
from terrain import height

HERE = Path(__file__).resolve().parent


def prepare(data):
    roads = [
        g
        for g, t in data["road"]
        if t.get("highway")
        in (
            "residential",
            "tertiary",
            "secondary",
            "primary",
            "unclassified",
            "living_street",
            "service",
        )
    ]
    tree = shapely.STRtree(roads)
    plots = []
    for g, t in data["building"]:
        x, z = g.centroid.coords[0]
        if not (-1400 < x < 2150 and 780 < z < 3300):
            continue
        if not 65 < g.area < 820:
            continue
        if t.get("building") not in [
            "yes",
            "house",
            "residential",
            "apartments",
            "detached",
            "semidetached_house",
            "terrace",
        ]:
            continue
        rng = random.Random(t["id"])
        center = shapely.Point(x, z)
        rd = roads[tree.nearest(center)]
        q = nearest_points(center, rd)[1]
        dist = center.distance(q)
        if dist < 5 or dist > 70:
            continue
        # Keep the street-facing axis and make a narrow backyard for each home.
        theta = math.atan2(q.y - z, q.x - x)
        r = g.minimum_rotated_rectangle
        if r.geom_type != "Polygon":
            continue
        corners = np.asarray(r.exterior.coords)[:4] - [x, z]
        edges = np.diff(np.vstack([corners, corners[0]]), axis=0)
        vec = edges[
            np.argmax(
                edges
                @ [math.cos(theta), math.sin(theta)]
                / np.maximum(0.01, np.linalg.norm(edges, axis=1))
            )
        ]
        vec /= np.linalg.norm(vec)
        perp = np.array([-vec[1], vec[0]])
        along = corners @ vec
        across = corners @ perp
        left, right = across.min() - rng.uniform(0.8, 3.8), across.max() + rng.uniform(0.8, 3.8)
        back = along.min() - rng.uniform(4.5, 12.0)
        front = min(along.max() + 18, dist - 3.35)
        if front < 4:
            continue

        def world(u, v):
            return tuple(np.array([x, z]) + vec * u + perp * v)

        parcel = [world(back, left), world(back, right), world(front, right), world(front, left)]
        driveway = [world(along.max() * 0.5, left + 2.1), world(front + 4, left + 2.1)]
        pool = None
        if rng.random() < 0.16 and along.min() - back > 6.2 and right - left > 10:
            pool = [world(back + s, left + t) for s, t in [(1, 1.5), (4.8, 1.5), (4.8, 8.5), (1, 8.5)]]
        plots.append((t["id"], parcel, driveway, pool))
    with open(HERE / "parcels.pkl", "wb") as fp:
        pickle.dump(plots, fp)
    print("Residential gardens", len(plots), flush=True)


def add_fences(w):
    plots = pickle.load(open(HERE / "parcels.pkl", "rb"))
    arrays = np.array([p for _, p, _, _ in plots])
    h = height(arrays[:, :, 0], arrays[:, :, 1])
    for (uid, pts, drive, pool), base in zip(plots, h):
        rng = random.Random(uid)
        wall = rng.choice(
            [
                (0.62, 0.58, 0.51),
                (0.52, 0.52, 0.48),
                (0.68, 0.66, 0.63),
                (0.48, 0.41, 0.35),
                (0.33, 0.38, 0.30),
            ]
        )
        for i, j in [(0, 1), (1, 2), (3, 0)]:
            a, b = pts[i], pts[j]
            dx, dz = b[0] - a[0], b[1] - a[1]
            L = math.hypot(dx, dz)
            if L < 0.4:
                continue
            high = rng.uniform(1.16, 1.88)
            w.quad(
                (a[0], base[i] - 0.45, a[1]),
                (b[0], base[j] - 0.45, b[1]),
                (b[0], base[j] + high, b[1]),
                (a[0], base[i] + high, a[1]),
                (dz / L, 0, -dx / L),
                wall,
            )
            if rng.random() < 0.4:
                for k in (i, j):
                    w.box(pts[k][0], pts[k][1], base[k] - 0.25, 0.23, 0.23, high + 0.4, wall)
        if pool:
            y = height(*np.asarray(pool).T)
            w.quad(*[(p[0], Y + 0.16, p[1]) for p, Y in zip(pool, y)], (0, 1, 0), (0.21, 0.51, 0.58), 3)


if __name__ == "__main__":
    d = pickle.load(open(HERE / "features.pkl", "rb"))
    d["building"] += pickle.load(open(HERE / "fill.pkl", "rb"))
    prepare(d)
