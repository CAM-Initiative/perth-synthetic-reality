"""Write the drive-mode data from the portable city mesh.

drive.gz holds a grid of blocked cells (buildings, the river, the haze beyond the
detailed city) and the height of the road surface. minimap.jpg is the ground atlas
with the water and the buildings drawn on it. Both come from city.gz and ground.jpg,
so this step needs no other input.
"""

import gzip
import hashlib
import json
import struct
from dataclasses import dataclass
from functools import reduce
from pathlib import Path

import numpy as np
from road_mesh import road_mesh
from vehicles import parked_cars, vehicle_parts

HERE = Path(__file__).resolve().parent
TERRAIN, DECK = 5, 8  # FORMAT.md: land-cover atlas, bridge asphalt
# Walls, glazing, roofs and metal. Foliage, lights, paint and vehicles never block.
SOLID = (0, 1, 2, 3, 4, 9, 10)
CLEARANCE = 0.6  # metres; a solid surface this far above the road blocks the car
HEIGHT_STEP = 4  # one height cell covers 4 x 4 collision cells
HEIGHT_SCALE = 64  # heights are stored in 1/64 m, the vertical grid of the mesh
ROAD_STEP = (
    12  # metres between the points of a road, so its surface follows the terrain
)
CIVIC_ORIGIN = (-355, 80, 1456)  # export.py


@dataclass(frozen=True)
class Grid:
    x_left: float
    z_top: float
    cols: int
    rows: int
    res: float
    centre: tuple[float, float]
    radius: float


# export.py keeps the detailed buildings within 2460 m of (0, -200).
CITY = Grid(
    x_left=-2400,
    z_top=-2600,
    cols=4800,
    rows=4800,
    res=1.0,
    centre=(0, -200),
    radius=2400,
)
# The Esplanade, north of Elizabeth Quay: x, z and heading. The repository has no road
# lines, so the point comes from the map image. Heading 0 faces +Z (south).
START = (180.0, -417.0, 1.32)
MAP_SCALE = 2  # minimap.jpg has one pixel for 2 x 2 collision cells


def load(path):
    """Triangle corners in metres (n, 3, 3) and material kinds (n,), decoded as in shaders.js."""
    with gzip.open(path, "rb") as stream:
        mesh = np.frombuffer(stream.read(), dtype="<i2").reshape(-1, 3, 8)
    tag = mesh[:, 0, 3]
    xyz = mesh[:, :, :3] / np.array([8, 64, 8], dtype="f4")
    civic = (tag & 16) != 0
    xyz[civic] = mesh[civic, :, :3] / np.float32(256) + np.array(
        CIVIC_ORIGIN, dtype="f4"
    )
    return xyz.astype("f4"), tag & 15


def cover(p, rows, cols, chunk=1 << 22):
    """Find the cell centres inside each triangle. p is (n, 3, 2) in cells: column, row.
    Yields (triangle, row, column, w1, w2) arrays, where w1 and w2 are the barycentric
    weights of the second and third corners."""
    a, e1, e2 = p[:, 0], p[:, 1] - p[:, 0], p[:, 2] - p[:, 0]
    det = e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]
    lo = np.maximum(np.ceil(p.min(1) - 0.5), 0).astype(int)
    hi = np.minimum(np.floor(p.max(1) - 0.5), [cols - 1, rows - 1]).astype(int)
    span = hi - lo + 1
    usable = (np.abs(det) > 1e-9) & (span.min(1) > 0)
    side = 1 << np.ceil(np.log2(np.maximum(span.max(1), 1))).astype(int)
    for s in np.unique(side[usable]):
        triangles = np.flatnonzero(usable & (side == s))
        offsets = np.stack(np.meshgrid(np.arange(s), np.arange(s)), -1).reshape(-1, 2)
        step = max(1, chunk // (s * s))
        for i in range(0, len(triangles), step):
            t = triangles[i : i + step]
            cell = lo[t, None] + offsets
            q = cell + 0.5 - a[t, None]
            w1 = (q[..., 0] * e2[t, None, 1] - q[..., 1] * e2[t, None, 0]) / det[
                t, None
            ]
            w2 = (e1[t, None, 0] * q[..., 1] - e1[t, None, 1] * q[..., 0]) / det[
                t, None
            ]
            inside = (
                (w1 >= 0) & (w2 >= 0) & (w1 + w2 <= 1) & (cell <= hi[t, None]).all(-1)
            )
            m, k = np.nonzero(inside)
            yield t[m], cell[m, k, 1], cell[m, k, 0], w1[m, k], w2[m, k]


def top(xyz, grid):
    """The highest point of the triangles over each cell centre. -inf where there is none."""
    out = np.full((grid.rows, grid.cols), -np.inf, dtype="f4")
    p = (xyz[:, :, ::2].astype("f8") - [grid.x_left, grid.z_top]) / grid.res
    y = xyz[:, :, 1]
    for t, row, col, w1, w2 in cover(p, grid.rows, grid.cols):
        np.maximum.at(
            out,
            (row, col),
            y[t, 0] + w1 * (y[t, 1] - y[t, 0]) + w2 * (y[t, 2] - y[t, 0]),
        )
    return out


def around(cells, combine, fill):
    """Combine each cell with its eight neighbours."""
    padded = np.pad(cells, 1, constant_values=fill)
    rows, cols = cells.shape
    return reduce(
        combine,
        (padded[r : r + rows, c : c + cols] for r in range(3) for c in range(3)),
    )


def opened(mask):
    """Remove everything narrower than three cells: vehicles, posts, kerbs and railings."""
    return around(around(mask, np.logical_and, False), np.logical_or, False)


def coarse_heights(road):
    """Mean road height in each block of HEIGHT_STEP cells. Blocks with no road (open
    water) take the height of the blocks beside them, so the shore stays level."""
    n = HEIGHT_STEP
    blocks = (
        road.reshape(road.shape[0] // n, n, road.shape[1] // n, n)
        .swapaxes(1, 2)
        .reshape(-1, n * n)
    )
    known = np.isfinite(blocks)
    count = known.sum(1)
    total = np.where(known, blocks, 0).sum(1, dtype="f8")
    shape = (road.shape[0] // n, road.shape[1] // n)
    height = np.where(count > 0, total / np.maximum(count, 1), np.nan).reshape(shape)
    for _ in range(4):
        missing = np.isnan(height)
        if not missing.any():
            break
        near = around((~missing).astype("i4"), np.add, 0)
        total = around(np.nan_to_num(height), np.add, 0.0)
        height = np.where(missing & (near > 0), total / np.maximum(near, 1), height)
    return np.nan_to_num(height).astype("f4")


def drive_data(xyz, kind, grid):
    """blocked: one flag for each cell. height: road height in metres on the coarse grid.
    water and building: the two reasons a cell is blocked, for the map image."""
    road = np.maximum(top(xyz[kind == TERRAIN], grid), top(xyz[kind == DECK], grid))
    water = ~np.isfinite(road)
    building = opened(top(xyz[np.isin(kind, SOLID)], grid) > road + CLEARANCE)
    x = grid.x_left + (np.arange(grid.cols) + 0.5) * grid.res
    z = grid.z_top + (np.arange(grid.rows) + 0.5) * grid.res
    outside = (
        np.hypot(x[None] - grid.centre[0], z[:, None] - grid.centre[1]) > grid.radius
    )
    return {
        "blocked": water | building | outside,
        "height": coarse_heights(road),
        "surface": road,
        "water": water,
        "building": building,
        "outside": outside,
    }


def surface_height(surface, grid, points):
    """The height of the drive surface at scene points (n, 2): a blend of the four
    nearest cells, or the nearest cell alone at the edge of the surface."""
    u = (points[:, 0] - grid.x_left) / grid.res - 0.5
    v = (points[:, 1] - grid.z_top) / grid.res - 0.5
    col = np.clip(np.floor(u), 0, grid.cols - 2).astype(int)
    row = np.clip(np.floor(v), 0, grid.rows - 2).astype(int)
    fu, fv = np.clip(u - col, 0, 1), np.clip(v - row, 0, 1)
    with np.errstate(invalid="ignore"):
        blend = (surface[row, col] * (1 - fu) + surface[row, col + 1] * fu) * (1 - fv)
        blend += (
            surface[row + 1, col] * (1 - fu) + surface[row + 1, col + 1] * fu
        ) * fv
    nearest = surface[np.rint(row + fv).astype(int), np.rint(col + fu).astype(int)]
    return np.where(np.isfinite(blend), blend, nearest)


def calibrated_edges(graph, measurements):
    """Preserve mapz traffic lanes when the City's kerbs include verge-side space."""
    if hashlib.sha256(graph).hexdigest() != measurements["roads_sha256"]:
        raise ValueError(
            "Road graph changed. Rebuild geo/road-widths.json with geo/road_widths.py."
        )
    edges = json.loads(graph)["edges"]
    for index, metres in measurements["widths"].items():
        if not 0 <= int(index) < len(edges) or not 3.5 <= metres <= 40:
            raise ValueError(f"Invalid measured width for road {index}")
        edge = edges[int(index)]
        nominal = edge["w"]
        edge["lanes"] = max(1, int(nominal / 3.5 + 0.5))
        edge["travel"] = min(nominal, metres)
        edge["w"] = metres
    return edges


def road_runs(edges, data, grid):
    """The roads of roads.json on the drive surface, as points [x, z, y] at most ROAD_STEP
    apart. A road is cut where its centre line is blocked: a tunnel, a building or water.
    A cut end has the node -1."""
    runs = []
    for edge in edges:
        p = np.array(edge["p"], dtype="f8")
        length = np.hypot(*np.diff(p, axis=0).T)
        parts = [
            np.linspace(p[i], p[i + 1], int(np.ceil(d / ROAD_STEP)), endpoint=False)
            for i, d in enumerate(length)
            if d > 0.01
        ]
        points = np.vstack([*parts, p[-1:]])
        col = np.floor((points[:, 0] - grid.x_left) / grid.res).astype(int)
        row = np.floor((points[:, 1] - grid.z_top) / grid.res).astype(int)
        y = surface_height(data["surface"], grid, points)
        usable = (
            (col >= 0)
            & (col < grid.cols)
            & (row >= 0)
            & (row < grid.rows)
            & np.isfinite(y)
        )
        usable[usable] = ~data["blocked"][row[usable], col[usable]]
        ends = np.flatnonzero(np.diff(np.r_[False, usable, False]))
        for first, stop in zip(ends[::2], ends[1::2]):
            if stop - first < 2:
                continue
            xzy = np.column_stack([points[first:stop].round(1), y[first:stop].round(2)])
            runs.append(
                {
                    "a": edge["a"] if first == 0 else -1,
                    "b": edge["b"] if stop == len(points) else -1,
                    "oneway": edge["oneway"],
                    "speed": edge["speed"],
                    "w": edge["w"],
                    **(
                        {k: edge[k] for k in ("travel", "lanes")}
                        if "travel" in edge
                        else {}
                    ),
                    "p": xzy.tolist(),
                }
            )
    return runs


def payload(data, grid, start, roads=(), mesh=(), hidden=(), parked=()):
    """A uint32 header length, a JSON header, the cells packed 8 to a byte (row by row,
    most significant bit first), the heights as little-endian uint16, the vertices of
    the road layer (road_mesh.py) and one bit for each triangle of city.gz: 1 for a
    triangle that the drive mode hides (vehicles.py). The header holds the grids, the
    start, the roads, the parked cars, the number of vertices and the number of bits."""
    cells = {
        "x_left": grid.x_left,
        "z_top": grid.z_top,
        "cols": grid.cols,
        "rows": grid.rows,
        "res": grid.res,
    }
    rows, cols = data["height"].shape
    heights = dict(
        cells, cols=cols, rows=rows, res=grid.res * HEIGHT_STEP, scale=HEIGHT_SCALE
    )
    head = json.dumps(
        {
            "grid": cells,
            "height": heights,
            "start": list(start),
            "roads": list(roads),
            "mesh": len(mesh),
            "hidden": len(hidden),
            "parked": [list(car) for car in parked],
        },
        separators=(",", ":"),
    ).encode()
    packed = np.packbits(data["blocked"].ravel()).tobytes()
    levels = (
        np.rint(np.clip(data["height"], 0, 1023) * HEIGHT_SCALE).astype("<u2").tobytes()
    )
    return (
        struct.pack("<I", len(head))
        + head
        + packed
        + levels
        + np.asarray(mesh).tobytes()
        + np.packbits(np.asarray(hidden, dtype=bool)).tobytes()
    )


def road_mask(roads, grid):
    """The cells that the roads cover, each road at its full width."""
    from PIL import Image, ImageDraw

    mask = Image.new("1", (grid.cols, grid.rows))
    pen = ImageDraw.Draw(mask)
    for road in roads:
        line = [
            ((x - grid.x_left) / grid.res, (z - grid.z_top) / grid.res)
            for x, z, _ in road["p"]
        ]
        pen.line(line, fill=1, width=max(2, round(road["w"] / grid.res)), joint="curve")
    return np.asarray(mask, dtype=bool)


def map_image(data, grid, atlas, roads=()):
    """The ground atlas over the grid, with the river in blue, the buildings in a light
    tone and the roads in white."""
    from PIL import Image

    n = MAP_SCALE
    size = (grid.cols // n, grid.rows // n)
    # shaders.js samples the atlas at p.xz / 7800 + 0.5.
    scale = atlas.width / 7800
    left, upper = (grid.x_left + 3900) * scale, (grid.z_top + 3900) * scale
    box = (
        left,
        upper,
        left + grid.cols * grid.res * scale,
        upper + grid.rows * grid.res * scale,
    )
    rgb = np.asarray(
        atlas.convert("RGB").resize(size, Image.Resampling.BICUBIC, box=box), dtype="f4"
    )

    def share(mask):
        return mask.reshape(size[1], n, size[0], n).mean((1, 3), dtype="f4")[..., None]

    rgb = rgb * 1.25 + 18
    rgb += (np.array([226, 220, 208], dtype="f4") - rgb) * 0.8 * share(data["building"])
    rgb += (np.array([120, 163, 196], dtype="f4") - rgb) * share(data["water"])
    if roads:
        rgb += (255 - rgb) * 0.9 * share(road_mask(roads, grid))
    rgb *= 1 - 0.45 * share(data["outside"])
    return Image.fromarray(np.rint(np.clip(rgb, 0, 255)).astype("u1"))


def build():
    from PIL import Image

    xyz, kind = load(HERE / "city.gz")
    data = drive_data(xyz, kind, CITY)
    col = int((START[0] - CITY.x_left) / CITY.res)
    row = int((START[1] - CITY.z_top) / CITY.res)
    if data["blocked"][row - 3 : row + 4, col - 3 : col + 4].any():
        raise ValueError("The start point is not on open road.")
    source = HERE / "roads.json"
    measures = HERE.parent / "geo" / "road-widths.json"
    edges = (
        calibrated_edges(source.read_bytes(), json.loads(measures.read_text()))
        if source.exists()
        else []
    )
    roads = road_runs(edges, data, CITY)
    mesh = road_mesh(
        roads, lambda points: surface_height(data["surface"], CITY, points)
    )

    def free(points):
        col = np.floor((points[:, 0] - CITY.x_left) / CITY.res).astype(int)
        row = np.floor((points[:, 1] - CITY.z_top) / CITY.res).astype(int)
        inside = (col >= 0) & (col < CITY.cols) & (row >= 0) & (row < CITY.rows)
        inside[inside] = ~data["blocked"][row[inside], col[inside]]
        return inside

    hidden = vehicle_parts(xyz, kind)
    parked = parked_cars(xyz, kind, roads, free).round(2).tolist()
    with (
        (HERE / "drive.gz").open("wb") as raw,
        gzip.GzipFile(
            filename="", fileobj=raw, mode="wb", mtime=0, compresslevel=9
        ) as stream,
    ):
        stream.write(payload(data, CITY, START, roads, mesh, hidden, parked))
    with Image.open(HERE / "ground.jpg") as atlas:
        map_image(data, CITY, atlas, roads).save(HERE / "minimap.jpg", quality=82)
    free = 1 - data["blocked"].mean()
    metres = sum(
        np.hypot(*np.diff(np.array(r["p"])[:, :2], axis=0).T).sum() for r in roads
    )
    print(f"{len(roads):,} road runs from {len(edges):,} edges, {metres / 1000:.1f} km")
    print(f"{len(mesh):,} vertices in the road layer, {mesh.nbytes:,} bytes")
    print(f"{hidden.sum():,} vehicle triangles to hide, {len(parked):,} parked cars")
    print(
        f"drive.gz {(HERE / 'drive.gz').stat().st_size:,} bytes, {free:.0%} of the cells are free"
    )
    print(f"minimap.jpg {(HERE / 'minimap.jpg').stat().st_size:,} bytes")


if __name__ == "__main__":
    build()
