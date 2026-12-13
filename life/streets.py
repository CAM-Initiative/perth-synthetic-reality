"""Generate deterministic road traffic, street lights and watercraft."""

import pickle
import os
import sys
from pathlib import Path
import numpy as np
import shapely
from meshes import Mesh, place, scaled, WHITE, SILVER, DARK, GLASS, RED, GREEN, BLUE, WARM
from watercraft import boats, DATA

sys.path.insert(0, str(DATA.parent / "geo"))
from terrain import height, narrows_height

RNG = np.random.default_rng(32242)
PAINT = [
    WHITE,
    WHITE,
    WHITE,
    (0.69, 0.71, 0.72),
    SILVER,
    (0.29, 0.315, 0.32),
    DARK,
    DARK,
    (0.70, 0.055, 0.035),
    (0.31, 0.43, 0.55),
    (0.10, 0.16, 0.27),
    (0.27, 0.22, 0.17),
    (0.91, 0.88, 0.81),
    (0.48, 0.51, 0.52),
    (0.075, 0.078, 0.086),
]


def vehicle(kind, color):
    m = Mesh()
    if kind == "bus":
        w, length, top = 2.45, 11.4, 3.2
        m.box(0, 0.76, 0, w, 1.26, length, WHITE, 13, base=False)
        m.box(0, 1.95, 0, w, 1.38, length, GLASS, 3, base=False)
        m.box(0, 2.80, 0, w, 0.47, length, WHITE, 13, base=False)
        m.box(0, 3.14, -1.12, 1.6, 0.25, 4.21, SILVER, base=False)
        m.box(0, 1.19, 0, w + 0.035, 0.37, length + 0.03, GREEN, 13, base=False)
        for i in [-1, 1]:
            for j in range(-4, 5, 2):
                m.box(i * w * 0.5, 2.0, j, 0.035, 1.32, 0.067, DARK, base=False)
    else:
        w, length, top = {
            "saloon": (1.81, 4.63, 1.42),
            "wagon": (1.97, 4.84, 1.72),
            "compact": (1.72, 3.94, 1.45),
            "van": (2.01, 5.31, 2.32),
        }[kind]
        m.box(0, 0.31, 0, w * 0.94, 0.48, length * 0.87, DARK, base=False)
        m.box(0, 0.642, 0, w, 0.71, length, color, 13, top_scale=0.973, base=False)
        if kind == "van":
            m.box(0, 1.45, -0.54, w * 0.96, 1.38, length * 0.77, color, 13, top_scale=0.95, base=False)
            m.box(0, 1.44, 1.42, w * 0.98, 1.16, 1.71, GLASS, 3, top_scale=0.80, tilt=-0.32, base=False)
            m.box(0, 2.074, 1.09, w * 0.88, 0.14, 1.64, color, 13, base=False)
        else:
            depth = length * (0.73 if kind == "saloon" else 0.81)
            scale = 0.64 if kind == "saloon" else 0.76
            m.box(
                0,
                (top + 0.81) * 0.5,
                -0.18,
                w * 0.94,
                top - 0.89,
                depth,
                GLASS,
                3,
                top_scale=scale,
                tilt=-0.12,
                base=False,
            )
            m.box(
                0,
                top - 0.018,
                -0.30,
                w * scale,
                0.10,
                depth * scale,
                color,
                13,
                top_scale=0.92,
                base=False,
            )
    for sign in (-1, 1):
        x = sign * w * 0.346
        # Thin light faces, slightly wrapped onto the bodywork.
        for side, tint, power in ((1, WARM, 12.0), (-1, RED, 3.7)):
            z = side * length * 0.5
            m.quad(
                (x - 0.20, 0.56, z + 0.025 * side),
                (x + 0.2, 0.56, z + 0.025 * side),
                (x + 0.2, 0.81, z + 0.002 * side),
                (x - 0.20, 0.81, z + 0.002 * side),
                tint,
                7,
                power,
                (0, 0, side),
            )
            m.quad(
                (x - 0.20, 0.81, z + 0.002 * side),
                (x + 0.2, 0.81, z + 0.002 * side),
                (x + 0.2, 1.004, z - 0.172 * side),
                (x - 0.2, 1.004, z - 0.172 * side),
                tint,
                7,
                power,
                (0, 1, 0),
            )
        for z in (-0.308 * length, 0.30 * length):
            m.box(sign * w * 0.46, 0.30, z, 0.21, 0.59, 0.60, DARK, base=False)
    return m.array()


def luminaire():
    m = Mesh()
    steel = (0.36, 0.37, 0.35)
    m.tube((0, -0.32, 0), (0, 7.6, 0), 0.095, steel, 9, 5, 0.57)
    m.tube((0, 7.4, 0), (1.67, 7.83, 0), 0.066, steel, 9, 4, 0.74)
    m.box(1.66, 7.79, 0, 0.71, 0.17, 0.35, steel, 9)
    m.box(1.67, 7.65, 0, 0.59, 0.17, 0.32, WARM, 7, 9)
    return m.array()


def road_segments(features):
    starts = []
    ends = []
    classes = []
    groups = []
    directions = []
    for g, t in features["road"]:
        kind = t.get("highway")
        if kind not in (
            "primary",
            "trunk",
            "motorway",
            "secondary",
            "tertiary",
            "residential",
            "unclassified",
            "motorway_link",
        ):
            continue
        if (
            "tunnel" in t
            or t.get("access") in ["no", "private"]
            or "bridge" in t
            or t.get("area") == "yes"
        ):
            continue
        x, z, X, Z = g.bounds
        if x > 2600 or X < -2750 or z > 2880 or Z < -2500:
            continue
        oneway = t.get("oneway") in ["yes", "1", "-1"] or kind in ["motorway", "motorway_link"]
        default = 3 if kind == "motorway" else 1 if kind == "motorway_link" else 2
        num = t.get("lanes", str(default)).split(";")[0]
        lanes = min(5, max(1, int(num))) if num.isdigit() else default
        if not oneway:
            lanes = max(2, lanes)
        coords = np.asarray(g.simplify(0.67).coords)
        if t.get("oneway") == "-1":
            coords = coords[::-1]
        for a, b in zip(coords, coords[1:]):
            if np.linalg.norm(b - a) < 27:
                continue
            starts.append(a)
            ends.append(b)
            classes.append(kind)
            groups.append(lanes)
            directions.append(oneway)
    return np.array(starts), np.array(ends), classes, groups, directions


def traffic(features):
    car_meshes = []
    for i, c in enumerate(PAINT):
        for kind in ["saloon", "wagon", "compact"]:
            car_meshes.append(vehicle(kind, c))
    car_meshes.extend([vehicle("van", WHITE), vehicle("van", SILVER), vehicle("bus", WHITE)])
    lamp = luminaire()
    a, b, classes, groups, oneways = road_segments(features)
    lamp_sites = []
    records = []
    for p, q, kind, n, oneway in zip(a, b, classes, groups, oneways):
        road = q - p
        length = np.linalg.norm(road)
        f = road / length
        # Looking south, driving left corresponds to east. The same transform
        # handles the northbound carriageway by reversing the tangent.
        left = np.array([f[1], -f[0]])
        city = abs(p[0]) < 1240 and -1480 < p[1] < 80
        quiet = kind in ["unclassified", "residential"]
        highway = kind in ["motorway", "motorway_link", "trunk"]
        if not quiet and (city or highway or abs(p[0]) < 730):
            for j, u in enumerate(np.arange(16, length - 8, 38)):
                sign = -1 if j % 2 else 1
                pos = p + f * u + sign * left * (n * 1.64 + 1.21)
                lamp_sites.append((*pos, *(-sign * f)))
        for lane in range(n):
            rev = not oneway and lane < n * 0.5
            d = -f if rev else f
            lane_start = (q if rev else p) + left * ((lane - (n - 1) * 0.5) * 3.22)
            spacing = 183 if quiet else 67 if highway else 73 if city else 112
            count = min(int(length / 13), RNG.poisson(length / spacing))
            if not count:
                continue
            gap = RNG.uniform(10.0, 16.0) if city else RNG.uniform(14.0, 23.0)
            count = min(count, max(1, int((length - 11) / gap)))
            travel = min(length - 13 - (count - 1) * gap, 40 * (15 if highway else 8))
            if travel < 1:
                continue
            travel *= RNG.uniform(0.68, 0.985)
            offset = RNG.uniform(5, max(5, length - 6 - travel - (count - 1) * gap))
            for k in range(count):
                start = lane_start + d * (offset + gap * k)
                if not (-2750 < start[0] < 2600 and -2500 < start[1] < 2880):
                    continue
                vehicle_id = int(RNG.integers(0, len(car_meshes) - (1 if quiet or travel < 19 else 0)))
                records.append((*start, *d, travel, vehicle_id))
    positions = np.asarray(records)
    x, z, dx, dz, sizes, ids = positions.T
    # A linear drift is only used where road elevation stays close to its chord.
    # For steeper or uneven approaches shorten the travel, then stop at the lay-by.
    sample = np.linspace(0, 1, 9)[None, :]
    for _ in range(5):
        progress = sample * sizes[:, None]
        elev = height(x[:, None] + dx[:, None] * progress, z[:, None] + dz[:, None] * progress)
        low = elev[:, 0]
        high = elev[:, -1]
        error = np.max(np.abs(elev - low[:, None] - (high - low)[:, None] * sample), axis=1)
        if not np.any(error > 0.23):
            break
        sizes[error > 0.23] *= 0.57
    water = shapely.from_wkb((DATA.parent / "geo/river.wkb").read_bytes())
    shapely.prepare(water)
    allowed = ~shapely.contains_xy(
        water, x[:, None] + dx[:, None] * progress, z[:, None] + dz[:, None] * progress
    ).any(axis=1)
    meshes = []
    moving = 0
    for i in np.flatnonzero(allowed):
        distance = sizes[i] if sizes[i] > 8 and error[i] < 0.30 else 0.0
        speed = distance / 40
        y_rate = (high[i] - low[i]) / 40 if speed > 0 else 0
        moving += int(speed > 0)
        v = (dx[i] * speed, y_rate, dz[i] * speed)
        meshes.append(place(car_meshes[int(ids[i])], (x[i], low[i] + 0.025, z[i]), (dx[i], dz[i]), v))
    print(f"{len(meshes)} street vehicles ({moving} moving)")
    sites = np.asarray(lamp_sites)
    x, z, dx, dz = sites.T
    y = height(x, z)
    good = ~shapely.contains_xy(water, x, z)
    for i in np.flatnonzero(good):
        meshes.append(place(lamp, (x[i], y[i], z[i]), (dx[i], dz[i])))
    print(f"{good.sum()} streetlamps")
    # Two independent five-lane carriageways with a separate central rail corridor.
    bridge_count = 0
    for start, end in [
        ((-806.737, 543.217), (-750.831, 188.801)),
        ((-714.656, 194.468), (-770.411, 549.094)),
    ]:
        p, q = np.asarray(start), np.asarray(end)
        d = (q - p) / np.linalg.norm(q - p)
        left = np.array([d[1], -d[0]])
        for lane in range(5):
            n = RNG.integers(6, 10)
            speed = RNG.uniform(15.0, 20.0)
            for j in range(n):
                # Pack a common centre-z alongside the velocity. The vertex shader
                # wraps each car rigidly and re-evaluates its deck height every frame.
                z0 = 200 + 340 * (j + RNG.uniform(0.1, 0.90)) / n
                line_start = p + left * (lane - 2) * 3.42
                pos = line_start + d * ((z0 - line_start[1]) / d[1])
                y0 = narrows_height(*pos) + 0.06
                v = (d[0] * speed, 1000.0 + z0, d[1] * speed)
                meshes.append(
                    place(car_meshes[RNG.integers(0, len(car_meshes))], (pos[0], y0, pos[1]), d, v)
                )
                bridge_count += 1
    print(f"{bridge_count} vehicles on the Narrows")
    parked = np.load(DATA.parent / "life/parking.npy")
    levels = height(parked[:, 0], parked[:, 1])
    for (x, z, dx, dz), y in zip(parked, levels):
        car = car_meshes[RNG.integers(0, len(car_meshes) - 1)]
        instance = place(car, (x, y + 0.035, z), (dx, dz), scale=RNG.uniform(0.92, 1.01))
        meshes.append(instance)
    print(f"{len(parked)} parked vehicles")
    return np.concatenate(meshes)


if __name__ == "__main__":
    with (DATA.parent / "geo/features.pkl").open("rb") as f:
        features = pickle.load(f)
    fleet = boats()
    cars = traffic(features)
    print("life triangles", len(fleet) // 3, "vessels +", len(cars) // 3, "streets")
    with (DATA / "life.tmp").open("wb") as f:
        fleet.tofile(f)
        cars.tofile(f)
    os.replace(DATA / "life.tmp", DATA / "life.bin")
