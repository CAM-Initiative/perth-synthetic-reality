"""The road layer of the drive mode: kerbs, asphalt and lane lines as triangles on the land.

collision.py gives the roads (road_runs) and the height of the land, and puts the mesh
into drive.gz. viewer.js draws the layers in the order of the buffer, kerb first, with no
depth writes, so each layer covers the one before it.
"""

import numpy as np

# One vertex: x (east), y (up) and z (south) in metres, then the colour.
VERTEX = np.dtype([("p", "<f4", 3), ("rgba", "u1", 4)])
LIFT = 0.08  # metres above the land, more than the error of a flat strip on the terrain
KERB, ASPHALT, PAINT = (150, 148, 140), (54, 56, 60), (228, 228, 218)
KERB_WIDTH = 0.3
LINE = 0.16  # the width of a lane line
DASH, PERIOD = 3.0, 12.0  # a dashed line: metres of paint, and metres from dash to dash
LANE = 3.5
STOP = 2.0  # metres from the edge of a junction to the first paint
CORNERS = 8  # the corners of the disc that fills a junction


class Path:
    """A road centre line: the distance along it and the unit vector to the left of travel
    at each point. At a bend the vector is longer, so the road keeps its width."""

    def __init__(self, points):
        points = np.asarray(points, dtype="f8")[:, :2]
        apart = np.r_[True, np.hypot(*np.diff(points, axis=0).T) > 1e-6]
        self.points = points[apart]
        step = np.diff(self.points, axis=0)
        length = np.hypot(*step.T)
        self.at = np.r_[0.0, np.cumsum(length)]
        self.length = self.at[-1]
        # Left of travel, seen from above with north up (x east, z south), is (tz, -tx).
        left = np.column_stack([step[:, 1], -step[:, 0]]) / length[:, None]
        mean = np.vstack([left[:1], left[:-1] + left[1:], left[-1:]])
        mean /= np.hypot(*mean.T)[:, None]
        near = np.vstack([left[:1], left])
        self.left = mean / np.maximum((mean * near).sum(axis=1), 0.5)[:, None]

    def band(self, left, right, start=0.0, stop=None):
        """Triangles (n, 2) for the strip from `left` to `right` metres to the left of the
        centre line, between the distances start and stop."""
        stop = self.length if stop is None else stop
        inside = self.at[(self.at > start + 1e-6) & (self.at < stop - 1e-6)]
        s = np.r_[start, inside, stop]
        centre = np.column_stack(
            [np.interp(s, self.at, self.points[:, i]) for i in (0, 1)]
        )
        side = np.column_stack([np.interp(s, self.at, self.left[:, i]) for i in (0, 1)])
        a, b = centre + side * left, centre + side * right
        quads = np.stack([a[:-1], b[:-1], b[1:], a[:-1], b[1:], a[1:]], axis=1)
        return quads.reshape(-1, 2)


def disc(centre, radius):
    angle = np.arange(CORNERS + 1) * 2 * np.pi / CORNERS
    rim = centre + radius * np.column_stack([np.cos(angle), np.sin(angle)])
    middle = np.broadcast_to(centre, (CORNERS, 2))
    return np.stack([middle, rim[:-1], rim[1:]], axis=1).reshape(-1, 2)


def lane_lines(path, road, clear_a, clear_b):
    """The lines between the lanes. A two-way road has a continuous line between its
    directions. The other lines are dashes. clear_a and clear_b are the distances
    without paint at the two ends."""
    lanes = road.get("lanes", max(1, int(road["w"] / LANE + 0.5)))
    width = road.get("travel", road["w"]) / lanes
    first, last = clear_a, path.length - clear_b
    for i in range(1, lanes):
        offset = (i - lanes / 2) * width
        sides = offset - LINE / 2, offset + LINE / 2
        if not road["oneway"] and i == lanes // 2:
            if last - first > 1:
                yield path.band(*sides, first, last)
            continue
        for start in np.arange(first, last - 1, PERIOD):
            yield path.band(*sides, start, min(start + DASH, last))


def road_mesh(roads, height):
    """The vertices of the road layer. height(points) gives the height of the land at
    points (n, 2). A node of -1 at the end of a road is a cut: no junction there."""
    paths = [Path(road["p"]) for road in roads]
    roads = [road for road, path in zip(roads, paths) if path.length >= 0.5]
    paths = [path for path in paths if path.length >= 0.5]
    nodes = {}  # node -> its point and the half width of its widest road
    for road, path in zip(roads, paths):
        for node, point in ((road["a"], path.points[0]), (road["b"], path.points[-1])):
            if node >= 0:
                reach = max(road["w"] / 2, nodes.get(node, (None, 0))[1])
                nodes[node] = (point, reach)

    def clear(node):
        return nodes[node][1] + STOP if node >= 0 else 0.0

    kerb = [
        p.band(-r["w"] / 2 - KERB_WIDTH, r["w"] / 2 + KERB_WIDTH)
        for r, p in zip(roads, paths)
    ]
    kerb += [disc(point, reach + KERB_WIDTH) for point, reach in nodes.values()]
    asphalt = [p.band(-r["w"] / 2, r["w"] / 2) for r, p in zip(roads, paths)]
    asphalt += [disc(point, reach) for point, reach in nodes.values()]
    paint = [
        line
        for road, path in zip(roads, paths)
        for line in lane_lines(path, road, clear(road["a"]), clear(road["b"]))
    ]
    layers = [
        (np.vstack(parts), colour)
        for parts, colour in ((kerb, KERB), (asphalt, ASPHALT), (paint, PAINT))
        if parts
    ]
    mesh = np.zeros(sum(len(xz) for xz, _ in layers), dtype=VERTEX)
    at = 0
    for xz, colour in layers:
        part = mesh[at : at + len(xz)]
        part["p"][:, 0], part["p"][:, 2] = xz[:, 0], xz[:, 1]
        part["p"][:, 1] = height(xz) + LIFT
        part["rgba"] = (*colour, 255)
        at += len(xz)
    return mesh
