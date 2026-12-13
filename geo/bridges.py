"""Swan decks from OSM carriageway centrelines and a dedicated Narrows viaduct."""

import json, math
import numpy as np
import shapely
from mesh import ROOT
from terrain import narrows_height, height


def viaduct(w, line, width, lanes, narrows=False, rail=False):
    pts = np.array(line.segmentize(9).coords)
    delta = np.gradient(pts, axis=0)
    norm = np.stack([delta[:, 1], -delta[:, 0]], axis=1)
    norm /= np.linalg.norm(norm, axis=1)[:, None]
    dist = np.r_[0, np.cumsum(np.linalg.norm(np.diff(pts, axis=0), axis=1))]
    if narrows:
        y = narrows_height(*pts.T)
    else:
        y = np.linspace(float(height(*pts[0])) + 0.4, float(height(*pts[-1])) + 0.4, len(pts))
        y += np.sin(np.pi * dist / dist[-1]) * min(4.7, dist[-1] / 28.0)

    def at(i, u, v):
        x, z = pts[i] + norm[i] * u
        return (x, float(y[i]) + v, z)

    def stripe(i, u, v, a, b, col, mat=0, normal=(0, 1, 0)):
        w.quad(at(i, u, a), at(i, v, b), at(i + 1, v, b), at(i + 1, u, a), normal, col, mat)

    for i in range(len(pts) - 1):
        stripe(i, -width / 2, width / 2, 0, 0, (0.32, 0.316, 0.30) if lanes else (0.56, 0.54, 0.50), 8)
        for sign in [-1, 1]:
            edge = sign * width / 2
            normal = (sign * norm[i, 0], 0, sign * norm[i, 1])
            stripe(i, edge, edge, -1.28, 0.55, (0.70, 0.68, 0.63), 0, normal)
            stripe(i, edge, edge - sign * 0.39, 0.56, 0.56, (0.80, 0.79, 0.76))
            stripe(i, edge, edge, 0.72, 0.83, (0.57, 0.58, 0.57), 9, normal)
            if narrows:
                stripe(
                    i,
                    edge - 0.46 * sign,
                    edge - 0.46 * sign,
                    -2.32,
                    -1.26,
                    (0.38, 0.36, 0.33),
                    0,
                    normal,
                )
                if lanes and i % 5 == 0:
                    x, b, z = at(i, edge, 0)
                    w.box(x, z, b, 0.12, 0.12, 8.55, (0.58, 0.59, 0.565), 9)
                    w.box(x, z, b + 8.5, 0.72, 0.32, 0.14, (0.76, 0.76, 0.70), 7)
        if lanes:
            for j in range(lanes + 1):
                if j not in [0, lanes] and i % 2 == 0:
                    continue
                d = (width - 1.6) * (j / lanes - 0.5)
                stripe(i, d - 0.085, d + 0.085, 0.045, 0.045, (0.72, 0.71, 0.65), 12)
        if rail:
            for u in [-3.45, -1.98, 1.98, 3.45]:
                stripe(i, u - 0.08, u + 0.08, 0.125, 0.125, (0.31, 0.32, 0.32), 9)
    for s in np.arange(42, dist[-1] - 15, 73 if narrows else 41):
        i = np.searchsorted(dist, s)
        angle = math.atan2(norm[i, 1], norm[i, 0])
        x, h, z = at(i, 0, 0)
        w.box(x, z, h - 3.1, width * 0.94, 3.2, 1.83, (0.56, 0.54, 0.5), 0, angle)
        for u in [-0.28, 0.28]:
            x, h, z = at(i, u * width, 0)
            w.box(x, z, -1, width * 0.24, 2.65, max(1.0, h - 2.0), (0.53, 0.515, 0.49), 0, angle)


def bridges(w, data):
    water = shapely.from_wkb((ROOT / "geo/river.wkb").read_bytes())
    exclude = set(json.loads((ROOT / "landmarks/exclude.json").read_text()))
    for start, end, width, lanes in [
        ((-751.0, 189), (-807.0, 543), 23, 5),
        ((-715.0, 194), (-770.0, 549), 23, 5),
        ((-734.0, 192), (-790.0, 546), 11.6, 0),
    ]:
        viaduct(w, shapely.LineString([start, end]), width, lanes, True, lanes == 0)
    for g, t in data["road"]:
        if (
            t["id"] in exclude
            or t.get("bridge", "no") == "no"
            or not water.intersects(g)
            or g.length < 15
        ):
            continue
        x, z = g.centroid.coords[0]
        if -870 < x < -650 and 130 < z < 620:
            continue
        if -540 < x < 1000 and -460 < z < 250:
            continue
        lanes = int(t["lanes"]) if t.get("lanes", "").isdigit() else 0
        width = 3.4 * lanes + 1.9 if lanes else 4.3
        viaduct(w, g, width, lanes)
