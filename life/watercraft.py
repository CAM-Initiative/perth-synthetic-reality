from math import pi, sin, cos, hypot
from pathlib import Path
import numpy as np
import pickle
import shapely
from meshes import Mesh, place, scaled, WHITE, CREAM, SILVER, DARK, GLASS, RED, GREEN, BLUE, WARM

DATA = Path(__file__).resolve().parents[1] / "data"


def hull(m, x, beam, length, freeboard, paint, catamaran=False):
    stations = [
        (-0.5, 0.85),
        (-0.40, 0.98),
        (-0.23, 1.0),
        (0.15, 1.0),
        (0.30, 0.95),
        (0.41, 0.72),
        (0.47, 0.43),
        (0.50, 0.045),
    ]
    if catamaran:
        stations = [
            (-0.5, 0.68),
            (-0.43, 0.93),
            (-0.35, 1.0),
            (0.32, 1.0),
            (0.4, 0.93),
            (0.48, 0.49),
            (0.50, 0.085),
        ]
    rails = []
    for f, breadth in stations:
        lift = max(f - 0.20, 0) * 0.7 * freeboard
        rails.append(
            [
                [(x + i * beam * 0.5 * breadth * k, y + lift * max(y, 0), length * f) for i in (-1, 1)]
                for y, k in [
                    (-0.4, 0.57),
                    (0.08, 0.76),
                    (0.16, 0.80),
                    (0.94 * freeboard, 0.99),
                    (freeboard, 1),
                ]
            ]
        )
    for p, q in zip(rails, rails[1:]):
        for j, (color, mat) in enumerate([(DARK, 0), (BLUE, 0), (paint, 0), (SILVER, 9)]):
            for i in (0, 1):
                m.quad(p[j][i], q[j][i], q[j + 1][i], p[j + 1][i], color, mat, outward=(2 * i - 1, 0, 0))
        m.quad(*p[-1], q[-1][1], q[-1][0], CREAM, outward=(0, 1, 0))
    for p, sign in ((rails[0], -1), (rails[-1], 1)):
        for a, b in zip(p, p[1:]):
            m.quad(*a, b[1], b[0], paint, outward=(0, 0, sign))


def transit():
    m = Mesh()
    for i in [-1, 1]:
        hull(m, i * 1.88, 1.68, 21.7, 1.11, GREEN, True)
    m.box(0, 1.05, 0, 5.4, 0.42, 20.75, WHITE)
    m.box(0, 1.36, 0, 5.5, 0.18, 20.48, GREEN)
    m.box(0, 1.76, 0, 5.11, 0.84, 18.9, WHITE)
    m.box(0, 2.65, 0, 5.025, 1.24, 18.85, GLASS, 3, top_scale=0.955)
    m.box(0, 3.32, 0, 5.44, 0.25, 19.12, WHITE)
    m.box(0, 3.475, 0, 5.45, 0.094, 19.05, GREEN)
    m.box(0, 3.56, 0, 5.37, 0.115, 18.93, CREAM)
    m.box(0, 3.88, 0.35, 3.55, 0.66, 3.76, WHITE)
    m.box(0, 4.54, 0.35, 3.63, 0.81, 3.91, GLASS, 3, top_scale=1.08)
    m.box(0, 5.03, 0.35, 4.03, 0.19, 4.4, WHITE)
    m.box(0, 5.22, 0.42, 1.31, 0.22, 1.22, SILVER)
    m.tube((0, 5.21, 0.4), (0, 6.99, 0.4), 0.074, SILVER, 9)
    m.box(0, 6.61, 0.4, 0.91, 0.075, 0.08, SILVER)
    m.box(0, 7.0, 0.4, 0.10, 0.18, 0.1, RED, 7, 1)
    for i in [-1, 1]:
        for z in [-8.7, -7.4, -6.0, -4.6, -3.2, -1.8, -0.4, 1.0, 2.4, 3.8, 5.2, 6.6, 8.0, 9.1]:
            m.box(2.477 * i, 2.63, z, 0.075, 1.247, 0.063, WHITE)
        for z in [-7.7, 7.7]:
            m.box(i * 2.543, 2.29, z, 0.062, 1.91, 1.08, GREEN)
            m.box(i * 2.578, 2.65, z, 0.023, 1.11, 0.91, GLASS, 3)
        for z in [-8.22, -5.36, -3.28, 4.32, 6.18, 8.22]:
            m.box(i * 1.02, 3.71, z, 0.82, 0.20, 1.24, SILVER)
            m.box(i * 1.02, 3.823, z, 0.69, 0.022, 1.00, DARK)
        for k in [-1, 1]:
            m.box(i * 1.91, 1.68, 10.19 * k, 0.42, 0.37, 0.08, WARM, 7, 3.0)
            m.box(i * 2.44, 1.57, 9.93 * k, 0.22, 0.67, 0.44, DARK)
            m.box(i * 1.05, 2.67, 9.258 * k, 0.074, 1.28, 0.145, WHITE)
        for k in range(-4, 5):
            m.box(2.682 * i, 1.19, k * 1.97, 0.135, 0.22, 0.80, DARK)
        m.tube((i * 2.61, 1.49, -10.05), (i * 2.61, 2.22, -10.05), 0.029, SILVER, 9, 4)
        m.tube((i * 2.61, 1.49, 10.05), (i * 2.61, 2.22, 10.05), 0.029, SILVER, 9, 4)
        m.tube((-2.61, 2.22, i * 10.05), (2.61, 2.22, i * 10.05), 0.029, SILVER, 9, 4)
    return m.array()


def cruiser(paint, yacht=False):
    m = Mesh()
    hull(m, 0, 3.92, 12.6, 1.00, paint)
    m.box(0, 1.05, -0.65, 3.41, 0.4, 7.4, WHITE, top_scale=0.93)
    m.box(0, 1.58, -0.30, 3.17, 0.83, 6.25, GLASS, 3, top_scale=0.8, tilt=-0.5)
    m.box(0, 2.05, -0.80, 2.86, 0.12, 5.22, WHITE)
    m.box(0, 1.17, -5.32, 3.17, 0.24, 1.33, CREAM)
    m.box(0, 1.22, 3.98, 1.35, 0.1, 1.13, SILVER)
    for side in [-1, 1]:
        m.box(side * 1.61, 1.29, -3.08, 0.12, 0.59, 3.75, WHITE)
        m.box(side * 1.44, 1.79, -0.69, 0.12, 1.23, 0.13, WHITE)
        m.box(side * 1.17, 1.75, -2.9, 0.09, 1.02, 0.11, WHITE)
        m.box(0.76 * side, 0.41, -6.1, 0.48, 0.78, 0.67, DARK)
        m.box(1.46 * side, 1.44, -4.91, 0.15, 0.12, 0.11, RED if side < 0 else GREEN, 7, 1.5)
        for z in np.arange(-2.4, 3.7, 1.28):
            m.tube((1.81 * side, 1, z), (1.81 * side, 1.47, z), 0.029, SILVER, 9, 4)
        m.tube((1.81 * side, 1.47, -2.4), (1.81 * side, 1.47, 2.76), 0.029, SILVER, 9, 4)
        m.tube((1.81 * side, 1.47, 2.76), (0.09 * side, 1.49, 6.1), 0.029, SILVER, 9, 4)
    if yacht:
        m.tube((0, 1.95, 0.56), (0, 15.9, 0.56), 0.092, SILVER, 9, 6, 0.5)
        m.tube((0, 2.57, 0.56), (-1.33, 2.57, -4.68), 0.078, SILVER, 9)
        for end, high, bulge in [(-4.68, 15.3, -0.92), (5.91, 13.8, -0.73)]:

            def canvas(u, v):
                return (
                    -1.33 * u * (1 - v) + bulge * sin(pi * u) * (1 - v),
                    2.67 + v * (high - 2.67),
                    0.56 + u * (1 - v) * (end - 0.56),
                )

            for i in range(7):
                for j in range(6):
                    pts = [
                        canvas(u / 7, v / 6) for u, v in [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
                    ]
                    m.quad(*pts, scaled(WHITE, 0.95 if j % 2 else 1), outward=(1, 0, 0))
    else:
        m.box(0, 2.21, -1.63, 1.14, 0.25, 1.02, SILVER)
        m.tube((0, 2.18, -1.12), (0, 3.05, -1.44), 0.061, WHITE)
        m.box(0, 3.09, -1.44, 0.69, 0.12, 0.28, WHITE)
    return m.array()


def boats():
    rng = np.random.default_rng(142)
    meshes = []
    wakes = []

    def vessel(mesh, x, z, vx, vz, beam, length, scale=1.0, heading=None):
        head = heading if heading is not None else (vx, vz)
        meshes.append(place(mesh, (x, 0, z), head, (vx, 0, vz), scale))
        speed = hypot(vx, vz)
        if speed:
            wakes.append(
                (
                    x - vx / speed * length * 0.5 * scale,
                    z - vz / speed * length * 0.5 * scale,
                    vx,
                    vz,
                    beam * scale,
                )
            )

    ferries = transit()
    white = cruiser(WHITE)
    blue = cruiser(BLUE)
    sail = cruiser(WHITE, True)
    vessel(ferries, -34, 854, 0.69, -4.15, 5.50, 21.7)
    vessel(ferries, 86, 119, -0.62, 3.32, 5.50, 21.7)
    vessel(blue, 340, 530, -4.6, -1.65, 3.92, 12.6, 0.89)
    vessel(white, -443, 475, 4.15, 0.57, 3.92, 12.6, 0.72)
    vessel(white, 311, 1088, 3.34, -2.1, 3.92, 12.6, 0.78)
    vessel(blue, -325, 797, 3.6, -2.8, 3.92, 12.6, 1.15)
    vessel(sail, 488, 396, -1.25, -0.56, 3.92, 12.6, 1.1)
    vessel(sail, -239, 353, 1.48, -0.68, 3.92, 12.6, 0.86)
    vessel(sail, 179, 743, 1.35, 0.31, 3.92, 12.6, 0.92)
    vessel(sail, 880, 610, -1.10, 1.1, 3.92, 12.6, 0.91)
    vessel(white, 1255, 555, -4.0, 0.72, 3.92, 12.6, 1.5)
    vessel(blue, -1310, 720, -4, 1.7, 3.92, 12.6, 0.97)
    vessel(sail, -2230, 1710, -1.4, 0.6, 3.92, 12.6, 1.12)
    vessel(sail, -1120, 1085, 1, 1.3, 3.92, 12.6, 0.91)
    vessel(white, -1250, 1590, 0.2, 1.8, 3.92, 12.6, 0.82)
    vessel(sail, 1770, 945, -1.2, 1.6, 3.92, 12.6, 0.96)
    vessel(blue, 1860, 1010, -0.8, 1.1, 3.92, 12.6, 0.81)
    geo = DATA.parent / "geo"
    river = shapely.from_wkb((geo / "river.wkb").read_bytes())
    with (geo / "features.pkl").open("rb") as file:
        features = pickle.load(file)
    piers = shapely.union_all([g for g, t in features["other"] if t.get("man_made") == "pier"])
    moorings = []

    def moor(x, z, scale):
        # Test both berth ends against the actual river and piers.
        dx, dz = 2.25 * scale, -5.89 * scale
        footprint = shapely.LineString([(x - dx, z - dz), (x + dx, z + dz)]).buffer(
            1.97 * scale, cap_style="flat"
        )
        if (
            river.contains(footprint)
            and not piers.intersects(footprint)
            and not any(footprint.intersects(p) for p in moorings)
        ):
            moorings.append(footprint)
            vessel(white if rng.random() < 0.69 else blue, x, z, 0, 0, 3.92, 12.6, scale, (-0.36, 0.93))

    for end_x, end_z in [(184, 24), (221, 43), (258, 54), (299, 61), (341, 56)]:
        for sign in [-1, 1]:
            for d in [11, 31, 52]:
                x, z = end_x + 0.36 * d + sign * 8.4, end_z - 0.93 * d + sign * 3.24
                if rng.uniform() < 0.78:
                    moor(x, z, rng.uniform(0.78, 1.45))
    for x, z in [(101, -181), (111, -204), (128, -239), (212, -190), (199, -169)]:
        moor(x, z, 0.81)
    for x, z, vx, vz, beam in wakes:
        route = shapely.LineString([(x, z), (x + vx * 40, z + vz * 40)])
        assert river.contains(route.buffer(beam * 1.4)), (x, z, vx, vz)
    with (DATA / "wakes.txt").open("w") as out:
        for wake in wakes:
            out.write(" ".join(f"{i:.4f}" for i in wake) + "\n")
    print(f"{len(meshes)} vessels, {len(wakes)} wakes")
    return np.concatenate(meshes)


if __name__ == "__main__":
    print("Run life/streets.py to build ships and traffic together.")
