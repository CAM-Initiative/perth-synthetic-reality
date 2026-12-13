"""Small streaming triangle writer in Perth camera space, with local facade UVs."""

import numpy as np
import math
from pathlib import Path
import mapbox_earcut
from terrain import height

ROOT = Path(__file__).resolve().parents[1]


class Writer:
    def __init__(self, path):
        self.file = path.open("wb")
        self.vertices = []
        self.count = 0

    def flush(self):
        if self.vertices:
            self.count += len(self.vertices) // 3
            np.asarray(self.vertices, dtype="<f4").tofile(self.file)
            self.vertices = []

    def dump(self, verts):
        self.flush()
        self.count += verts.size // 48
        verts.astype("<f4", copy=False).tofile(self.file)

    def quad(self, a, b, c, d, normal, col, mat=0, u=1, v=1, param=0, aux=0):
        tail = (*col, aux)
        info = (mat, *normal, param)
        va = (*a, *info, 0, 0, 0, 0, *tail)
        vb = (*b, *info, u, 0, 0, 0, *tail)
        vc = (*c, *info, u, v, 0, 0, *tail)
        vd = (*d, *info, 0, v, 0, 0, *tail)
        self.vertices.extend((va, vb, vc, va, vc, vd))
        if len(self.vertices) > 120000:
            self.flush()

    def faces(self, ring, floor, top, col, mat=0, param=0, aux=0):
        for (x, z), (X, Z) in zip(ring, ring[1:]):
            dx, dz = X - x, Z - z
            w = math.hypot(dx, dz)
            if w < 0.02:
                continue
            self.quad(
                (x, floor, z),
                (X, floor, Z),
                (X, top, Z),
                (x, top, z),
                (dz / w, 0, -dx / w),
                col,
                mat,
                w,
                top - floor,
                param,
                aux,
            )

    def roof(self, poly, y, col, mat=4):
        rings = [list(r.coords)[:-1] for r in (poly.exterior, *poly.interiors)]
        points = [p for ring in rings for p in ring]
        if len(points) < 3:
            return
        if len(points) == 4 and poly.equals(poly.convex_hull):
            inds = (0, 1, 2, 0, 2, 3)
        else:
            inds = mapbox_earcut.triangulate_float64(
                np.asarray(points, dtype=float), np.cumsum([len(r) for r in rings], dtype=np.uint32)
            )
        for i in inds:
            x, z = points[i]
            self.vertices.append((x, y, z, mat, 0, 1, 0, 0, x, z, 0, 0, *col, 0))
        if len(self.vertices) > 120000:
            self.flush()

    def box(self, x, z, y, sx, sz, h, col, mat=0, angle=0):
        cs, ss = math.cos(angle), math.sin(angle)
        ring = [
            (x + dx * cs - dz * ss, z + dx * ss + dz * cs)
            for dx, dz in [(-sx / 2, -sz / 2), (sx / 2, -sz / 2), (sx / 2, sz / 2), (-sx / 2, sz / 2)]
        ]
        ring.append(ring[0])
        self.faces(ring, y, y + h, col, mat, 3.4, 1.5)
        self.quad(*[(X, y + h, Z) for X, Z in ring[:4]], (0, 1, 0), col, mat, sx, sz)

    def finish(self):
        self.flush()
        self.file.close()
        return self.count


def terrain(writer):
    import shapely
    from scipy.spatial import Delaunay
    from terrain import EXTENT, HEIGHTS

    assert HEIGHTS is not None
    water = shapely.from_wkb((ROOT / "geo/river.wkb").read_bytes())
    shapely.prepare(water)
    verts = []
    for poly in shapely.get_parts(water):
        for ring in [poly.exterior, *poly.interiors]:
            p = np.array(ring.segmentize(5.0).coords)
            p = p[(np.abs(p) < EXTENT - 0.1).all(axis=1)]
            if len(p) < 2:
                continue
            verts.append(p)
            shore = height(p[:, 0], p[:, 1])
            for (x, z), (X, Z), ya, yb in zip(p, p[1:], shore, shore[1:]):
                w = math.hypot(X - x, Z - z)
                if w < 0.001 or w > 18:
                    continue
                # Soil at the waterline, masonry and coping around the Quay.
                quay = -440 < x < 780 and -360 < z < 115
                normal = ((Z - z) / w, 0, (x - X) / w)
                tint = (0.435, 0.407, 0.35) if quay else (0.33, 0.312, 0.235)
                writer.quad((x, -2, z), (X, -2, Z), (X, yb, Z), (x, ya, z), normal, tint, 0)
                if quay:
                    writer.quad(
                        (x, ya - 0.24, z),
                        (X, yb - 0.24, Z),
                        (X, yb + 0.075, Z),
                        (x, ya + 0.075, z),
                        normal,
                        (0.70, 0.68, 0.60),
                        0,
                    )
    for start, extent, step in [(0, 2100, 16), (2100, 4500, 36), (4500, EXTENT, 74)]:
        axis = np.linspace(-extent, extent, int(2 * extent / step) + 1)
        x, z = np.meshgrid(axis, axis)
        points = np.stack([x.ravel(), z.ravel()], axis=1)
        points = points[np.max(np.abs(points), axis=1) >= start]
        points = points[~shapely.contains_xy(water, points[:, 0], points[:, 1])]
        verts.append(points)
    allverts = np.unique(np.vstack(verts).round(3), axis=0)
    tri = Delaunay(allverts).simplices
    centers = allverts[tri].mean(axis=1)
    tri = tri[~shapely.contains_xy(water, centers[:, 0], centers[:, 1])]
    x, z = allverts.T
    y = height(x, z)
    vertex = np.zeros((len(x), 16), dtype="f4")
    vertex[:, 0:4] = np.stack([x, y, z, np.full(len(x), 5)], axis=1)
    dx = (height(x + 4, z) - height(x - 4, z)) / 8
    dz = (height(x, z + 4) - height(x, z - 4)) / 8
    normals = np.stack([-dx, np.ones(len(x)), -dz], axis=1)
    vertex[:, 4:7] = normals / np.linalg.norm(normals, axis=1)[:, None]
    vertex[:, 8:10] = (allverts + EXTENT) / (2 * EXTENT)
    vertex[:, 12:15] = 1
    writer.dump(vertex[tri])
    # A low-poly outer skirt keeps the horizon continuous behind the mapped suburbs.
    from scipy.ndimage import map_coordinates, gaussian_filter
    import rasterio

    src = []
    for f in ("dem.tif", "dem2.tif"):
        with rasterio.open(ROOT / "geo/raw" / f) as ds:
            src.append(ds.read(1))
    dsm = np.vstack(src)
    line = np.linspace(-27800, 27800, 181)
    xx, zz = np.meshgrid(line, line)
    coords = np.stack([(0.96 + zz / 110890) * 3600, (0.855 + xx / 94500) * 3600])
    yy = gaussian_filter(map_coordinates(dsm, coords, order=1, mode="nearest"), 0.65)
    yy = np.maximum(yy - 3.0, 1.0)
    yy[np.maximum(abs(xx), abs(zz)) < EXTENT + 200] = -3
    rand = np.random.default_rng(2026)
    out = np.zeros((*xx.shape, 16), dtype="f4")
    out[:, :, 0:4] = np.stack([xx, yy, zz, np.full_like(xx, 5)], axis=2)
    out[:, :, 5] = 1
    # Mirror-repeat a northern suburban atlas sample in the far haze.
    out[:, :, 8] = 0.51 + np.abs(np.mod(xx / 15600.0, 0.63) - 0.315)
    out[:, :, 9] = 0.024 + np.abs(np.mod(zz / 15600.0, 0.32) - 0.16)
    out[:, :, 12:15] = np.array([0.89, 0.91, 0.81]) * rand.uniform(0.8, 1.12, size=(*xx.shape, 1))
    sel = np.maximum(abs(xx[:-1, :-1]), abs(zz[:-1, :-1])) > EXTENT - 600
    for t in [[out[:-1, :-1], out[1:, :-1], out[1:, 1:]], [out[:-1, :-1], out[:-1, 1:], out[1:, 1:]]]:
        writer.dump(np.stack(t, axis=2)[sel])
