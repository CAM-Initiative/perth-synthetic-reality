"""Simple indexed-free surface builder. Moving models use local +Z as forward."""

from math import cos, sin, tau, sqrt
import numpy as np

WHITE = (0.88, 0.89, 0.86)
CREAM = (0.85, 0.83, 0.75)
DARK = (0.095, 0.108, 0.115)
GLASS = (0.16, 0.25, 0.30)
SILVER = (0.62, 0.67, 0.67)
GREEN = (0.06, 0.48, 0.29)
RED = (0.86, 0.16, 0.045)
WARM = (1.0, 0.86, 0.64)
BLUE = (0.105, 0.22, 0.36)


def scaled(rgb, mult):
    return tuple(k * mult for k in rgb)


class Mesh:
    def __init__(self):
        self.vertices = []

    def tri(self, a, b, c, color, mat=0, param=0, outward=None, normals=None, ao=None):
        ux, uy, uz = (b[j] - a[j] for j in range(3))
        vx, vy, vz = (c[j] - a[j] for j in range(3))
        nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
        norm = sqrt(nx * nx + ny * ny + nz * nz)
        if norm < 1e-8:
            return
        if outward is not None and (nx * outward[0] + ny * outward[1] + nz * outward[2]) < 0:
            norm = -norm
        for i, p in enumerate((a, b, c)):
            n = (nx / norm, ny / norm, nz / norm) if normals is None else normals[i]
            rgb = color if ao is None else scaled(color, ao[i])
            self.vertices.append((*p, mat, *n, param, p[0], p[1], 0, 0, *rgb, 0))

    def quad(self, a, b, c, d, color, mat=0, param=0, outward=None):
        self.tri(a, b, c, color, mat, param, outward)
        self.tri(a, c, d, color, mat, param, outward)

    def box(self, x, y, z, w, h, length, color, mat=0, param=0, top_scale=1.0, tilt=0.0, base=True):
        # The footprint tapers towards the roof. Supports rake for windscreens.
        rings = []
        for dy, k, dz in [(-h / 2, 1, 0), (h / 2, top_scale, tilt)]:
            rings.append(
                [
                    (x + sx * w * 0.5 * k, y + dy, z + sz * length * 0.5 * k + dz)
                    for sx, sz in [(-1, -1), (1, -1), (1, 1), (-1, 1)]
                ]
            )
        lower, upper = rings
        for i, side in enumerate([(0, 0, -1), (1, 0, 0), (0, 0, 1), (-1, 0, 0)]):
            j = (i + 1) % 4
            self.quad(lower[i], lower[j], upper[j], upper[i], color, mat, param, side)
        self.quad(*upper, color, mat, param, (0, 1, 0))
        if base:
            self.quad(*lower, color, mat, param, (0, -1, 0))

    def tube(self, a, b, radius, color, mat=0, sides=5, taper=1.0, param=0):
        a, b = np.asarray(a, float), np.asarray(b, float)
        v = b - a
        v /= np.linalg.norm(v)
        ax = np.array([1.0, 0.0, 0.0]) if abs(v[0]) < 0.85 else np.array([0.0, 1.0, 0.0])
        u = np.cross(v, ax)
        u /= np.linalg.norm(u)
        w = np.cross(v, u)
        ring = [(cos(i * tau / sides) * u + sin(i * tau / sides) * w) * radius for i in range(sides)]
        for i, p in enumerate(ring):
            q = ring[(i + 1) % sides]
            self.quad(a + p, a + q, b + q * taper, b + p * taper, color, mat, param, p + q)

    def array(self):
        return np.array(self.vertices, dtype="<f4").reshape(-1, 16)


def place(data, center, heading, velocity=(0.0, 0.0, 0.0), scale=1.0):
    """Transform local coordinates and normals, give all vertices a rigid 3D drift."""
    fx, fz = heading
    s = np.hypot(fx, fz)
    fx, fz = fx / s, fz / s
    out = data.copy()
    mat = np.array([[fz, 0.0, -fx], [0.0, 1.0, 0.0], [fx, 0.0, fz]], dtype="f")
    out[:, :3] = (data[:, :3] @ mat) * scale + center
    out[:, 4:7] = data[:, 4:7] @ mat
    out[:, 10:12] = velocity[0], velocity[2]
    out[:, 15] = velocity[1]
    return out
