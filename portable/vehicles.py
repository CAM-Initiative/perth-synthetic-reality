"""The stationary vehicles of the city mesh.

export.py drops the small triangles, so each vehicle is only some fragments. In drive
mode the viewer hides these fragments and draws whole cars (car.js). collision.py puts
the result into drive.gz.
"""

import numpy as np

MATTE, GLASS, PAINT = 0, 3, 13  # materials from FORMAT.md
SIDE = 0.3  # metres around the paint of a vehicle that hold its glass and its wheels
BELOW, ABOVE = 1.2, 1.2  # metres below the paint (wheels) and above it (cabin)
NEAR = 80  # metres: a parked car nearer to a road than this lies along the road
SPACE = 5.2  # metres from one parked car to the next in a row
ROOM = 4.6, 2.0  # metres that one parked car takes: along its length, across its width


def groups(cells):
    """A label for each cell (n, 2) of integers. Cells that touch, also at a corner, get
    the same label."""
    members = {}
    for i, cell in enumerate(map(tuple, cells)):
        members.setdefault(cell, []).append(i)
    label = np.full(len(cells), -1)
    count = 0
    for start in members:
        if label[members[start][0]] >= 0:
            continue
        stack = [start]
        label[members[start]] = count
        while stack:
            x, z = stack.pop()
            for near in ((x + dx, z + dz) for dx in (-1, 0, 1) for dz in (-1, 0, 1)):
                if near in members and label[members[near][0]] < 0:
                    label[members[near]] = count
                    stack.append(near)
        count += 1
    return label


def vehicle_boxes(xyz, kind):
    """The lowest and the highest corner (m, 3) of the paint of each vehicle. A vehicle is
    a group of paint triangles whose centres are in 1 m cells that touch."""
    paint = xyz[kind == PAINT]
    if not len(paint):
        return np.zeros((0, 3), "f4"), np.zeros((0, 3), "f4")
    label = groups(np.floor(paint.mean(axis=1)[:, [0, 2]]).astype(int))
    order = np.argsort(label, kind="stable")
    first = np.flatnonzero(np.r_[True, np.diff(label[order]) > 0])
    lo = np.minimum.reduceat(paint.min(axis=1)[order], first)
    hi = np.maximum.reduceat(paint.max(axis=1)[order], first)
    return lo, hi


def parked_cars(xyz, kind, roads, free):
    """Whole cars in place of the stationary vehicles that are not on a road: x, z and
    heading (m, 3). Heading 0 faces +Z. On a road the moving traffic takes their place.
    A car lies along the nearest road and faces the way of the traffic on its side.
    free(points) is true where a car can stand: not in a building, not on water."""
    lo, hi = vehicle_boxes(xyz, kind)
    a = np.array([p[:2] for road in roads for p in road["p"][:-1]], dtype="f8")
    b = np.array([p[:2] for road in roads for p in road["p"][1:]], dtype="f8")
    half = np.array([r["w"] / 2 for r in roads for _ in r["p"][1:]])
    oneway = np.array([r["oneway"] for r in roads for _ in r["p"][1:]], dtype=bool)
    cars = np.zeros((0, 3))
    for box_lo, box_hi in zip(lo.astype("f8"), hi.astype("f8")):
        centre = (box_lo + box_hi)[[0, 2]] / 2
        span = (box_hi - box_lo)[[0, 2]]
        along, turn = np.array([1.0, 0.0] if span[0] > span[1] else [0.0, 1.0]), 1
        if len(a):
            step = b - a
            t = ((centre - a) * step).sum(axis=1) / np.maximum(
                (step**2).sum(axis=1), 1e-9
            )
            to_road = a + np.clip(t, 0, 1)[:, None] * step - centre
            distance = np.hypot(*to_road.T)
            i = distance.argmin()
            if distance[i] < half[i]:
                continue
            if distance[i] < NEAR:
                along = step[i] / np.hypot(*step[i])
                # Left of travel, seen from above with north up, is (tz, -tx).
                left = to_road[i] @ (along[1], -along[0]) < 0
                turn = 1 if left or oneway[i] else -1
        count = min(max(1, round(span.max() / SPACE)), 4)
        places = centre + np.outer((np.arange(count) - (count - 1) / 2) * SPACE, along)
        heading = np.arctan2(*(along * turn))
        for place in places[free(places)]:
            apart = np.abs((cars[:, :2] - place) @ [along, (along[1], -along[0])])
            if not (apart < ROOM).all(axis=1).any():
                cars = np.vstack([cars, [*place, heading]])
    return cars


def vehicle_parts(xyz, kind):
    """True for each triangle of a vehicle: its paint, and the glass and matte triangles
    that are completely in the box around its paint."""
    parts = kind == PAINT
    lo, hi = vehicle_boxes(xyz, kind)
    lo, hi = lo - (SIDE, BELOW, SIDE), hi + (SIDE, ABOVE, SIDE)
    boxes = {}  # 1 m cell -> the vehicles whose box touches it
    for i, (a, b) in enumerate(zip(np.floor(lo).astype(int), np.floor(hi).astype(int))):
        for x in range(a[0], b[0] + 1):
            for z in range(a[2], b[2] + 1):
                boxes.setdefault((x, z), []).append(i)
    others = np.flatnonzero((kind == MATTE) | (kind == GLASS))
    cells = np.floor(xyz[others].mean(axis=1)[:, [0, 2]]).astype(int)
    for i, cell in zip(others, map(tuple, cells)):
        for box in boxes.get(cell, ()):
            if (xyz[i] >= lo[box]).all() and (xyz[i] <= hi[box]).all():
                parts[i] = True
                break
    return parts
