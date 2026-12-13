"""Build the hero meshes for the Perth aerial shot, in the shared metre grid."""

from math import sin, cos, radians, sqrt, pi, dist, ceil, atan2, degrees
from pathlib import Path
import json
import random
import struct
import sys

from shapely import (
    Polygon,
    LineString,
    Point,
    box,
    from_wkb,
    get_parts,
    constrained_delaunay_triangles,
)
import numpy as np
from shapely.geometry.polygon import orient

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(ROOT / "geo"))
FOOTPRINTS = {
    int(key): points for key, points in json.loads((HERE / "footprints.json").read_text()).items()
}
mesh = bytearray()
vertex = struct.Struct("<16f")
rng = random.Random(417062)

# The colour samples are sRGB glass tints and diffuse reflectances.
STEEL = (0.57, 0.61, 0.63)
BRIGHT = (0.84, 0.84, 0.79)
BONE = (0.83, 0.79, 0.70)
DARK = (0.16, 0.18, 0.20)
LEAD = (0.34, 0.37, 0.39)
STONE = (0.68, 0.63, 0.56)
BLUE = (0.24, 0.38, 0.47)
TEAL = (0.19, 0.35, 0.37)
WARM = (0.42, 0.38, 0.34)
WHITE = (0.93, 0.92, 0.89)
GOLD = (1, 0.69, 0.36)
RED = (0.95, 0.19, 0.1)
ROOF = (0.51, 0.50, 0.48)
WATER_GLASS = (0.28, 0.45, 0.48)
PIER = (0.63, 0.53, 0.41)
COPPER = (0.44, 0.32, 0.23)
BRONZE = (0.42, 0.34, 0.29)
UP = (0, 1, 0)


def scale(v, s):
    return tuple(x * s for x in v)


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


def cross(a, b):
    x, y, z = a
    u, v, w = b
    return (y * w - z * v, z * u - x * w, x * v - y * u)


def unit(v):
    return scale(v, 1 / max(1e-10, sqrt(sum(x * x for x in v))))


def xyz(p, h):
    return p[0], h, p[1]


def tri(a, b, c, color, mat=0, normal=None, uv=None, level=0, bay=0):
    n = normal or unit(cross(sub(b, a), sub(c, a)))
    tex = uv or ((a[0], a[2]), (b[0], b[2]), (c[0], c[2]))
    for p, uvp in zip((a, b, c), tex):
        mesh.extend(vertex.pack(*p, mat, *n, level, *uvp, 0, 0, *color, bay))


def panel(a, b, c, d, color, mat=0, normal=None, level=0, bay=0, uv=None):
    uv = uv or ((0, 0), (dist(a, b), 0), (dist(a, b), dist(b, c)), (0, dist(d, a)))
    tri(a, b, c, color, mat, normal, uv[:3], level, bay)
    tri(a, c, d, color, mat, normal, (uv[0], uv[2], uv[3]), level, bay)


def polygon(osm_id):
    return orient(Polygon(FOOTPRINTS[osm_id]).buffer(0), sign=1.0)


def closed(poly):
    return list(orient(poly, sign=1).exterior.coords)


def rim(poly):
    pts = closed(poly)
    return zip(pts, pts[1:])


def slab(poly, h, color=ROOF, mat=4):
    for t in constrained_delaunay_triangles(poly).geoms:
        a, b, c = list(t.exterior.coords)[:3]
        tri(xyz(a, h), xyz(b, h), xyz(c, h), color, mat, UP)


def sides(poly, low, high, color, mat=0, level=0, bay=0):
    u = 0
    for p, q in rim(poly):
        w = dist(p, q)
        if w < 0.001:
            continue
        h1 = high(*p) if callable(high) else high
        h2 = high(*q) if callable(high) else high
        n = unit((q[1] - p[1], 0, p[0] - q[0]))
        panel(
            xyz(p, low),
            xyz(q, low),
            xyz(q, h2),
            xyz(p, h1),
            color,
            mat,
            n,
            level,
            bay,
            ((u, 0), (u + w, 0), (u + w, h2 - low), (u, h1 - low)),
        )
        u += w


def solid(poly, low, high, color, mat=0, level=0, bay=0, roof=None):
    sides(poly, low, high, color, mat, level, bay)
    if roof is not None:
        slab(poly, high, roof)
    else:
        slab(poly, high, color, mat if mat in (0, 4, 9, 10) else 0)


def band(poly, height, depth, width, color=BRIGHT, mat=0):
    outer = poly.buffer(width, join_style="mitre", mitre_limit=1.5)
    sides(outer, height - depth, height, color, mat)
    # A thin top return catches skylight on the exposed floor edges.
    if width > 0.12:
        slab(outer.difference(poly), height, color, mat)


def rod(a, b, r, color=STEEL, mat=9, n=6, r2=None, light=0):
    axis = unit(sub(b, a))
    basis = (1, 0, 0) if abs(axis[1]) > 0.96 else UP
    u = unit(cross(axis, basis))
    v = cross(axis, u)
    prev = u
    for i in range(1, n + 1):
        angle = 2 * pi * i / n
        new = add(scale(u, cos(angle)), scale(v, sin(angle)))
        tip = r if r2 is None else r2
        panel(
            add(a, scale(prev, r)),
            add(a, scale(new, r)),
            add(b, scale(new, tip)),
            add(b, scale(prev, tip)),
            color,
            mat,
            unit(add(prev, new)),
            light,
        )
        prev = new


def tube(points, radius, color=STEEL, mat=9, n=6, light=0):
    for a, b in zip(points, points[1:]):
        rod(a, b, radius, color, mat, n, light=light)


class Frame:
    """An east/south local frame aligned to the central Perth street grid."""

    def __init__(self, x, z, degrees=21):
        self.x, self.z = x, z
        self.c, self.s = cos(radians(degrees)), sin(radians(degrees))

    def point(self, x, z):
        return self.x + x * self.c - z * self.s, self.z + x * self.s + z * self.c

    def p(self, x, z, h):
        return xyz(self.point(x, z), h)

    def local(self, x, z):
        return (
            (x - self.x) * self.c + (z - self.z) * self.s,
            (z - self.z) * self.c - (x - self.x) * self.s,
        )

    def shape(self, pts):
        return Polygon([self.point(x, z) for x, z in pts])

    def rect(self, x, z, w, d):
        return self.shape(
            [
                (x - w / 2, z - d / 2),
                (x + w / 2, z - d / 2),
                (x + w / 2, z + d / 2),
                (x - w / 2, z + d / 2),
            ]
        )

    def box(self, x, z, w, d, low, high, color, mat=0, level=0, bay=0, roof=None):
        solid(self.rect(x, z, w, d), low, high, color, mat, level, bay, roof)

    def beam(self, a, b, r, color=STEEL, mat=9, n=5):
        rod(self.p(*a), self.p(*b), r, color, mat, n)


def ground(poly):
    from terrain import height

    return float(height(poly.centroid.x, poly.centroid.y))


def ribs(poly, low, high, r=0.19, color=BRIGHT, spacing=0):
    for p, q in rim(poly):
        pieces = max(1, round(dist(p, q) / spacing)) if spacing else 1
        for i in range(pieces):
            v = add(p, scale(sub(q, p), i / pieces))
            rod(xyz(v, low), xyz(v, high), r, color, 9, 4)


def plant(f, h, w, d):
    f.box(0, 0, w, d, h, h + 2.45, LEAD, 0, roof=ROOF)
    for i in range(-2, 3):
        x = w * i * 0.17
        for z in (-0.22 * d, 0.22 * d):
            f.box(x, z, w * 0.135, d * 0.33, h + 2.45, h + 3.25, STEEL)
            r = min(w * 0.052, d * 0.11)
            rod(f.p(x, z, h + 3.25), f.p(x, z, h + 3.6), r, DARK, 0, 10)
            slab(
                Polygon(
                    [f.point(x + r * cos(i * pi / 6), z + r * sin(i * pi / 6)) for i in range(12)]
                ),
                h + 3.6,
                DARK,
                0,
            )
    for i in (-1, 1):
        f.beam((i * 0.4 * w, 0, h + 2.45), (i * 0.4 * w, 0, h + 6.1), 0.09)


def aerial(f, x, z, bottom, top):
    h = top - bottom
    for a, b, r, t in [(0, 0.26, 0.84, 0.55), (0.26, 0.64, 0.48, 0.31), (0.64, 1, 0.25, 0.11)]:
        rod(f.p(x, z, bottom + h * a), f.p(x, z, bottom + h * b), r, STEEL, 9, 8, t)
    for i in range(1, 6):
        lo = bottom + i * h / 7
        rod(f.p(x, z, lo), f.p(x, z, lo + 0.33), 0.93 if i <= 2 else 0.51, BRIGHT)
    rod(f.p(x, z, top - 0.75), f.p(x, z, top), 0.27, RED, 7, 6, light=3)


def central_park():
    base = polygon(1133362752)
    y = ground(base)
    f = Frame(53.48, -696)
    solid(base, -0.2, y + 8, LEAD, 1, 4.0, 2.1, ROOF)
    # Diamond core with opposed triangular wings. The west and east wings step
    # independently. Steel trusses bridge the recessed equipment floors.
    for key, h in [(843048816, 141), (843048817, 177), (843048818, 66), (843170052, 102)]:
        wing = polygon(key)
        solid(wing, y + 7, y + h - 1.6, (0.36, 0.42, 0.46), 1, 3.95, 1.66, ROOF)
        solid(wing.buffer(-0.18), y + h - 1.6, y + h, DARK, 0, roof=ROOF)
        ribs(wing, y + 6, y + h, 0.38, BRIGHT)
        band(wing, y + h, 0.6, 0.27, STEEL)
        for p, q in rim(wing):
            if dist(p, q) > 18:
                rod(xyz(p, y + h), xyz(q, y + h + 1.15), 0.12, STEEL)
                for k in range(1, 5):
                    m = add(p, scale(sub(q, p), k / 5))
                    rod(xyz(m, y + 8), xyz(m, y + h), 0.14, STEEL, 9, 4)
    core = polygon(843048815)
    solid(core, y + 6, y + 211, (0.43, 0.46, 0.48), 1, 4.0, 1.7, ROOF)
    for h in (40, 72, 100, 123, 153, 187, 210):
        band(core, y + h, 0.56, 0.32, STEEL)
    ribs(core, y + 6, y + 213, 0.49, BRIGHT)
    for p, q in rim(core):
        for v in [0.1, 0.9]:
            b = add(p, scale(sub(q, p), v))
            rod(xyz(b, y + 11), xyz(b, y + 211), 0.37, BRIGHT)
        for v in (p, q):
            rod(xyz(v, y + 211), f.p(0, 0, y + 226), 0.45, STEEL)
        rod(xyz(p, y + 210.8), xyz(q, y + 210.8), 0.55, STEEL)
    solid(polygon(1133362753), y + 211, y + 226, BONE)
    band(polygon(1133362753), y + 226.7, 0.72, 0.3, STEEL, 9)
    aerial(f, 0, 0, y + 226.7, y + 252.9)
    # Signboard mounted on the south-facing diagonal of the tower.
    front = Frame(60.5, -681.2, -24.5)
    front.box(0, 0.35, 29.7, 0.72, y + 202.5, y + 210.3, BRIGHT)
    lettering(front, "RIO TINTO", 0, 0.87, y + 204.7, 2.8, (0.79, 0.17, 0.13), 0.42)


def palace():
    base = polygon(47027341)
    y = ground(base)
    f = Frame(203.6, -619.26, 21.3)
    # The primary glass stair steps up from the south-west towards the shear
    # core at the north-east. Each terrace is a real floor plate, open to sky.
    solid(base, -0.25, y + 181, (0.18, 0.34, 0.36), 1, 3.82, 1.53, LEAD)
    for i in range(6):
        # local z < x + offset. The stepped faces follow a 1:1 diagonal.
        cut = f.shape([(-55, -75), (55, -75), (55, 74 - 6.4 * i), (-55, -36 - 6.4 * i)])
        part = base.intersection(cut)
        if part.area > 1:
            solid(part, y + 181 + i * 5.45, y + 181 + (i + 1) * 5.45, TEAL, 1, 3.8, 1.6, ROOF)
            band(part, y + 181 + (i + 1) * 5.45, 0.35, 0.13, STEEL)
    for p, q in rim(base):
        ax, az = f.local(*p)
        bx, bz = f.local(*q)
        if min(ax, bx) > 11 or max(az, bz) < -11:

            def top(x, z):
                a, b = f.local(x, z)
                return y + 214 - 0.71 * max(0, a * -1 + b + 26)

            dx, dz = unit((q[1] - p[1], p[0] - q[0]))
            a = add(p, (dx * 0.19, dz * 0.19))
            b = add(q, (dx * 0.19, dz * 0.19))
            panel(xyz(a, y), xyz(b, y), xyz(b, top(*q)), xyz(a, top(*p)), BRIGHT, 0, (dx, 0, dz))
            rod(xyz(a, top(*p)), xyz(b, top(*q)), 0.34, WHITE)
            # Aluminium panel joints and recessed service windows on the
            # eastern and northern slip-formed shear walls.
            length = dist(a, b)
            for sample in range(max(1, round(length / 1.69))):
                t = sample / max(1, round(length / 1.69))
                m = add(add(a, scale(sub(b, a), t)), (dx * 0.07, dz * 0.07))
                rod(xyz(m, y + 3), xyz(m, top(*m)), 0.036, (0.43, 0.45, 0.47), 0, 4)
            for floor in range(1, 56):
                h = y + 3.82 * floor
                if h < min(top(*a), top(*b)) - 0.25:
                    rod(
                        xyz(add(a, (dx * 0.06, dz * 0.06)), h),
                        xyz(add(b, (dx * 0.06, dz * 0.06)), h),
                        0.054,
                        (0.44, 0.46, 0.47),
                        0,
                        4,
                    )
            if length > 6.2:
                for t in [0.17, 0.86]:
                    m = add(add(a, scale(sub(b, a), t)), (dx * 0.094, dz * 0.094))
                    d = scale(unit(sub(b, a)), 0.52)
                    panel(
                        xyz(sub(m, d), y + 7),
                        xyz(add(m, d), y + 7),
                        xyz(add(m, d), top(*m) - 7),
                        xyz(sub(m, d), top(*m) - 7),
                        TEAL,
                        1,
                        (dx, 0, dz),
                        3.82,
                        1.12,
                    )

        else:
            rod(xyz(p, y + 3), xyz(p, y + 181), 0.19, STEEL, 9, 4)
    f.box(9, -10, 7.5, 8, y + 205, y + 214, BRIGHT)
    aerial(f, 9, -10, y + 214, y + 247)


def brookfield():
    base = polygon(47027178)
    y = ground(base)
    f = Frame(-21.07, -556.04, 20.6)
    solid(polygon(147718312), -0.2, y + 6, STONE, 2, 3.8, 2.2, ROOF)
    solid(base, y + 3, y + 204, (0.17, 0.31, 0.39), 1, 4.07, 1.53, LEAD)
    for x in (-39.45, -6, 5.4, 38.48):
        f.box(x, 15.4, 1.3, 2, y + 3, y + 204, STEEL, 9)
    f.box(-0.3, 15.64, 9.3, 1.9, y + 14, y + 204, (0.15, 0.22, 0.28), 3)
    for side in (-1, 1):
        x = side * 39.5 - 0.5
        for h in range(12, 204, 19):
            cap = min(204, h + 19)
            f.beam((x, -11, y + h), (x, 15.6, y + h), 0.67, BRIGHT)
            for z in (-11, 15.6):
                f.beam((x, z, y + h), (x, 2.3, y + cap), 0.56, BRIGHT)
        for z in (-11, 15.6):
            f.beam((x, z, y + 3), (x, z, y + 204), 0.69, BRIGHT)
        # Each of the twin open crowns has a slanted rear edge and a tall
        # front portal. The intervening slot reads against the sky.
        a, b = (side * 39.5 - 0.5, side * 5.2 - 0.5)
        for x in (a, b):
            f.beam((x, 15.7, y + 204), (x, 11.8, y + 244), 0.61, STEEL)
            f.beam((x, -11, y + 204), (x, 11.8, y + 244), 0.54, STEEL)
            f.beam((x, 15.7, y + 204), (x, 1, y + 225), 0.33, STEEL)
        for k in range(5):
            h = y + 204 + 9.85 * k
            z = 15.7 - 0.98 * k
            f.beam((a, z, h), (b, z, h), 0.53, STEEL)
            if k < 4:
                f.beam((a, -11 + 5.7 * k, h), (b, -11 + 5.7 * k, h), 0.39, STEEL)
        f.box((a + b) / 2, -1, 22, 13, y + 204, y + 207, LEAD, 0, roof=ROOF)
    f.box(21.9, 13.36, 31.5, 0.85, y + 223.7, y + 233.2, (0.11, 0.15, 0.18))
    lettering(f, "BHP", 21.9, 14.4, y + 225.5, 5.4, (0.96, 0.25, 0.085), 1.03)
    for h in (12, 65, 123, 177, 204):
        band(base, y + h, 0.72, 0.3, DARK)
    for x in (-39.7, 38.7):
        rod(f.p(x, 11.8, y + 243.6), f.p(x, 11.8, y + 244.4), 0.29, RED, 7, 6, light=2.6)


def hotel_and_residences():
    for lower, upper, low, top, tone, pitch, bright in [
        (843411863, 744236674, 15.2, 103, (0.32, 0.36, 0.38), 3.42, STEEL),
        (1122262507, 744236673, 14.5, 96, (0.34, 0.33, 0.35), 3.54, BRIGHT),
    ]:
        podium = polygon(lower)
        y = 2.4
        solid(podium, -0.15, y + low, STONE, 2, 4.1, 3.6, ROOF)
        band(podium, y + low, 0.86, 0.42, BONE)
        band(podium, y + 5, 0.7, 0.45, BONE)
        # Rounded pairs of lobes and fluted residential bands from measured
        # building:part outlines, with continuous floor-to-floor mullions.
        tower = polygon(upper)
        solid(tower, y + low, y + top - 2.1, tone, 1, pitch, 1.66, ROOF)
        for j in range(1, round((top - low - 1) / pitch)):
            if lower == 1122262507 or j % 4 == 0:
                band(tower, y + low + j * pitch, 0.29 if j % 3 else 0.49, 0.14, bright)
        ribs(tower, y + low, y + top - 2.1, 0.119 if lower == 843411863 else 0.189, bright, 5)
        # Curved glazings have warm bronze fins and reflecting window reveals.
        for i, (p, q) in enumerate(rim(tower)):
            n = unit((q[1] - p[1], p[0] - q[0]))
            if i % 4 == 0:
                for j in range(1, int((top - low - 3) / pitch)):
                    m = add(p, scale(n, 0.088))
                    a = y + low + j * pitch + 0.32
                    if rng.random() > 0.42:
                        rod(xyz(m, a), xyz(m, a + pitch - 0.57), 0.179, BRONZE, 9, 4)
            if i % 3 == 2:
                m = add(p, scale(n, 0.28))
                rod(xyz(m, y + low), xyz(m, y + top - 0.75), 0.15, BRIGHT, 9, 4)
        band(tower, y + top - 1.1, 1.18, 0.32, bright)
        band(tower, y + top, 0.96, 0.16, STEEL)
        for cx, cz in (
            [(242, -99), (258, -131)] if lower == 1122262507 else [(293, -219), (296, -193)]
        ):
            plant(Frame(cx, cz), y + top - 2.1, 10, 10)
        for p, q in rim(podium):
            if dist(p, q) > 13:
                pieces = round(dist(p, q) / 7.4)
                for i in range(pieces):
                    b = add(p, scale(sub(q, p), i / pieces))
                    rod(xyz(b, 2), xyz(b, low + y), 0.4, BONE, 0, 4)


def secondary_towers():
    # ID, parapet level, floor pitch, facade pitch, tint, framing, edge detail
    recipes = [
        (469596532, 149, 4.16, 1.52, (0.19, 0.31, 0.38), STEEL, 5),
        (500193628, 130, 4.33, 1.56, (0.24, 0.45, 0.45), STEEL, 3),
        (1137999174, 130, 3.81, 1.55, (0.31, 0.42, 0.43), BONE, 1),
        (554203651, 109, 4.05, 1.7, (0.27, 0.33, 0.39), BRIGHT, 4),
        (45126357, 163, 3.96, 1.7, (0.34, 0.4, 0.46), BONE, 3),
        (146856851, 137, 4.4, 1.75, (0.24, 0.42, 0.46), STEEL, 5),
        (48323363, 131, 4.17, 1.8, (0.26, 0.3, 0.35), BONE, 4),
        (121659802, 140, 3.85, 1.55, (0.31, 0.34, 0.37), BONE, 3),
        (47027179, 132, 4.07, 1.35, (0.33, 0.36, 0.4), STEEL, 6),
        (121815237, 146, 3.6, 1.65, (0.19, 0.36, 0.39), STEEL, 6),
        (554216668, 69, 4.05, 1.64, (0.27, 0.39, 0.44), STEEL, 4),
        (1134731944, 135, 4.28, 1.55, (0.23, 0.39, 0.45), BRIGHT, 6),
        (1566514457, 87, 4.32, 1.8, (0.27, 0.34, 0.37), BRONZE, 3),
        (1126935856, 186, 3.33, 1.85, (0.35, 0.37, 0.4), BONE, 1),
        (1126935855, 100, 3.28, 1.6, (0.31, 0.33, 0.36), STONE, 2),
        (1532304556, 66, 3.37, 1.53, (0.31, 0.4, 0.44), BONE, 5),
    ]
    for ident, h, pitch, bay, glass, trim, every in recipes:
        poly = polygon(ident)
        y = ground(poly)
        top = y + h
        low = y + 6
        if ident in (1126935855, 1126935856, 1532304556):
            low = 16.5
        solid(poly, -0.15, low, LEAD, 1, 4.7, 2.4, LEAD)
        solid(poly, low, top - 3.8, glass, 1, pitch, bay, ROOF)
        solid(poly.buffer(-0.12), top - 3.8, top - 0.4, trim, 0, roof=ROOF)
        band(poly, top, 0.58, 0.24, trim)
        for j in range(every, int((top - 4 - low) / pitch) + 1, every):
            band(poly, low + j * pitch, 0.39 if every > 1 else 0.32, 0.28, trim)
        ribs(
            poly,
            low,
            top - 0.28,
            0.23 if ident != 47027179 else 0.12,
            trim,
            6.5 if ident != 47027179 else 0,
        )
        # Staggered rooftop plant clusters, set back from the parapets.
        center = poly.representative_point()
        size = min(19, poly.boundary.distance(center) * 1.1)
        plant(Frame(center.x, center.y), top - 0.38, size, size * 0.75)
        if ident in (45126357, 121659802, 48323363, 121815237):
            f = Frame(center.x, center.y)
            aerial(f, -2.5, 1.9, top + 2.45, top + 13)
            f.beam((3, 2, top + 2.45), (3, 2, top + 8.8), 0.18)
        if ident == 1134731944:
            for elevation in (top - 11, top - 10, top - 9, top - 8):
                band(poly, elevation, 0.27, 0.42, BRIGHT)
        if ident == 48323363:
            for p, q in rim(poly):
                for i in range(1, 6):
                    pt = add(p, scale(sub(q, p), i / 6))
                    rod(xyz(pt, y + 2), xyz(pt, top), 0.65, BONE, 0, 4)
    for ident, h, colour in [
        (1460944447, 16.5, STONE),
        (1126935854, 19, LEAD),
        (1134731945, 14.5, BONE),
        (147710586, 15.2, BRONZE),
        (1532304557, 16.2, LEAD),
    ]:
        poly = polygon(ident)
        solid(poly, -0.1, h, colour, 2, 4, 2.9, ROOF)
        for j in (5.6, 10.4, h):
            band(poly, j, 0.63, 0.43, colour)
    # Pool and rail at the DoubleTree's projecting river terrace.
    f = Frame(405, -65)
    f.box(5, 6, 21, 7, 16.2, 16.45, (0.21, 0.5, 0.57), 3)


def bell_tower():
    f = Frame(304.12, -114.2, 21)
    y = 2.4
    base = polygon(147704624)
    solid(base, -0.15, 4.05, LEAD, 0, roof=STONE)

    # Glazed northern cone and central spine with discrete horizontal hoops.
    def rad(h):
        return 4.98 * max(0.009, 1 - (h - 1) / 81.5) ** 0.8

    def at(h, a):
        r = rad(h)
        return f.p(cos(a) * r, -4.35 + sin(a) * r, h + y)

    steps = 18
    for i in range(steps):
        a, b = i * 2 * pi / steps, (i + 1) * 2 * pi / steps
        for h, t in [(1, 23.5), (23.5, 39), (39, 56), (56, 72), (72, 82.5)]:
            n = unit(sub(at(h, (a + b) / 2), f.p(0, -4.35, h + y - 0.19)))
            panel(at(h, a), at(h, b), at(t, b), at(t, a), (0.15, 0.46, 0.46), 3, n)
            if i % 2 == 0:
                rod(at(h, a), at(t, a), 0.095, STEEL, 9, 4, 0.063)
        for h in [5, 9, 13, 17, 21, 24, 27, 30, 33, 36, 40, 45, 50, 55, 60, 65, 70, 75]:
            rod(at(h, a), at(h, b), 0.067, STEEL, 9, 4)
    rod(f.p(0, -4.35, y + 1), f.p(0, -4.35, y + 82.5), 0.55, STEEL, 9, 8, 0.071)
    # Two curved copper shells flare out at the base, wrapping the bell cage.
    for sign in (-1, 1):

        def sail(u, v):
            r = 6.5 * (1 - 0.5 * v)
            return f.p(
                sign * r * (0.53 + 0.52 * sin(u * pi)),
                (u - 0.5) * (20 - 12 * v) + 1,
                y + 1.05 + v * (22 + 12 * (1 - u)),
            )

        for i in range(12):
            a, b = i / 12, (i + 1) / 12
            for j in range(6):
                c, d = j / 6, (j + 1) / 6
                p, q, r, s = sail(a, c), sail(b, c), sail(b, d), sail(a, d)
                n = unit(cross(sub(q, p), sub(s, p)))
                if n[0] * sign < 0:
                    n = scale(n, -1)
                panel(p, q, r, s, scale(COPPER, 0.89 + 0.14 * rng.random()), 0, n)
            rod(sail(a, 1), sail(b, 1), 0.105, BRONZE)
            rod(sail(a, 0.001), sail(a, 1), 0.05, BRONZE, 0, 4)
    for h in (5, 10, 15, 19, 22.5, 25, 27.5, 29.8):
        ring = [f.point(4.5 * cos(i * pi / 12), 3 + 4.5 * sin(i * pi / 12)) for i in range(24)]
        solid(Polygon(ring), y + h - 0.29, y + h, STEEL, 9)
        if h < 29:
            sides(Polygon(ring).buffer(-0.34), y + h, y + h + 2.6, WATER_GLASS, 3)
    rod(f.p(0, -4.35, y + 81.9), f.p(0, -4.35, y + 82.5), 0.18, RED, 7, 6, light=2.1)


def arch_bridge():
    path = LineString(FOOTPRINTS[396347498])

    def deck(t, offset=0, dy=0):
        p = path.interpolate(t, normalized=True)
        a = path.interpolate(max(0, t - 0.01), normalized=True)
        b = path.interpolate(min(1, t + 0.01), normalized=True)
        dx, dz = unit((b.x - a.x, b.y - a.y))
        return p.x - dz * offset, 2.72 + 3.28 * sin(pi * t) + dy, p.y + dx * offset

    for i in range(64):
        t, v = i / 64, (i + 1) / 64
        a, b, c, d = deck(t, -2.62), deck(v, -2.62), deck(v, 2.62), deck(t, 2.62)
        panel(a, b, c, d, PIER, 0, UP)
        panel(
            deck(t, -2.62, -0.55),
            deck(t, 2.62, -0.55),
            deck(v, 2.62, -0.55),
            deck(v, -2.62, -0.55),
            LEAD,
            0,
            (0, -1, 0),
        )
        for side in (-2.6, 2.6):
            rod(deck(t, side, -0.21), deck(v, side, -0.21), 0.31, STEEL)
            rod(deck(t, side), deck(t, side, 1.22), 0.051, STEEL, 9, 4)
            rod(deck(t, side, 1.2), deck(v, side, 1.2), 0.075, BRIGHT, 9, 4)
            rod(deck(t, side, 0.21), deck(v, side, 0.21), 0.038, GOLD, 7, 4, light=2.4)
    for j, sign in [(0, -1), (1, 1)]:
        begin = 0.064 if j == 0 else 0.5
        end = 0.5 if j == 0 else 0.936
        a = deck(begin, sign * 3.9)
        b = deck(end, sign * 3.9)

        def arch(t):
            u = 4 * t * (1 - t)
            return (
                a[0] + t * (b[0] - a[0]) - sign * 3.0 * u,
                1.95 + 20.05 * u,
                a[2] + t * (b[2] - a[2]) + sign * 6.2 * u,
            )

        for i in range(36):
            r = 0.58 + 0.24 * (2 * i / 36 - 1) ** 2
            rod(arch(i / 36), arch((i + 1) / 36), r, WHITE, 9, 9)
        for i in range(2, 18):
            t = i / 19
            rod(arch(t), deck(begin + t * (end - begin), sign * 2.5), 0.063, STEEL, 9, 4)
        for x, _, z in [a, b]:
            rod((x, -0.4, z), (x, 2.1, z), 1.88, STONE, 0, 12, 1.2)
    for t in (0.06, 0.5, 0.94):
        p = deck(t)
        rod((p[0], -0.4, p[2]), p, 1.25, STONE, 0, 8, 2.5)
    connect = LineString(FOOTPRINTS[444350728]).buffer(2.3, cap_style="flat")
    solid(connect, 2.05, 2.65, PIER)
    for p, q in rim(connect):
        rod(xyz(p, 3.75), xyz(q, 3.75), 0.083, BRIGHT)


def roof(f, x, z, w, d, y, rise, color, mat=10):
    a, b, c, d0 = [
        f.p(x + i * w / 2, z + j * d / 2, y) for i, j in [(-1, -1), (1, -1), (1, 1), (-1, 1)]
    ]
    r = max(0, (d - w) * 0.5)
    p, q = f.p(x, z - r, y + rise), f.p(x, z + r, y + rise)
    tri(a, p, b, color, mat)
    tri(c, q, d0, color, mat)
    if r:
        panel(a, d0, q, p, color, mat)
        panel(c, b, p, q, color, mat)
        rod(p, q, 0.105, STEEL, 9, 4)
    else:
        tri(a, d0, p, color, mat)
        tri(c, b, p, color, mat)


def wharves():
    # Five finger wharves off Barrack Square, EQ's inner pontoons, Mends
    # Street jetty and the rowing club each use their own measured outline.
    for key in [
        147710571,
        653670860,
        147710574,
        653670862,
        586671901,
        797521376,
        396347491,
        396347489,
        8067081,
        147710584,
        653670861,
        147710572,
    ]:
        poly = polygon(key)
        deck = (
            2.1 if key == 8067081 else (1.05 if key in (797521376, 396347491, 396347489) else 1.85)
        )
        solid(poly, deck - 0.6, deck, PIER)
        for p, q in rim(poly):
            length = dist(p, q)
            pieces = max(1, ceil(length / 7.3))
            if length < 3.1:
                continue
            for i in range(pieces):
                point = add(p, scale(sub(q, p), i / pieces))
                rod(xyz(point, -0.5), xyz(point, deck + 0.36), 0.18, DARK, 0, 6)
                rod(xyz(point, deck + 0.36), xyz(point, deck + 0.54), 0.2, BRIGHT, 0, 6)
            rod(xyz(p, deck - 0.23), xyz(q, deck - 0.23), 0.126, LEAD)
    # Shelter roofs on the two west arms and Mends Street ferry boarding gate.
    for x, z, width, length, angle, y in [
        (196, -7, 6.8, 65, 21, 1.85),
        (234, 9, 5.6, 55, 21, 1.85),
        (-110.8, 1205.5, 7.4, 25, 16.2, 2.1),
        (101, -230, 6.7, 37, 21, 1.05),
    ]:
        f = Frame(x, z, angle)
        roof(f, 0, 0, width, length, y + 3.3, 1.12, (0.56, 0.59, 0.59), 0)
        for s in (-1, 1):
            for j in range(1, round(length / 5.6) + 1):
                a = length * (j - 0.5) / round(length / 5.6) - length * 0.5
                f.beam(
                    (s * (width * 0.5 - 0.44), a, y),
                    (s * (width * 0.5 - 0.44), a, y + 3.57),
                    0.111,
                    BRIGHT,
                    0,
                )
            f.beam(
                (s * 0.499 * width, -length * 0.5, y + 3.3),
                (s * 0.499 * width, length * 0.5, y + 3.3),
                0.136,
                BRIGHT,
            )
    for key in [147713909, 147710576, 147710575, 147710583, 167089597, 147710587]:
        poly = polygon(key)
        y = 2.1 if key == 167089597 else 1.85
        top = y + (7.2 if key == 147710587 else 4.8)
        solid(poly, y - 0.35, top, (0.42, 0.34, 0.28), 2, 3.65, 2.55, LEAD)
        band(poly, top, 0.33, 0.51, BRIGHT)
        f = Frame(poly.centroid.x, poly.centroid.y, 16.2 if key == 167089597 else 21)
        pts = [f.local(*p) for p in closed(poly)]
        w = max(x for x, z in pts) - min(x for x, z in pts)
        d = max(z for x, z in pts) - min(z for x, z in pts)
        if w > d:
            f = Frame(f.x, f.z, 111)
            w, d = d, w
        roof(f, 0, 0, w * 0.95, d * 0.95, top + 0.1, min(w * 0.22, 4.3), (0.43, 0.44, 0.42), 0)
    # The Island's red-tiled Florence Hummerston kiosk and projecting bays.
    solid(polygon(499188513), -0.2, 6.9, BONE, 2, 3.15, 2.15, BRONZE)
    f = Frame(152.7, -98, 13)
    for x, z, w, d, h in [
        (0, 0, 17, 19, 5),
        (-8, 1, 7.8, 10.3, 3.2),
        (7, 1, 8.3, 12, 3.2),
        (0, 7, 9.3, 10.2, 3.3),
    ]:
        roof(f, x, z, w, d, 7.1, h, (0.66, 0.29, 0.155))
    # Spanda's nested stainless loops at the head of the inlet.
    f = Frame(193.763, -268.786, 21)
    for i in range(6):
        h = 5.8 + 4.6 * i
        circle = [
            f.p(0.31 * h * sin(k * pi / 24), 0.02 * i, 2.45 + h * 0.5 * (1 - cos(k * pi / 24)))
            for k in range(49)
        ]
        tube(circle, 0.105 + 0.011 * i, WHITE, 9, 5)


def main():
    for fn in [
        central_park,
        palace,
        brookfield,
        hotel_and_residences,
        secondary_towers,
        bell_tower,
        arch_bridge,
        wharves,
        western_halls,
        south_perth,
        public_realm,
        rooftops,
    ]:
        start = len(mesh)
        fn()
        print(f"{fn.__name__:25} {(len(mesh) - start) // 192:6,} triangles")
    out = ROOT / "data/landmarks.bin"
    out.parent.mkdir(exist_ok=True)
    temp = out.with_suffix(".tmp")
    temp.write_bytes(mesh)
    temp.replace(out)
    print(f"Total: {len(mesh) // 192:,} triangles, {len(mesh):,} bytes")


# Stroke letters on two high-level tenant signs. These are line segments
# placed on the architecture, with no embedded fonts, bitmaps or brand art.
LETTERS = {
    "B": [
        [(0, 0), (0, 1), (0.59, 1), (0.81, 0.85), (0.81, 0.66), (0.6, 0.53), (0, 0.53)],
        [(0.6, 0.53), (0.86, 0.39), (0.86, 0.16), (0.65, 0), (0, 0)],
    ],
    "H": [[(0, 0), (0, 1)], [(0.82, 0), (0.82, 1)], [(0, 0.49), (0.82, 0.49)]],
    "P": [[(0, 0), (0, 1), (0.6, 1), (0.82, 0.84), (0.82, 0.58), (0.65, 0.46), (0, 0.46)]],
    "R": [
        [(0, 0), (0, 1), (0.56, 1), (0.77, 0.83), (0.77, 0.64), (0.56, 0.48), (0, 0.48)],
        [(0.37, 0.48), (0.82, 0)],
    ],
    "I": [[(0.37, 0), (0.37, 1)]],
    "O": [
        [
            (0, 0.28),
            (0, 0.75),
            (0.2, 1),
            (0.61, 1),
            (0.81, 0.75),
            (0.81, 0.25),
            (0.6, 0),
            (0.2, 0),
            (0, 0.28),
        ]
    ],
    "T": [[(0, 1), (0.84, 1)], [(0.42, 1), (0.42, 0)]],
    "N": [[(0, 0), (0, 1), (0.84, 0), (0.84, 1)]],
    " ": [],
}


def lettering(f, text, x, z, y, height, colour, stroke):
    step = height * 1.12
    for idx, c in enumerate(text):
        base = x + (idx - 0.5 * len(text)) * step + 0.15 * height
        for path in LETTERS[c]:
            pts = [f.p(base + a * height, z, y + b * height) for a, b in path]
            tube(pts, 0.5 * stroke, colour, 7, 5, 0.88)


def western_halls():
    # The convention centre has an asymmetric rolled roof, high at the middle.
    # Slice its actual OSM floor plate into parallel strips in its own frame.
    from shapely.affinity import rotate

    outline = polygon(219386986)
    frame = Frame(-230, -373, 27.2)
    poly = rotate(outline, -27.2, origin=(-230, -373))
    xmin, zmin, xmax, zmax = poly.bounds
    y = ground(outline)

    def profile(x, z):
        t = (z - zmin) / (zmax - zmin)
        return y + 12.8 + 10.1 * sin(pi * max(0, min(1, t))) ** 0.89 + 1.5 * cos(x * 0.016)

    def world(x, z):
        return frame.p(x + 230, z + 373, profile(x, z))

    for i in range(42):
        za = zmin + (zmax - zmin) * i / 42
        zb = zmin + (zmax - zmin) * (i + 1) / 42
        strip = poly.intersection(box(xmin - 2, za, xmax + 2, zb))
        for t in constrained_delaunay_triangles(strip).geoms:
            p, q, r = [world(x, z) for x, z in list(t.exterior.coords)[:3]]
            n = unit(cross(sub(q, p), sub(r, p)))
            if n[1] < 0:
                n = scale(n, -1)
            tri(p, q, r, scale((0.77, 0.77, 0.75), 0.97 + 0.05 * rng.random()), 0, n)
    for x in np.arange(xmin + 3, xmax, 8.5):
        pieces = poly.intersection(LineString([(x, zmin - 4), (x, zmax + 4)]))
        for path in get_parts(pieces):
            if path.geom_type == "LineString":
                pts = [add(world(a, b), (0, 0.09, 0)) for a, b in path.segmentize(5).coords]
                tube(pts, 0.105, STEEL, 9, 4)
    base = outline.segmentize(4.5)
    solid(outline, -0.3, y + 10.5, LEAD, 1, 4.6, 3.1, ROOF)

    def top(x, z):
        u, v = frame.local(x, z)
        return profile(u - 230, v - 373)

    sides(base, y + 10.5, top, STEEL)
    for p, q in rim(base):
        rod(xyz(p, top(*p)), xyz(q, top(*q)), 0.29, BRIGHT)
    band(outline, y + 10.5, 0.64, 0.55, STEEL)
    for p, q in rim(outline.simplify(2)):
        n = max(1, round(dist(p, q) / 11))
        for i in range(n):
            pt = add(p, scale(sub(q, p), i / n))
            rod(xyz(pt, 1), xyz(pt, y + 10.6), 0.36, STONE, 0, 6)


def lamp(x, z, base=2.4, h=4.1):
    rod((x, base, z), (x, base + h, z), 0.07, DARK, 0, 5, 0.049)
    rod((x, base + h - 0.08, z), (x, base + h + 0.16, z), 0.184, GOLD, 7, 6, light=3.4)
    rod((x, base + h + 0.16, z), (x, base + h + 0.23, z), 0.23, LEAD, 0, 6)


def cafe(x, z, y, angle):
    f = Frame(x, z, angle)
    rod(f.p(0, 0, y), f.p(0, 0, y + 3.12), 0.045, BRONZE, 0, 5)
    tone = rng.choice([BONE, (0.88, 0.84, 0.75), (0.94, 0.91, 0.85), (0.77, 0.73, 0.65)])
    for j in range(8):
        a, b = j * pi / 4, (j + 1) * pi / 4
        q, r = (
            f.p(1.82 * cos(a), 1.82 * sin(a), y + 2.55),
            f.p(1.82 * cos(b), 1.82 * sin(b), y + 2.55),
        )
        tri(q, f.p(0, 0, y + 3.14), r, scale(tone, 0.94 + 0.06 * (j % 2)))
        panel(q, r, sub(r, (0, 0.14, 0)), sub(q, (0, 0.14, 0)), tone)
    f.box(0, 0, 1.52, 1.08, y + 0.75, y + 0.85, PIER)
    for j in range(4):
        a = j * pi / 2
        u, v = cos(a), sin(a)
        f.box(u, v, 0.48, 0.48, y + 0.38, y + 0.49, DARK)
        f.beam((u, v, y), (u, v, y + 0.4), 0.078, BRONZE, 0, 4)


def pedestrian(x, z, y):
    # Small visitors, only visible as aerial-scale silhouettes.
    f = Frame(x, z, rng.randrange(360))
    skin = rng.choice([(0.66, 0.44, 0.31), (0.53, 0.33, 0.235), (0.8, 0.56, 0.45)])
    cloth = rng.choice(
        [
            (0.24, 0.28, 0.35),
            (0.61, 0.53, 0.45),
            (0.74, 0.76, 0.7),
            (0.55, 0.26, 0.19),
            (0.29, 0.38, 0.48),
        ]
    )
    for i in (-1, 1):
        f.beam((i * 0.11, i * 0.14, y), (i * 0.07, 0, y + 0.82), 0.077, DARK, 0, 4)
        f.beam((i * 0.16, 0, y + 1.36), (i * 0.24, -i * 0.11, y + 0.85), 0.073, skin, 0, 4)
    rod(f.p(0, 0, y + 0.72), f.p(0, 0, y + 1.39), 0.17, cloth, 0, 5, 0.22)
    rod(f.p(0, 0, y + 1.39), f.p(0, 0, y + 1.65), 0.127, skin, 0, 6, 0.115)
    rod(f.p(0, 0, y + 1.61), f.p(0, 0, y + 1.72), 0.128, DARK, 0, 6, 0.059)


def vegetation(x, z, y, scale_factor, kind):
    # Reuse the project tree meshes on the island and in raised planters.
    if kind not in vegetation.templates:
        source = ROOT / "data" / f"tree{kind}.bin"
        vegetation.templates[kind] = np.fromfile(source, dtype="<f4").reshape(-1, 16)
    arr = vegetation.templates[kind].copy()
    a = rng.uniform(0, 2 * pi)
    rotation = np.array([[cos(a), -sin(a)], [sin(a), cos(a)]], dtype="f4")
    arr[:, [0, 2]] = arr[:, [0, 2]] @ rotation
    arr[:, [4, 6]] = arr[:, [4, 6]] @ rotation
    arr[:, :3] = arr[:, :3] * scale_factor + (x, y - 0.08, z)
    arr[:, 12:15] *= (rng.uniform(0.88, 1.24), rng.uniform(0.91, 1.16), rng.uniform(0.83, 1.07))
    mesh.extend(arr.astype("<f4", copy=False).tobytes())


vegetation.templates = {}


def public_realm():
    water = from_wkb((ROOT / "geo/river.wkb").read_bytes())
    waterside = water.boundary.intersection(box(2, -309, 375, -35))
    kiosk = polygon(499188513)
    paths = [
        LineString([(116, -47), (133, -68), (161, -76), (185, -84)]),
        LineString([(133, -68), (136, -104), (154, -123), (174, -105), (175, -79)]),
    ]
    # Casino-style glow would overwhelm the quay, so use tiny lamp caps with
    # a warm filament tint. Low stone benches punctuate the paving ribbons.
    for i in range(7):
        d = 0.25 + 1.34 * i
        boundary = water.buffer(d + 0.92, quad_segs=3).difference(water.buffer(d, quad_segs=3))
        strip = boundary.intersection(box(33, -297, 263, -133))
        for piece in get_parts(strip.simplify(0.27)):
            if piece.area > 0.13:
                slab(
                    piece,
                    2.481,
                    [(0.57, 0.56, 0.53), (0.45, 0.44, 0.42), (0.68, 0.66, 0.62)][i % 3],
                    0,
                )
    for line in get_parts(waterside):
        if line.length < 45:
            continue
        for i in np.arange(2.0, line.length - 4, 13.5):
            x, z = line.interpolate(i).coords[0]
            a = line.interpolate(i - 1.5).coords[0]
            b = line.interpolate(i + 1.5).coords[0]
            dx, dz = unit(sub(b, a))
            offset = 1 if water.contains(Point(x - dz, z + dx)) else -1
            a1, b1 = x + offset * dz * 1.27, z - offset * dx * 1.27
            if 48 < x < 95 and z > -128:
                continue
            lamp(a1, b1, h=3.75)
            if i % 27 < 8:
                f = Frame(a1, b1, degrees(atan2(dz, dx)))
                f.box(2.8, 0.0, 3.5, 0.85, 2.46, 2.93, STONE)
                f.box(2.8, 0.0, 3.63, 0.93, 2.93, 3.02, PIER)
            if x > 76:
                for _ in range(rng.randrange(1, 5)):
                    xx = x + offset * dz * rng.uniform(2.3, 5.4) + dx * rng.uniform(-3, 3)
                    zz = z - offset * dx * rng.uniform(2.3, 5.4) + dz * rng.uniform(-3, 3)
                    if water.distance(Point(xx, zz)) > 1.3:
                        pedestrian(xx, zz, 2.5)
    # Set out island gardens to respect the measured water boundary, two major
    # paths and the kiosk. The low ornamental planting fills the waterline.
    for i in range(145):
        p = Point(rng.uniform(106, 184), rng.uniform(-125, -29))
        if (
            water.distance(p) < 2.1
            or kiosk.distance(p) < 2.1
            or min(line.distance(p) for line in paths) < 2.7
        ):
            continue
        size = rng.uniform(0.33, 0.84)
        vegetation(p.x, p.y, 2.37, size, rng.choice([0, 1, 2, 3, 4, 4]))
        for j in range(2):
            vegetation(
                p.x + rng.uniform(-1.5, 1.5),
                p.y + rng.uniform(-1.5, 1.5),
                2.12,
                rng.uniform(0.11, 0.27),
                rng.choice([0, 1, 2]),
            )
    for x, z in [
        (135, -91),
        (135, -96),
        (141, -87),
        (145, -84),
        (151, -81),
        (156, -81),
        (161, -84),
        (169, -91),
        (169, -97),
        (168, -101),
        (281, -87),
        (286, -85),
        (290, -84),
        (302, -79),
        (205, -269),
        (209, -267),
        (213, -265),
        (218, -265),
        (119, -294),
        (124, -292),
        (232, -60),
        (237, -57),
        (246, -54),
        (251, -52),
        (269, -49),
        (273, -48),
        (-139, 1249),
        (-142, 1254),
    ]:
        if water.distance(Point(x, z)) > 1:
            cafe(x, z, 2.47 if z < 0 else 2.12, rng.uniform(0, 60))
    for x, z in [
        (285, -77),
        (294, -74),
        (310, -69),
        (318, -66),
        (324, -62),
        (334, -58),
        (355, -67),
        (326, -110),
        (332, -126),
        (338, -142),
        (346, -158),
        (353, -175),
        (181, -115),
        (106, -285),
        (89, -256),
        (83, -240),
        (76, -223),
        (70, -208),
    ]:
        vegetation(x, z, 2.39, rng.uniform(0.86, 1.18), 4)
    # Three big stepped runs in the Bell Tower forecourt and a thin reflecting
    # pool to anchor its copper sails to the plaza.
    f = Frame(304, -114, 21)
    pool = f.rect(0, 2, 21, 33).buffer(2.6)
    solid(pool, 2.39, 2.68, LEAD, 0, roof=LEAD)
    slab(pool.buffer(-0.64), 2.69, (0.19, 0.35, 0.35), 3)
    for i in range(3):
        f.box(0, 18.1 + i * 0.67, 21 + i * 0.8, 0.69, 2.4, 2.68 - i * 0.09, STONE)
    for k in (-1, 1):
        for v in range(-3, 5):
            x, z = f.point(14 * k, v * 6.1)
            if v % 2 == 0:
                lamp(x, z, h=4.95)
            for _ in range(3):
                pedestrian(x + rng.uniform(-1.7, 1.7), z + rng.uniform(-2.3, 2.3), 2.45)
    for i in range(34):
        x, z = f.point(rng.uniform(-15, 16), rng.uniform(20, 34))
        pedestrian(x, z, 2.46)
    for (x, z), length in [
        ((197, -7), 52),
        ((235, 10), 47),
        ((274, 10), 59),
        ((312, 27), 52),
        ((354, 23), 57),
    ]:
        f = Frame(x, z)
        for a in range(0, length, 10):
            lamp(*f.point(3.72, a - length / 2), 1.85, 3.35)
            for _ in range(2):
                pedestrian(*f.point(rng.uniform(-3, 3), a - length / 2 + rng.random() * 3), 1.85)


def rooftops():
    for key, low, avoid in [
        (843411863, 17.6, 744236674),
        (1122262507, 16.9, 744236673),
        (1134731945, 14.5, 1134731944),
        (1460944447, 16.5, 1126935854),
        (1532304557, 16.2, 1532304556),
    ]:
        podium = polygon(key)
        tower = polygon(avoid)
        if key == 1460944447:
            tower = tower.union(polygon(1126935855)).union(polygon(1126935856))
        for p, q in rim(podium):
            if dist(p, q) < 3:
                continue
            rod(xyz(p, low + 1.06), xyz(q, low + 1.06), 0.076, STEEL, 9, 4)
            for i in range(max(1, round(dist(p, q) / 2.25))):
                point = add(p, scale(sub(q, p), i / max(1, round(dist(p, q) / 2.25))))
                rod(xyz(point, low), xyz(point, low + 1.06), 0.056, STEEL, 9, 4)
        edge = podium.buffer(-2.4).exterior
        for d in np.arange(1.0, edge.length, 3.85):
            p = edge.interpolate(d)
            if tower.distance(p) < 2.15:
                continue
            if key == 1532304557 and 396 < p.x < 420 and p.y > -68:
                continue
            f = Frame(p.x, p.y)
            f.box(0, 0, 2.4, 1.9, low, low + 0.69, STONE, 0, roof=BRONZE)
            vegetation(p.x, p.y, low + 0.68, rng.uniform(0.16, 0.39), rng.choice([0, 1, 2, 4]))
    # Service compounds with exhaust grilles, shelter rails and access routes.
    for key, h in [
        (1134731944, 135),
        (1566514457, 87),
        (554216668, 69),
        (469596532, 149),
        (500193628, 130),
        (45126357, 163),
        (146856851, 137),
        (554203651, 109),
    ]:
        poly = polygon(key)
        y = h + ground(poly) - 0.4
        center = poly.representative_point()
        inner = poly.buffer(-2.5)
        f = Frame(center.x, center.y)
        size = min(19, poly.boundary.distance(center) * 1.1)
        for i in range(36):
            x, z = rng.uniform(-32, 32), rng.uniform(-24, 24)
            unit = f.rect(x, z, 4.0, 3.5)
            if not inner.contains(unit) or unit.intersects(f.rect(0, 0, size + 2, size * 0.75 + 2)):
                continue
            h0 = y + rng.uniform(0.62, 2.3)
            f.box(x, z, 3.18, 2.1, y, h0, STEEL, 0, roof=LEAD)
            for q in range(5):
                f.box(x + (q - 2) * 0.52, z, 0.18, 1.88, h0, h0 + 0.2, STEEL, 9)
            f.beam((x, z, y + 0.3), (0, 0, y + 0.3), 0.19, STEEL, 9, 5)
        for p, q in rim(poly):
            if dist(p, q) > 6.5:
                rod(xyz(p, y + 1.1), xyz(q, y + 1.1), 0.067, STEEL, 9, 4)
                for i in range(1, ceil(dist(p, q) / 2)):
                    b = add(p, scale(sub(q, p), i / ceil(dist(p, q) / 2)))
                    rod(xyz(b, y), xyz(b, y + 1.1), 0.046, STEEL, 9, 4)


def civic_crown(f, roof_y, crest):
    """Raking glass screen over the sky deck. The high edge faces the junction."""
    # A glazed room sits behind an open veil of silver blades. The sides of
    # the veil follow an ellipse, with continuous horizontal steel purlins.
    hub = -7.25
    rx, rz = 12.75, 9.32
    steps = 56

    def screen(i, outset=0):
        a = i * 2 * pi / steps
        return f.point(hub + (rx + outset) * cos(a), (rz + outset) * sin(a))

    def rake(i):
        return crest - 3.65 - 8.5 * (0.5 + 0.5 * cos(i * 2 * pi / steps))

    drum = Polygon([screen(i, -0.7) for i in range(steps)])
    solid(drum, roof_y, roof_y + 3.4, (0.17, 0.35, 0.39), 1, 3.4, 1.33, LEAD)
    band(drum, roof_y + 3.43, 0.21, 0.19, BRIGHT)
    # Thin paired rails, a reflective parapet and actual gaps above it let
    # sky and the opposing side of the lattice show through at grazing angles.
    for i in range(steps):
        p, q = screen(i), screen(i + 1)
        h1, h2 = rake(i), rake(i + 1)
        n = unit((q[1] - p[1], 0, p[0] - q[0]))
        top1, top2 = h1 - 0.78, h2 - 0.78
        sill = roof_y + 3.05
        pane = (0.16, 0.36, 0.46) if i % 6 else (0.16, 0.29, 0.42)
        panel(xyz(p, sill), xyz(q, sill), xyz(q, top2), xyz(p, top1), pane, 3, n)
        for frac in (0.33, 0.67, 1.0):
            y1 = sill + (top1 - sill) * frac
            y2 = sill + (top2 - sill) * frac
            rod(xyz(p, y1), xyz(q, y2), 0.066, LEAD, 0, 4)
        rod(xyz(p, h1), xyz(q, h2), 0.092, STEEL, 9, 5)
        rod(xyz(screen(i, -0.63), h1 - 0.3), xyz(screen(i + 1, -0.63), h2 - 0.3), 0.068, DARK, 9, 4)
        rod(xyz(p, h1), xyz(screen(i, -0.63), h1 - 0.3), 0.05, STEEL, 9, 4)
        # Narrow blue wash at night, spaced off the outer blade face.
        rod(
            xyz(screen(i, 0.1), sill),
            xyz(screen(i, 0.1), top1),
            0.056,
            (0.15, 0.48, 1.0),
            7,
            4,
            light=1.24,
        )
        fin = screen(i, 0.23)
        lift = max(0, 1 - abs(i - steps / 2) / 10)
        rod(xyz(fin, roof_y), xyz(fin, h1 + 0.58 + 3.07 * lift**2), 0.106, WHITE, 0, 5)
    # Eastern plant room, inset from the penthouse parapet.
    f.box(11.6, 0, 12.1, 14.8, roof_y, roof_y + 3.85, DARK, 0, roof=LEAD)
    for i in range(8):
        f.box(
            8.2 + (i % 4) * 2.28,
            4 if i // 4 else -4,
            1.85,
            3.2,
            roof_y + 3.85,
            roof_y + 4.5,
            STEEL,
            9,
            roof=LEAD,
        )


def civic_heart():
    high, low = polygon(1178701732), polygon(1178701731)
    # X follows Mill Point Road to Mends St. Z points across the deck towards
    # Labouchere Rd. Retain the surveyed map centres of both tower outlines.
    f = Frame(high.centroid.x, high.centroid.y, 34.5)
    m = Frame(low.centroid.x, low.centroid.y, 35.1)
    base = ground(high)
    deck = base + 13.15
    roof_y = base + 128.7
    gap = (roof_y - deck) / 33
    glass = (0.21, 0.345, 0.414)
    charcoal = (0.105, 0.127, 0.151)
    ivory = (0.895, 0.889, 0.828)
    biscuit = (0.675, 0.602, 0.515)
    amber = (1.0, 0.80, 0.53)

    # The courtyard fits between the street frontages, leaving the heritage
    # post office at the Mill Point / Mends St corner clear of the new podium.
    podium = (
        f.shape(
            [
                (-35, -12),
                (57, -15.7),
                (58, 7.1),
                (85, 7.1),
                (85, 52),
                (51, 52),
                (40, 48),
                (5, 26),
                (-31, 1),
            ]
        )
        .buffer(-4.6)
        .buffer(4.6, quad_segs=5)
    )
    solid(podium, -0.25, deck, glass, 1, 4.36, 2.18, STONE)
    for h, mat, col, d in [
        (4.45, 0, ivory, 0.36),
        (8.7, 9, BRONZE, 0.24),
        (13.15, 0, BRIGHT, 0.48),
    ]:
        band(podium, base + h, d, 0.48, col, mat)
    for a, b in rim(podium):
        count = max(1, round(dist(a, b) / 4.1))
        for j in range(count):
            pt = add(a, scale(sub(b, a), j / count))
            rod(xyz(pt, base - 1.2), xyz(pt, deck - 0.05), 0.165, DARK, 0, 5)
    # A recessed entrance and round multistorey glazed corner at the fork.
    nose = f.point(-26.9, -4.7)
    foyer = Point(*nose).buffer(7.3, quad_segs=10)
    solid(foyer, base - 0.63, deck + 1.04, (0.18, 0.305, 0.356), 1, 4.49, 1.3, LEAD)
    ribs(foyer, base - 0.32, deck + 1.2, 0.123, STEEL)
    band(foyer, deck + 1.20, 0.38, 0.34, ivory)
    canopy = podium.buffer(1.52).union(foyer.buffer(1.28))
    band(canopy, base + 4.42, 0.33, 0.13, ivory)
    slab(canopy.difference(podium), base + 4.4, BRIGHT, 0)
    sides(canopy, base + 4.03, base + 4.16, amber, 14, 1.05)
    # Labouchere Road has long perforated screens alternating with shop glazing.
    shop = Frame(*f.point(5, 26), 34.5 + 32.15)
    for start in (1.2, 21.8):
        shop.box(start + 8.7, 0.08, 17.4, 0.65, base + 4.75, deck - 0.5, LEAD)
        for i in range(30):
            x = start + 0.32 + i * 0.573
            shop.box(x, 0.5, 0.375, 0.37, base + 4.85, deck - 0.49, BRIGHT if i % 5 else biscuit)
    for index in range(10):
        x = -17.5 + index * 7.2
        z = -12.5 - 0.04 * (x + 17.5)
        f.box(x, z, 5.42, 0.58, base + 4.65, base + 4.87, amber, 7, 1.2)
        f.box(x, z, 0.46, 0.64, base + 4.51, deck - 0.12, STONE)
    # Amenity court, wet edge pool, perimeter coping, pergola and sun lounges.
    pool = f.rect(33.7, 8.55, 10, 25.1).buffer(-3.7).buffer(3.7, quad_segs=6)
    solid(pool, deck, deck + 0.44, ivory)
    solid(pool.buffer(-0.54), deck + 0.44, deck + 0.50, (0.19, 0.71, 0.78), 3)
    slab(pool.buffer(-0.54), deck + 0.51, (0.16, 0.73, 0.81), 3)
    for row in range(7):
        f.box(25.6, -0.4 + row * 3.15, 2.34, 0.88, deck + 0.04, deck + 0.43, ivory)
        f.box(24.8, -0.4 + row * 3.15, 0.72, 0.86, deck + 0.44, deck + 0.64, BRIGHT)
    for i in range(5):
        x, z = 24.8 + i * 4.4, 27.6
        for dz in (-2.85, 2.85):
            f.box(x, z + dz, 0.25, 0.25, deck, deck + 3.32, BRIGHT)
        f.box(x, z, 4.43, 6.5, deck + 3.27, deck + 3.54, WHITE)
    for i in range(6):
        z = -0.75 + i * 4.67
        f.box(42.95, z, 2.7, 4.0, deck, deck + 0.7, BONE, roof=BRONZE)

    # Keep the decorative sequence deterministic across adjacent buildings.
    def furnishings(n):
        return [
            rng.choice((BRONZE, DARK, BONE)) if rng.uniform(0, 1) < 0.32 else None for _ in range(n)
        ]

    tall_furniture = furnishings(33 * 23)
    low_furniture = furnishings(16 * 16)

    # Rounded, floor-to-ceiling curtain wall and inset apartment wings. The
    # aluminium glazing bars continue uninterrupted through the floor spandrels.
    arc = [
        f.point(-9.65 + 10.74 * cos(pi * 0.5 + i * pi / 32), 10.74 * sin(pi * 0.5 + i * pi / 32))
        for i in range(33)
    ]
    crescent = Polygon(arc + [f.point(-5.63, -10.74), f.point(-5.63, 10.74)])
    solid(crescent, deck - 0.48, roof_y, (0.185, 0.327, 0.414), 1, gap, 1.31, ROOF)
    radial = list(rim(crescent))
    for a, b in radial:
        if dist(a, b) < 2:
            rod(xyz(a, deck - 0.38), xyz(a, roof_y + 0.19), 0.077, LEAD, 9, 4)
    # These golden strips are restricted to the rounded corner. The dark
    # continuous bands between them are physically recessed slab edges.
    for i in range(34):
        h = deck + i * gap
        band(crescent, h + 0.09, 0.238, 0.121, charcoal)
        if i % 6 == 0 or i == 33:
            outer = crescent.buffer(0.145, join_style="mitre")
            sides(outer, h - 0.13, h + 0.10, amber, 14, 2.18)
            sides(outer, h + 0.10, h + 0.205, ivory)
    main = f.rect(6.51, 0, 24.93, 18.43)
    solid(main, deck - 0.18, roof_y, glass, 1, gap, 1.32, ROOF)
    f.box(10.94, 0, 12.95, 19.83, roof_y - 4.1, roof_y, glass, 1, 3.91, 1.59, ROOF)

    def apartment_side(frame, side, left, right, depth, h, pitch, tone, seats):
        """Open balconies. The solid wall, floor, individual glass panels
        and dividers live at different depths so lighting changes with angle."""
        width = right - left
        c = (left + right) * 0.5
        frame.box(c, side * (depth - 1.25), width, 2.50, h - 0.28, h, tone)
        n = max(1, round(width / 2.33))
        for j in range(n):
            a = left + width * j / n + 0.025
            b = left + width * (j + 1) / n - 0.025
            edge = side * (depth - 0.09)
            pa, pb = frame.point(a, edge), frame.point(b, edge)
            panel(
                xyz(pa, h + 0.04),
                xyz(pb, h + 0.04),
                xyz(pb, h + 1.11),
                xyz(pa, h + 1.11),
                (0.29, 0.43, 0.49),
                3,
                (-side * frame.s, 0, side * frame.c),
            )
        frame.beam((left, edge, h + 1.13), (right, edge, h + 1.13), 0.044, STEEL, 9, 4)
        for j, colour in enumerate(seats):
            x = left + width * (j + 0.5) / len(seats)
            if colour and x > left + 0.77 and x < right - 0.77:
                frame.box(x, side * (depth - 1.1), 1.26, 0.69, h + 0.11, h + 0.51, colour)
                frame.box(x, side * (depth - 1.39), 1.26, 0.12, h + 0.5, h + 0.87, colour)
            if j > 0:
                frame.box(
                    left + width * j / len(seats),
                    side * (depth - 1.35),
                    0.12,
                    2.38,
                    h,
                    h + pitch,
                    LEAD,
                )

    for side in (-1, 1):
        for i in range(32):
            y = deck + i * gap
            k = i * 23 + (0 if side < 0 else 8)
            apartment_side(f, side, -5.55, -1.51, 11.3, y, gap, ivory, tall_furniture[k : k + 1])
            apartment_side(
                f, side, 6.79, 18.95, 11.35, y, gap, ivory, tall_furniture[k + 1 : k + 4]
            )
        for h in (roof_y - gap, roof_y):
            f.box(6.78, side * 10.32, 24.6, 2.17, h - 0.39, h + 0.07, ivory)
        # Dark service spines framed by white fins rise above the parapet.
        f.box(2.64, side * 9.96, 8.7, 2.41, deck - 0.38, roof_y + 7.08, glass, 1, gap, 1.52, LEAD)
        for x in (-0.53, 5.81):
            f.box(x, side * 11.21, 2.8, 0.79, deck - 0.31, roof_y + 7.31, charcoal)
            for dx in (-1.45, 0, 1.45):
                f.box(x + dx, side * 11.63, 0.18, 0.31, deck - 0.33, roof_y + 7.52, WHITE)
            for i in range(33 * 4 + 8):
                y = deck + i * gap / 4
                f.box(x, side * 11.625, 2.76, 0.09, y - 0.025, y + 0.025, LEAD)
        for x in (-5.6, 7.38, 18.78):
            f.box(x, side * 10.69, 0.42, 1.54, deck, roof_y - gap, BRIGHT)
    # Pale end edges and dark inset window bays read from Mends Street.
    for z in (-8.76, 0, 8.76):
        f.box(18.99, z, 0.36, 0.51, deck, roof_y, BRIGHT)
    for i in range(34):
        h = deck + i * gap
        f.box(18.96, 0, 0.41, 18.4, h - 0.20, h + 0.074, LEAD)
    civic_crown(f, roof_y, base + 147.5)

    # Mends Tower: white wraparound balconies turning curved corners, full
    # height window piers and a darker recessed penthouse with plant on top.
    end = ground(low) + 68.7
    pitch = (end - deck) / 16
    body = m.rect(0, 0, 29.25, 19.2).buffer(-1.63).buffer(1.63, quad_segs=4)
    solid(body, deck - 0.5, end, (0.29, 0.369, 0.398), 1, pitch, 1.47, ROOF)
    lip = m.rect(0, 0, 32.18, 23.5).buffer(-3.12).buffer(3.12, quad_segs=5)
    for i in range(17):
        y = deck + i * pitch
        sides(lip, y - 0.32, y, ivory)
        slab(lip.difference(body), y, BRIGHT, 0)
        if i < 16:
            sides(lip.buffer(-0.13, join_style="mitre"), y, y + 1.0, (0.25, 0.34, 0.37), 3)
            if i % 4 == 0:
                sides(lip.buffer(0.03), y - 0.13, y - 0.02, amber, 7, 1.3)
        for side in (-1, 1):
            if i < 15:
                for j in range(6):
                    colour = low_furniture[i * 16 + j + (0 if side < 0 else 8)]
                    if colour:
                        m.box(-11 + j * 4.4, side * 10.53, 1.56, 0.73, y + 0.09, y + 0.49, colour)
    for side in (-1, 1):
        for x in (-12.6, -8.1, -4.8, 0.25, 5.21, 9.58, 12.65):
            m.box(x, side * 10.67, 0.23, 2.23, deck, end - pitch, ivory)
        for z in (-6.15, 6.15):
            m.box(side * 15.5, z, 1.36, 1.21, deck, end - 0.08, BRIGHT)
        m.box(
            side * 15.33,
            0,
            1.76,
            10.44,
            deck,
            end + 0.12,
            (0.15, 0.235, 0.278),
            1,
            pitch,
            2.05,
            LEAD,
        )
        for i in range(16):
            y = deck + i * pitch
            m.box(side * 16.3, 0, 0.15, 10.49, y - 0.25, y + 0.085, DARK)
    m.box(0, 0, 19.34, 12.74, end, end + 1.45, DARK, roof=ROOF)
    plant(m, end + 1.45, 13.4, 8.4)
    return f, deck


def south_perth():
    """Civic Heart and its neighbour across Mill Point Road, Aurelia."""
    site, deck = civic_heart()
    poly = polygon(922031404)
    y = ground(poly)
    solid(poly, -0.15, y + 12.85, (0.235, 0.29, 0.32), 1, 4.22, 2.45, ROOF)
    for i, tone in [(1, BRIGHT), (2, BRONZE), (3, DARK)]:
        band(poly, y + 4.3 * i, 0.93, 0.43, tone)
    for p, q in rim(poly):
        groups = max(1, round(dist(p, q) / 4.7))
        for j in range(groups):
            a = add(p, scale(sub(q, p), j / groups))
            rod(xyz(a, y - 0.3), xyz(a, y + 12.8), 0.22, LEAD, 0, 5)
    podium, top = y + 13, y + 71.5
    levels, crown_height = 17, 4.3
    f = Frame(poly.centroid.x, poly.centroid.y, 33)
    tower = f.rect(0, -2, 36, 24).buffer(-1.7).buffer(1.7, quad_segs=3)
    pitch = (top - podium - crown_height) / levels
    roof_y = top - crown_height
    tone = (0.34, 0.39, 0.41)
    solid(tower, podium - 0.2, roof_y, tone, 1, pitch, 1.66, ROOF)
    for i in range(levels + 1):
        floor = podium + i * pitch
        projection = 1.46 if i % 6 else 1.57
        band(tower, floor, 0.25, projection, BONE if i % 5 else BRIGHT)
        railing = tower.buffer(projection - 0.14, join_style="mitre")
        for p, q in rim(railing):
            length = dist(p, q)
            if length < 3:
                continue
            d = unit(sub(q, p))
            normal = (d[1], 0, -d[0])
            pieces = ceil(length / 5.8)
            for j in range(pieces):
                start = add(p, scale(d, length * j / pieces + 0.08))
                end = add(p, scale(d, length * (j + 1) / pieces - 0.08))
                panel(
                    xyz(start, floor),
                    xyz(end, floor),
                    xyz(end, floor + 1.05),
                    xyz(start, floor + 1.05),
                    (0.28, 0.34, 0.38),
                    3,
                    normal,
                )
                rod(xyz(start, floor + 1.09), xyz(end, floor + 1.09), 0.046, STEEL, 9, 4)
                if i < levels:
                    rod(xyz(start, floor), xyz(start, floor + pitch), 0.102, STEEL, 9, 4)
                    if rng.uniform(0, 1) < 0.32:
                        u = scale(d, 1.5)
                        offset = scale((d[1], -d[0]), -0.84)
                        pos = add(add(start, u), offset)
                        balcony = Frame(*pos, degrees(atan2(d[1], d[0])))
                        balcony.box(
                            0,
                            0,
                            1.43,
                            0.59,
                            floor + 0.12,
                            floor + 0.61,
                            rng.choice([BRONZE, DARK, BONE]),
                        )
                        balcony.box(0, -0.25, 1.44, 0.13, floor + 0.59, floor + 0.94, LEAD)
    for p, q in rim(tower.buffer(1.4, join_style="mitre")):
        if dist(p, q) > 12:
            for offset in (0.08, 0.57, 0.93):
                m = add(p, scale(sub(q, p), offset))
                ax = Frame(*m, degrees(atan2(q[1] - p[1], q[0] - p[0])))
                ax.box(
                    0,
                    0,
                    1.31,
                    0.85,
                    podium - 0.18,
                    roof_y + 0.46,
                    BONE,
                )
    solid(tower.buffer(-0.63), roof_y + 0.02, roof_y + 1.8, DARK, 0, roof=ROOF)
    plant(f, roof_y + 1.8, 12.6, 8.8)
    solid(tower.buffer(-0.65), roof_y + 1.8, top - 0.75, DARK, 0, roof=LEAD)
    band(tower, top - 0.75, 0.54, 0.04, DARK)
    for j in range(4):
        f.beam((-5.6, 4 + j * 0.41, roof_y + 2.2), (5.6, 4 + j * 0.41, roof_y + 2.2), 0.13, STEEL)

    for i in range(6):
        x, z = site.point(42.95, -0.75 + i * 4.67)
        vegetation(x, z, deck + 0.72, 0.23, 4)
    f = Frame(poly.centroid.x, poly.centroid.y, 34)
    y = ground(poly) + 13
    f.box(0, 17, 25, 6.5, y, y + 0.26, BRIGHT)
    f.box(0, 17, 24, 5.6, y + 0.25, y + 0.34, (0.21, 0.53, 0.59), 3)
    for x in range(-14, 15, 4):
        f.box(x, 12.9, 2.1, 0.7, y, y + 0.34, WHITE)


if __name__ == "__main__":
    main()
