"""Procedural crowns, Perth roadside trees and parkland scattering."""

import json
import pickle
import sys
from pathlib import Path
from math import sin, cos, tau
from collections import Counter
import numpy as np
from PIL import Image, ImageDraw
from meshes import Mesh, scaled

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "geo"))
from terrain import height

DATA = ROOT / "data"
RNG = np.random.default_rng(84595)
TRUNK = (0.32, 0.282, 0.242)
PALE = (0.47, 0.436, 0.389)
CANOPY = [
    (0.281, 0.346, 0.247),
    (0.235, 0.307, 0.209),
    (0.224, 0.290, 0.205),
    (0.319, 0.365, 0.224),
    (0.32, 0.389, 0.173),
    (0.258, 0.32, 0.162),
    (0.266, 0.34, 0.203),
    (0.28, 0.36, 0.212),
]


def lobe(m, center, radii, color, steps, rings, exposure):
    cx, cy, cz = center
    rx, ry, rz = radii
    verts = []
    phase = RNG.uniform(0, tau)
    for j in range(rings + 1):
        row = []
        v = (j / rings - 0.5) * tau / 2
        for i in range(steps if j != 0 and j != rings else 1):
            u = tau * (i + RNG.uniform(-0.20, 0.20)) / steps + phase + j * 0.36
            k = RNG.uniform(0.78, 1.22)
            unit = np.array([cos(u) * cos(v), sin(v), sin(u) * cos(v)])
            p = np.array(center) + np.array(radii) * unit * k
            gradient = unit / np.array(radii) + RNG.normal(0, 0.055, 3)
            gradient /= np.linalg.norm(gradient)
            light = (
                0.77 + 0.17 * sin(v) + 0.065 * (p[1] - cy) / ry + RNG.uniform(-0.07, 0.07)
            ) * exposure
            row.append((p, gradient, light))
        verts.append(row if len(row) > 1 else row * steps)
    for j in range(rings):
        for i in range(steps):
            q = (i + 1) % steps
            a, b, c, d = verts[j][i], verts[j][q], verts[j + 1][q], verts[j + 1][i]
            for p0, p1, p2 in [(a, b, c), (a, c, d)]:
                xyz, norm, ao = zip(p0, p1, p2)
                m.tri(*xyz, color, 6, min(0.99, 0.4 + cy * 0.045), normals=norm, ao=ao)


def leaf_sprays(mesh, centre, radii, color, exposure, count=13):
    """Ragged sheets emerging at different angles on the outside of each limb."""
    origin = np.array(centre)
    # Golden-angle spiral on an ellipsoid with a random start azimuth.
    phase = RNG.uniform(0, tau)
    for n in range(count):
        az = phase + 2.399 * n
        y = RNG.uniform(-0.65, 1.0)
        c = (1 - y * y) ** 0.5
        direction = np.array((cos(az) * c, y, sin(az) * c))
        outward = np.array([cos(az), RNG.uniform(-0.58, 0.69), sin(az)])
        across = np.array([-sin(az), RNG.uniform(-0.22, 0.24), cos(az)])
        origin_leaf = origin + direction * radii * RNG.uniform(0.79, 1.13)
        half = RNG.uniform(0.38, 0.83) * min(1.4, radii[0])
        albedo = scaled(color, exposure * RNG.uniform(0.82, 1.14) * (0.94 + 0.19 * y))
        # Leaves tilt away from the local branch. Gradients use a blend of
        # outward and up directions, like a collection of facing leaf blades.
        verts = []
        normals = []
        shade = []
        mid = origin_leaf + 0.12 * half * np.array([0, 1.0, 0])
        for i in range(6):
            a = tau * (i + RNG.uniform(-0.22, 0.22)) / 6.0
            edge = half * (across * cos(a) * 0.72 + outward * sin(a)) * RNG.uniform(0.72, 1.32)
            p = origin_leaf + edge
            p[1] -= RNG.uniform(0.07, 0.65) * half
            verts.append(p)
            normal = direction * 0.58 + edge * 0.80 + np.array([0, 0.83, 0]) + RNG.normal(0, 0.13, 3)
            normals.append(normal / np.linalg.norm(normal))
            shade.append(RNG.uniform(0.69, 1.04))
        normal = direction * 0.55 + np.array([0, 1.0, 0])
        normal /= np.linalg.norm(normal)
        for i in range(6):
            j = (i + 1) % 6
            mesh.tri(
                mid,
                verts[i],
                verts[j],
                albedo,
                6,
                1.3,
                normals=(normal, normals[i], normals[j]),
                ao=(1.0, shade[i], shade[j]),
            )


def broadleaf(kind):
    m = Mesh()
    shade = CANOPY[kind]
    bark = PALE if kind in (0, 3, 5) else TRUNK
    if kind < 4:
        h = [8.2, 6.1, 9.35, 6.75][kind]
        width = [3.95, 4.7, 2.95, 4.05][kind]
        stem = (0.22, h * 0.54, -0.18)
        m.tube((0, -0.52, 0), stem, 0.26, bark, sides=7, taper=0.59)
        n = [13, 12, 11, 11][kind]
        for i in range(n):
            a = i * 2.39 + RNG.uniform(-0.20, 0.20)
            r = width * (1 - i / n) ** 0.61 * RNG.uniform(0.58, 1.21)
            y = h + (i / n - 0.48) * h * 0.52 + RNG.uniform(-0.69, 0.69)
            c = (r * cos(a) + 0.35 * sin(0.6 * y), y, r * sin(a) * (0.75 if kind == 2 else 1.0))
            base = (0.19, stem[1] * RNG.uniform(0.55, 1.1), -0.16)
            elbow = ((base[0] + c[0]) * 0.5, base[1] + (y - base[1]) * 0.33, (base[2] + c[2]) * 0.53)
            m.tube(base, elbow, 0.14, bark, sides=4, taper=0.63)
            m.tube(elbow, c, 0.093, bark, sides=4, taper=0.24)
            s = RNG.uniform(0.32, 0.55) * width
            radii = (s, s * ([0.70, 0.90, 1.30, 0.58][kind]), s * 0.95)
            blade = scaled(shade, RNG.uniform(0.90, 1.15))
            lobe(m, c, radii, blade, 6, 4, 0.90 + i / n * 0.17)
            leaf_sprays(m, c, radii, blade, 0.90 + i / n * 0.21)
            if i % 2 == 0:
                c = (c[0] * 1.16, c[1] - 0.76, c[2] * 1.16)
                lobe(m, c, (s * 0.61, s * 0.55, s * 0.52), scaled(shade, 1.05), 5, 3, 0.88)
                leaf_sprays(m, c, (s * 0.69, s * 0.59, s * 0.71), blade, 0.90, 5)
    else:
        m.tube((0, -0.75, 0), (0.25, 5.4, 0), 0.29, bark, sides=3, taper=0.5)
        for i in range(3):
            a = i * 2.4
            r = [2.05, 1.82, 0.66][i]
            y = [5.34, 6.23, 7.75][i]
            lobe(
                m,
                (r * cos(a), y, r * sin(a)),
                (3.15, 3.13 if kind == 5 else 2.48, 3.19),
                shade,
                5,
                3,
                1.05 + 0.09 * i,
            )
    return m.array()


def palm():
    m = Mesh()
    m.tube((0, -0.4, 0), (0.16, 8.2, -0.06), 0.26, (0.37, 0.282, 0.19), sides=8, taper=0.76)
    m.tube((0.16, 8.1, -0.06), (0.18, 8.9, -0.09), 0.44, (0.33, 0.25, 0.125), sides=8, taper=0.7)
    for i in range(22):
        a = 2.391 * i
        length = RNG.uniform(2.45, 3.73)
        elev = RNG.uniform(-0.6, 3.6)
        color = (RNG.uniform(0.22, 0.33), RNG.uniform(0.31, 0.40), RNG.uniform(0.13, 0.21))

        def tip(f, offset):
            w = sin(f * 3.14) ** 0.65 * 0.52 * offset
            return (
                0.17 + length * cos(a) * f - w * sin(a),
                8.78 + elev * f - 2.10 * f * f - 0.28 * abs(w),
                length * sin(a) * f + w * cos(a),
            )

        for k in range(5):
            for side in (-1, 1):
                p = k / 5
                q = (k + 1) / 5
                m.quad(
                    tip(p, 0),
                    tip(p, side),
                    tip(q, side),
                    tip(q, 0),
                    scaled(color, 1 - 0.055 * k),
                    6,
                    0.95,
                    (0, 1, 0),
                )
    return m.array()


# A raster exclusion map keeps large forest and suburban populations cheap to sample.
# Unit of the bitmap is one metre, origin at the northwest corner.
EXTENT = 5050


def polyline(g):
    coords = g.exterior.coords if g.geom_type == "Polygon" else g.coords
    return [(round(x + EXTENT), round(z + EXTENT)) for x, z in coords]


def paint_polygon(brush, g, value):
    if g.geom_type != "Polygon":
        return
    brush.polygon(polyline(g), fill=value)
    for ring in g.interiors:
        brush.polygon(polyline(ring), fill=0)


def generate_sites(features):
    size = (2 * EXTENT + 1,) * 2
    field = Image.new("L", size)
    brush = ImageDraw.Draw(field)

    def visible(g):
        x, z, x2, z2 = g.bounds
        return x2 > -EXTENT and z2 > -EXTENT and x < EXTENT and z < EXTENT

    for g, t in features["green"]:
        if not visible(g):
            continue
        woods = (
            t.get("natural") in ["wood", "scrub", "heath"]
            or t.get("landuse") == "forest"
            or t.get("name", "").startswith("Kings Park")
        )
        paint_polygon(brush, g, 3 if woods else 1)
    for g, t in features["green"]:
        if t.get("leisure") in ["pitch", "track", "stadium", "swimming_pool", "sports_centre"]:
            paint_polygon(brush, g, 8)
    for g, t in features["other"]:
        if not visible(g):
            continue
        if (
            t.get("amenity") in ("parking", "parking_space", "marketplace", "ferry_terminal")
            or t.get("man_made") == "pier"
        ):
            paint_polygon(brush, g, 8)
    for g, t in features["road"]:
        if not visible(g):
            continue
        tags = t.get("highway")
        if tags in [
            "motorway",
            "trunk",
            "primary",
            "secondary",
            "tertiary",
            "unclassified",
            "residential",
            "service",
            "living_street",
        ]:
            width = dict(motorway=21, trunk=16, primary=15, secondary=13, tertiary=12, service=6).get(
                tags, 10
            )
        elif tags in ("cycleway", "footway", "pedestrian", "path", "steps"):
            width = 4
        else:
            width = 8
        brush.line(polyline(g), fill=8, width=width)
    for g, t in features["building"] + features["part"]:
        if visible(g):
            paint_polygon(brush, g, 8)
            brush.line(polyline(g), fill=8, width=4)
    for g, t in features["water"]:
        if visible(g):
            paint_polygon(brush, g, 9)
    cover = np.asarray(field)
    known = []
    # The release PBF keeps a small set of tags. Recover species hints for
    # mapped palms from the matching OSM node IDs in the original snapshot.
    palm_ids = set(json.loads((ROOT / "geo/palms.json").read_text()))
    mapped_palms = []
    for g, t in features["tree"]:
        x, z = g.x, g.y
        if abs(x) >= EXTENT or abs(z) >= EXTENT:
            continue
        if cover[round(z) + EXTENT, round(x) + EXTENT] == 9:
            continue
        known.append((x, z))
        mapped_palms.append(t.get("id") in palm_ids or "palm" in str(t).lower() or "phoenix" in str(t).lower())
    # Jittered random cells in reserves, gardens, and street verges. Their density
    # varies continuously with distance to the action and broad areas of vegetation.
    x, z = np.meshgrid(
        np.arange(-EXTENT + 6, EXTENT - 6, 7.45), np.arange(-EXTENT + 6, EXTENT - 6, 7.45)
    )
    x = x.ravel() + RNG.uniform(-3.66, 3.66, x.size)
    z = z.ravel() + RNG.uniform(-3.66, 3.66, z.size)
    codes = cover[np.rint(z).astype(int) + EXTENT, np.rint(x).astype(int) + EXTENT]
    d = np.hypot(x * 0.85, np.maximum(np.abs(z - 200) - 1150, 0))
    density = np.where(codes == 3, 0.87, np.where(codes == 1, 0.19, 0.080))
    density *= np.clip(1.45 - d / 3600, 0.14, 1)
    density[(codes == 0) & (np.abs(x) < 900) & (z < 0) & (z > -1250)] *= 0.13
    density[(codes == 0) & (z > 1350) & (np.abs(x) < 1150)] *= 1.9
    # Park open spaces are interspersed with groups of trees and denser edges.
    density *= np.clip(
        0.94 + 0.37 * np.sin(x / 35) * np.cos(z / 67) + 0.28 * np.cos(x / 89 - z / 31), 0.31, 1.48
    )
    keep = (RNG.uniform(0, 1, x.size) < density) & (codes < 8)
    if len(known):
        from scipy.spatial import cKDTree

        distance, _ = cKDTree(known).query(
            np.stack([x[keep], z[keep]], axis=1), distance_upper_bound=4.0
        )
        keep[np.flatnonzero(keep)[distance < 4.0]] = False
    coords = np.vstack((np.asarray(known).reshape(-1, 2), np.stack([x[keep], z[keep]], axis=1)))
    x, z = coords.T
    y = height(x, z)
    # Rank instances by nearest flight segment so the close passes receive more geometry.
    near = np.full(len(x), np.inf)
    for cx, cz, cy in [
        (-460, 1920, 165),
        (-290, 1530, 130),
        (-130, 1140, 112),
        (190, 230, 75),
        (332, -100, 115),
        (306, -420, 225),
        (200, -700, 305),
        (-60, -920, 350),
        (-545, -965, 390),
        (-1120, -690, 435),
    ]:
        near = np.minimum(near, np.sqrt((x - cx) ** 2 + (z - cz) ** 2 + cy**2))
    order = np.argsort(near)
    species = RNG.integers(5, 8, len(x))
    spec = np.array([0, 1, 2, 3])
    close = order[: min(6100, np.count_nonzero(near < 1050))]
    species[close] = RNG.choice(spec, len(close), p=[0.35, 0.32, 0.10, 0.23])
    on_quay = (x > 5) & (x < 445) & (z > -258) & (z < 8)
    on_shore = (np.abs(x + 135) < 270) & (z > 1200) & (z < 1510)
    species[(on_quay | on_shore) & (RNG.random(len(x)) < 0.25)] = 4
    species[np.flatnonzero(mapped_palms)] = 4
    scale = np.clip(RNG.lognormal(0.13, 0.284, len(x)), 0.47, 2.11)
    scale[on_quay] *= 0.72
    scale[(np.abs(x) < 900) & (z < 0) & (z > -1230)] *= 0.87
    scale[(x < -950) & (z < 1510) & (z > -800)] *= 1.13
    scale[species == 4] = RNG.uniform(0.77, 1.45, np.count_nonzero(species == 4))
    tone = RNG.uniform(0.77, 1.21, len(x))
    tint = np.array(
        [tone * RNG.uniform(0.86, 1.17, len(x)), tone, tone * RNG.uniform(0.79, 1.23, len(x))]
    )
    # Reserve the Quay island for hand-placed palms and terrace gardens.
    keep = ~((x > 106) & (x < 185) & (z > -139) & (z < -19))
    sites = np.column_stack((x, y - 0.11, z, scale, RNG.uniform(0, tau, len(x)), tint.T)).astype("<f4")
    return sites[keep], species[keep]


def build():
    with (ROOT / "geo/features.pkl").open("rb") as f:
        features = pickle.load(f)
    sites, species = generate_sites(features)
    fill_path = ROOT / "geo/fill.pkl"
    if fill_path.exists():
        import shapely

        extra = pickle.loads(fill_path.read_bytes())
        index = shapely.STRtree([g for g, _ in extra])
        which, _ = index.query(
            shapely.points(sites[:, 0], sites[:, 2]), predicate="dwithin", distance=0.68
        )
        keep = np.ones(len(sites), dtype=bool)
        keep[which] = False
        sites, species = sites[keep], species[keep]
    templates = [palm() if i == 4 else broadleaf(i) for i in range(8)]
    tri_counts = np.array([len(m) // 3 for m in templates])
    print("template triangles", tri_counts)
    print("sites", len(sites), "triangles", tri_counts[species].sum(), dict(Counter(map(int, species))))
    for i, m in enumerate(templates):
        m.tofile(DATA / f"tree{i}.bin")
        sites[species == i].tofile(DATA / f"tree{i}.inst")
    radii = np.array([4.8, 5.32, 3.8, 4.9, 2.6, 4.1, 4.3, 4.7])[species] * sites[:, 3]
    np.save(DATA / "geo_trees.npy", np.column_stack((sites[:, 0], sites[:, 2], radii)))


if __name__ == "__main__":
    build()
