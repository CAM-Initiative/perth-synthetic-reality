"""Deterministic footprint extrusion, roofs, plant rooms and shaded facades."""

import argparse
import json, math, pickle, random, re, os
import numpy as np
import shapely
import mapbox_earcut
from mesh import Writer, ROOT, terrain
from terrain import height


def tone(c, k):
    return tuple(min(1.0, v * k) for v in c)


def numeric(v):
    if v is None:
        return 0.0
    m = re.search(r"\d+(?:\.\d+)?", str(v))
    return float(m.group()) if m else 0.0


def pitched(w, g, y, tint, solar):
    # Inset roof polygons bound the ridge and clipped hips of irregular houses.
    depth = min(4.1, max(1.4, 2.9 * g.area / g.length))
    inside = g.buffer(-depth, join_style="mitre")
    if inside.is_empty:
        depth *= 0.48
        inside = g.buffer(-depth, join_style="mitre")
    if inside.is_empty or len(g.interiors) > 2:
        w.roof(g, y, tint, 10)
        return
    rise = 0.45 * depth
    roof = g.difference(inside)
    for piece in shapely.get_parts(roof):
        if piece.geom_type != "Polygon":
            continue
        rings = [list(r.coords)[:-1] for r in [piece.exterior, *piece.interiors]]
        pts = [p for ring in rings for p in ring]
        if len(pts) < 3:
            continue
        inds = mapbox_earcut.triangulate_float64(
            np.asarray(pts, float), np.cumsum([len(r) for r in rings], dtype="u4")
        )
        if len(inds) == 0:
            continue
        vertices = np.array(
            [(x, y + (rise if i >= len(rings[0]) else 0), z) for i, (x, z) in enumerate(pts)]
        )
        triangles = vertices[inds.reshape(-1, 3)]
        normals = np.cross(triangles[:, 1] - triangles[:, 0], triangles[:, 2] - triangles[:, 0])
        normals /= np.maximum(1e-6, np.linalg.norm(normals, axis=1))[:, None]
        normals[normals[:, 1] < 0] *= -1
        if solar and len(triangles):
            # Fit the photovoltaic bank on the actual sloped facet. The two in-plane
            # basis vectors keep the frame above the tiles, including on clipped hips.
            sizes = np.linalg.norm(
                np.cross(triangles[:, 1] - triangles[:, 0], triangles[:, 2] - triangles[:, 0]), axis=1
            )
            k = int(np.argmax(sizes * np.maximum(0.4, 1.0 - 0.65 * normals[:, 2])))
            if sizes[k] > 19.0:
                a, b, c = triangles[k]
                normal = normals[k]

                def point(u, v, lift):
                    return tuple(a + (b - a) * u + (c - a) * v + normal * lift)

                def panel(u0, u1, v0, v1, lift, tone):
                    w.quad(
                        point(u0, v0, lift),
                        point(u1, v0, lift),
                        point(u1, v1, lift),
                        point(u0, v1, lift),
                        tuple(normal),
                        tone,
                        3,
                    )

                panel(0.04, 0.65, 0.05, 0.30, 0.095, (0.39, 0.405, 0.42))
                for j in range(4):
                    u = 0.049 + j * 0.15
                    panel(u, u + 0.141, 0.061, 0.29, 0.124, (0.082, 0.135, 0.198))
        for tri, n in zip(triangles.tolist(), normals.tolist()):
            for x, h, z in tri:
                w.vertices.append((x, h, z, 10, *n, 0, x, z, 0, 0, *tint, 0))
    for p in shapely.get_parts(inside):
        if p.geom_type == "Polygon":
            w.roof(p, y + rise, tone(tint, 0.94), 10)


def roof_plant(w, g, x, z, y, h, rng, angle):
    # Service core with louvred sides and condenser boxes.
    r = min(14.0, math.sqrt(g.area) * 0.21)
    cx, cz = g.representative_point().coords[0]
    if g.contains(shapely.Point(x, z)):
        cx, cz = x, z
    edge = shapely.Point(cx, cz).distance(g.boundary)
    r = min(r, edge * 0.72)
    if r < 1.45:
        return
    core_h = min(5.8, 1.3 + 0.042 * h)
    w.box(cx, cz, y, r * 1.3, r, core_h, (0.49, 0.49, 0.46), 0, angle)
    w.box(cx, cz, y + core_h, r * 1.34, r * 1.06, 0.19, (0.64, 0.64, 0.62), 4, angle)
    for i in range(min(12, int(g.area / 170))):
        ox, oz = (rng.uniform(-1.75, 1.75) * r, rng.uniform(-1.75, 1.75) * r)
        if abs(ox) < 0.76 * r and abs(oz) < 0.63 * r:
            continue
        xx, zz = (
            cx + ox * math.cos(angle) - oz * math.sin(angle),
            cz + ox * math.sin(angle) + oz * math.cos(angle),
        )
        if not g.contains(shapely.Point(xx, zz)):
            continue
        d = rng.uniform(0.7, 1.65)
        w.box(xx, zz, y, 2.15 * d, 1.5 * d, 1.1 * d, (0.66, 0.66, 0.63), 0, angle)
        w.box(xx, zz, y + 1.1 * d, 1.75 * d, 1.15 * d, 0.11, (0.28, 0.29, 0.28), 0, angle)
    if h > 35:
        for i in range(rng.randint(1, 4)):
            w.box(
                cx + rng.uniform(-0.42, 0.42) * r,
                cz,
                y + core_h,
                0.14,
                0.14,
                rng.uniform(2.5, 7.0),
                (0.61, 0.61, 0.59),
                9,
            )


def build(w, data, limit):
    exclude = set(json.loads((ROOT / "landmarks/exclude.json").read_text()))
    heights = json.loads((ROOT / "geo/ms_heights.json").read_text())
    infill = pickle.load(open(ROOT / "geo/fill.pkl", "rb"))
    features = (
        data["building"]
        + infill
        + [
            (g, t)
            for g, t in data["part"]
            if numeric(t.get("height")) > 26 or numeric(t.get("building:levels")) >= 9
        ]
    )
    geoms = np.array([g for g, t in features], dtype=object)
    centers = shapely.get_coordinates(shapely.centroid(geoms))
    bases = height(*centers.T)
    area = shapely.area(geoms)
    count, tags_count, hips, details, supplemented, inferred = 0, 0, 0, 0, 0, 0
    for (g, t), (x, z), ground, a in zip(features, centers, bases, area):
        dist = max(abs(x), abs(z))
        if dist > limit or t["id"] in exclude or a < max(6, dist * 0.0045):
            continue
        if t.get("location") == "underground" or t.get("building") in (
            "underground",
            "ruins",
            "demolished",
        ):
            continue
        if t.get("building") == "construction" and a > 1900:
            continue
        rng = random.Random(t["id"])
        cls = t.get("building", "yes")
        cbd = -1050 < x < 1900 and -1400 < z < -100
        near = abs(x) < 2100 and -1600 < z < 2900
        detailed = abs(x) < 1300 and -1280 < z < 2650
        service = (
            cls in ["garage", "carport", "shed", "roof", "toilets", "service", "hut", "outbuilding"]
            and a < 380
        )
        apt = cls in ["apartments", "hotel", "dormitory"]
        house = cls in ["detached", "house", "terrace", "semidetached_house", "residential"] or (
            cls == "yes" and not cbd and a < 450 and not apt
        )
        floors = numeric(t.get("building:levels"))
        h = numeric(t.get("height"))
        if t.get("source") == "Microsoft":
            supplemented += 1
        elif h or floors:
            tags_count += 1
        elif str(t["id"]) in heights:
            estimate = heights[str(t["id"])]
            if house or (not cbd and h == 0 and a < 700):
                h = max(2.9, estimate - (0.82 if house else 0.15))
                inferred += 1
            elif estimate > 12:
                h = estimate
                inferred += 1
        if not h:
            if not floors:
                if service or a < 48:
                    floors = 1
                elif house:
                    floors = rng.choice((1, 1, 1, 1, 2, 2))
                elif apt:
                    floors = rng.choice((3, 4, 5, 6, 8, 9, 12) if near else (2, 3, 3, 4, 5))
                elif cbd and a > 400:
                    floors = rng.choice((2, 3, 3, 4, 4, 5, 6, 7, 8, 9))
                elif cls in ["commercial", "retail", "office", "hospital"]:
                    floors = rng.choice((2, 3, 4, 5))
                else:
                    floors = rng.choice((1, 1, 1, 2, 2, 3))
            h = floors * (3.14 if house or apt else 3.65) + rng.uniform(0.18, 0.86)
        if h > 260 or h <= 0:
            continue
        if service:
            h = min(h, 4.4)
        base = float(ground)
        roof = base + h
        floor = (
            base + numeric(t.get("min_height"))
            if "min_height" in t
            else base - min(3.2, 1.0 + 0.012 * math.sqrt(a))
        )
        if roof <= floor:
            continue
        precision = 0.24 if near else (1.2 if dist < 3950 else 2.0)
        g = g.simplify(precision)
        if g.is_empty or not g.is_valid or g.area < 3:
            continue
        g = shapely.orient_polygons(g)
        ring = list(g.exterior.coords)
        longest = max(zip(ring, ring[1:]), key=lambda ab: math.dist(*ab))
        angle = math.atan2(longest[1][1] - longest[0][1], longest[1][0] - longest[0][0])
        office = (h > 29 and not apt) or (cbd and h >= 17 and a > 400 and rng.random() < 0.58)
        if office:
            col = tone(
                rng.choice(
                    [
                        (0.27, 0.36, 0.415),
                        (0.245, 0.315, 0.345),
                        (0.34, 0.37, 0.39),
                        (0.29, 0.395, 0.45),
                        (0.315, 0.35, 0.375),
                        (0.35, 0.33, 0.30),
                    ]
                ),
                rng.uniform(0.82, 1.17),
            )
            mat = 1
        else:
            col = tone(
                rng.choice(
                    [
                        (0.80, 0.765, 0.696),
                        (0.68, 0.638, 0.543),
                        (0.77, 0.758, 0.72),
                        (0.65, 0.59, 0.52),
                        (0.72, 0.689, 0.64),
                        (0.56, 0.439, 0.352),
                        (0.51, 0.467, 0.429),
                    ]
                ),
                rng.uniform(0.87, 1.12),
            )
            mat = 0 if service else 2
        pitch = house and h < 10 and t.get("roof:shape") != "flat" and a > 40
        if pitch:
            roofcolor = rng.choice(
                [
                    (0.59, 0.34, 0.215),
                    (0.41, 0.27, 0.206),
                    (0.36, 0.33, 0.30),
                    (0.65, 0.37, 0.249),
                    (0.57, 0.55, 0.50),
                    (0.385, 0.40, 0.42),
                    (0.73, 0.70, 0.64),
                ]
            )
        else:
            roofcolor = rng.choice(
                [
                    (0.525, 0.50, 0.47),
                    (0.61, 0.60, 0.566),
                    (0.47, 0.476, 0.46),
                    (0.675, 0.66, 0.615),
                    (0.54, 0.525, 0.51),
                    (0.38, 0.37, 0.36),
                ]
            )
        roofcolor = tone(roofcolor, rng.uniform(0.84, 1.10))
        level = h / floors if floors and 2.7 < h / floors < 5.2 else (3.75 if office else 3.15)
        for boundary in (ring, *[list(i.coords) for i in g.interiors]):
            if detailed and house:
                w.faces(boundary, floor, base + 0.34, tone(col, 0.74))
                w.faces(
                    boundary,
                    base + 0.34,
                    roof,
                    col,
                    mat,
                    max(2.8, min(3.55, (h - 0.3) / max(1, round(h / 3.35)))),
                    rng.uniform(2.75, 4.55),
                )
            else:
                w.faces(
                    boundary,
                    floor,
                    roof,
                    col,
                    mat,
                    level,
                    rng.uniform(1.28, 1.87) if office else rng.uniform(2.5, 3.6),
                )
        if pitch and near:
            eaves = g.buffer(rng.uniform(0.31, 0.66), join_style="mitre")
            if eaves.geom_type != "Polygon":
                eaves = g
            pitched(w, eaves, roof, roofcolor, rng.random() < 0.45)
            outer = list(eaves.exterior.coords)
            w.faces(outer, roof - 0.21, roof, tone(roofcolor, 0.76))
            w.faces(outer, roof - 0.27, roof - 0.21, (0.76, 0.74, 0.69))
            if detailed:
                # Mixed carports, corrugated awnings, chimneys and daylight vents.
                dx, dz = math.cos(angle), math.sin(angle)
                nx, nz = dz, -dx
                mx, mz = (longest[0][0] + longest[1][0]) * 0.5, (longest[0][1] + longest[1][1]) * 0.5
                span = min(8.0, math.dist(*longest) * 0.64)
                if rng.random() < 0.79 and span > 2.7:
                    lean = rng.uniform(1.3, 3.0)
                    awning = min(base + 2.65, roof - 0.2)
                    w.box(
                        mx + nx * lean * 0.47,
                        mz + nz * lean * 0.47,
                        awning,
                        span,
                        lean,
                        0.18,
                        rng.choice([(0.68, 0.655, 0.61), (0.42, 0.44, 0.43), (0.62, 0.57, 0.48)]),
                        0,
                        angle,
                    )
                    for sign in [-1, 1]:
                        xx = mx + nx * lean * 0.87 + dx * sign * span * 0.465
                        zz = mz + nz * lean * 0.87 + dz * sign * span * 0.465
                        w.box(xx, zz, base - 0.48, 0.17, 0.17, awning - base + 0.53, (0.65, 0.626, 0.55))
                if rng.random() < 0.46:
                    p = g.representative_point()
                    w.box(p.x, p.y, roof + 0.17, 0.86, 0.73, 2.16, (0.5, 0.48, 0.44), 0, angle)
                    w.box(p.x, p.y, roof + 2.33, 0.95, 0.83, 0.145, (0.655, 0.63, 0.59), 0, angle)
            hips += 1
        else:
            w.roof(g, roof, roofcolor, 10 if pitch else 4)
        if detailed and h > 9 and a > 220:
            details += 1
            roof_plant(w, g, x, z, roof, h, rng, angle)
            if h >= 16 or a > 600:
                w.faces(ring, roof, roof + 0.52, tone(roofcolor, 1.18))
            if h > 19 and apt and a < 4200:
                # Narrow precast balcony fascias follow the owner's irregular footprint.
                lip = g.buffer(0.68, join_style="mitre")
                if lip.geom_type == "Polygon":
                    rim = list(lip.exterior.coords)
                    for f in range(1, int(h / level)):
                        b = base + f * level
                        w.faces(rim, b - 0.20, b + 0.12, (0.80, 0.79, 0.735))
                        w.faces(rim, b + 0.12, b + 0.85, (0.38, 0.48, 0.50), 3)
        count += 1
    return dict(
        buildings=count,
        tagged_heights_or_levels=tags_count,
        microsoft_infill=supplemented,
        microsoft_height_estimates=inferred,
        modeled_hip_roofs=hips,
        service_roofs=details,
    )


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--limit", type=float, default=7700)
    args = ap.parse_args()
    data = pickle.load(open(ROOT / "geo/features.pkl", "rb"))
    output = ROOT / "data/geo.bin"
    tmp = ROOT / "data" / ("geo_" + str(int(args.limit)) + ".tmp")
    writer = Writer(tmp)
    terrain(writer)
    writer.flush()
    print("Terrain", writer.count, flush=True)
    stats = {"terrain_triangles": writer.count}
    from bridges import bridges

    bridges(writer, data)
    writer.flush()
    stats["bridge_triangles"] = writer.count - stats["terrain_triangles"]
    print("Bridges", stats["bridge_triangles"], flush=True)
    from lots import add_fences

    add_fences(writer)
    stats.update(build(writer, data, args.limit))
    stats["triangles"] = writer.finish()
    os.replace(tmp, output)
    print(stats, flush=True)
    (ROOT / "geo/stats.json").write_text(json.dumps(stats, indent=2) + "\n")
