"""Condition the GLO-30 surface model for a waterfront mesh and remove roof spikes."""

import pickle
import numpy as np
import rasterio
import shapely
from shapely import box, Point
from shapely.ops import polygonize, unary_union
from scipy import ndimage as nd
from PIL import Image, ImageDraw
from pathlib import Path
from terrain import EXTENT, CELL

HERE = Path(__file__).resolve().parent


def swan(data):
    limits = box(-EXTENT, -EXTENT, EXTENT, EXTENT)
    water = []
    for geom, t in data["water"]:
        if (
            geom.area > 110000 or t.get("name") in ["Swan River", "Elizabeth Quay", "Canning River"]
        ) and t.get("natural") != "bay":
            water.append(geom.intersection(limits))
    shores = [g.intersection(limits) for g, t in data["line"] if t.get("natural") == "coastline"]
    if shores:
        faces = list(polygonize(unary_union(shores + [limits.boundary])))
        for face in faces:
            if face.area < 0.6 * limits.area and any(
                face.contains(Point(*p)) for p in [(0, 750), (2450, 750), (-2500, 2200), (-4300, 4500)]
            ):
                water.append(face)
    river = unary_union(water).buffer(0.35).buffer(-0.35).simplify(0.2)
    print(
        "Coastline segments",
        len(shores),
        "large water areas",
        len(water),
        "river hectares",
        round(river.area / 10000),
    )
    print(
        "Water samples:",
        [
            (p, river.contains(Point(*p)))
            for p in [
                (0, 750),
                (500, 700),
                (-770, 370),
                (-710, 900),
                (60, -120),
                (-1600, -180),
                (180, -500),
            ]
        ],
    )
    if not river.contains(Point(0, 750)):
        raise RuntimeError("Missing Swan River geometry")
    return river


def watermask(river):
    n = 1 + EXTENT * 2 // CELL
    mask = Image.new("L", (n, n))
    painter = ImageDraw.Draw(mask)
    for poly in shapely.get_parts(river):
        for i, r in enumerate([poly.exterior, *poly.interiors]):
            pts = ((np.asarray(r.coords) + EXTENT) / CELL).round().astype(int)
            painter.polygon(pts.ravel().tolist(), fill=255 if i == 0 else 0)
    mask.resize((1200, 1200)).save(HERE / "shore.png")
    return np.asarray(mask) > 0


def bake(data):
    river = swan(data)
    (HERE / "river.wkb").write_bytes(river.wkb)
    wet = watermask(river)
    distance = nd.distance_transform_edt(~wet).astype(np.float32) * CELL
    samples = []
    for path in ("dem.tif", "dem2.tif"):
        with rasterio.open(HERE / "raw" / path) as src:
            samples.append(src.read(1))
    surface = np.vstack(samples)
    northgrid = np.arange(-EXTENT, EXTENT + 1, 24, dtype=np.float32)
    xx, zz = np.meshgrid(northgrid, northgrid)
    grid = np.stack(((0.96 + zz / 110890) * 3600, (0.855 + xx / 94500) * 3600))
    dsm = nd.map_coordinates(surface, grid, order=1, mode="nearest")
    # Urban roofs and tree canopies bias GLO-30 upward, retain neighbourhood low quantiles.
    low = nd.percentile_filter(dsm, 12, size=7)
    ground = nd.gaussian_filter(np.minimum(low + 2, dsm - 1.0), 1.5)
    idx = np.arange(0, len(wet), dtype=np.float32) / 6.0
    xx, zz = np.meshgrid(idx, idx)
    ground = nd.map_coordinates(ground, [zz, xx], order=1, mode="nearest")
    xx = xx * 24 - EXTENT
    zz = zz * 24 - EXTENT
    ground = np.clip(ground, 1.65, 220)
    # CBD rises from the Esplanade to St Georges Terrace. The capital's tower crowns
    # can dominate the radar surface, so blend to street levels below the skyline.
    ramp = -zz - 0.235 * xx
    cbd = np.interp(
        ramp, [-300, 215, 315, 525, 690, 990, 1440], [2.4, 2.4, 4.1, 14, 15.2, 12.8, 16]
    ).astype(np.float32)
    weight = np.clip(
        np.minimum.reduce([(xx + 1060) / 375, (1650 - xx) / 630, (1390 + zz) / 300, (215 - zz) / 130]),
        0,
        1,
    )
    ground = ground * (1 - weight) + cbd * weight
    shore = 1.1 + np.minimum(distance / 50.0, 1) * 1.15
    shore = np.where((xx > -420) & (xx < 810) & (zz < 60), 2.4, shore)
    shore = np.where((xx > -560) & (xx < 280) & (zz > 900) & (zz < 1710), 2.1, shore)
    # Steep escarpment along the west bank, gradual foreshore in South Perth.
    reach = np.where((xx < -950) & (zz < 1100), 70.0, np.where(zz > 780, 210.0, 100.0)).astype(
        np.float32
    )
    ground = shore + (ground - shore) * np.clip((distance - 10) / reach, 0, 1)
    ground = nd.gaussian_filter(ground, 1.1)
    ground = ground.astype("f4")
    np.save(HERE / "height.npy", ground)
    print("Height range", ground.min(), ground.max())
    for x, z in [
        (-1500, 80),
        (-1290, -20),
        (0, -230),
        (116, -670),
        (180, -560),
        (-250, 1380),
        (-200, 1800),
        (100, -1670),
    ]:
        print((x, z), round(float(ground[(EXTENT + z) // CELL, (EXTENT + x) // CELL]), 1))


if __name__ == "__main__":
    bake(pickle.load(open(HERE / "features.pkl", "rb")))
