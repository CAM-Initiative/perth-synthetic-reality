"""Offline checks on the street layer and photo map shipped with the native viewer."""

import gzip
import hashlib
import json
import math
import struct
from pathlib import Path
from urllib.parse import urlsplit

import numpy as np
import pytest
from PIL import Image

from landmarks import upgrade

ROOT = Path(__file__).resolve().parents[1]
GEO = ROOT / "geo"
PHOTOS = ROOT / "references"


@pytest.fixture(scope="module")
def streets():
    with gzip.open(GEO / "street.json.gz") as src:
        return json.load(src)


@pytest.fixture(scope="module")
def photos():
    return json.loads((PHOTOS / "photos.json").read_text(encoding="utf-8"))


def test_street_objects_have_source_ids_and_road_facing_directions(streets):
    objects = streets["objects"]
    assert len(objects) >= 1500
    assert len({row[5] for row in objects}) == len(objects)
    assert {row[2] for row in objects} >= set(range(1, 10))
    for x, z, kind, u, v, node in objects:
        # A traffic pole may be offset onto a kerb beyond the survey circle.
        assert math.hypot(x, z + 200) <= 2420
        assert 1 <= kind <= 10 and node > 0
        assert math.isclose(math.hypot(u, v), 1, abs_tol=0.0001)


def test_frontage_lengths_normals_and_landmark_styles(streets):
    fronts = streets["fronts"]
    assert len(fronts) >= 1800
    assert sum(bool(row[8]) for row in fronts) >= 300
    styles = {8026162: 2, 1994658: 3, 18990831: 4, 147958698: 5}
    assert {row[7] for row in fronts if row[6] >= 2} == styles.keys()
    for x, z, x1, z1, nx, nz, style, building, title, shop in fronts:
        assert building > 0
        if building in styles:
            assert style == styles[building]
        else:
            assert style in (0, 1)
        assert isinstance(title, str) and bool(title.strip()) == (shop > 0)
        length = math.hypot(x1 - x, z1 - z)
        assert length >= 2.29
        assert math.isclose(math.hypot(nx, nz), 1, abs_tol=0.0001)
        assert abs((x1 - x) * nx + (z1 - z) * nz) < 0.0002 * length


def test_tree_inventories_cover_the_city_and_riverside(streets):
    with gzip.open(GEO / "perth-trees.json.gz") as src:
        survey = json.load(src)
    assert len(survey) >= 12000
    assert len(streets["trees"]) >= 2800
    for rows in (survey, streets["trees"]):
        # Some survey IDs refer to multiple trees at distinct positions.
        assert len({(r[0], r[1], r[3]) for r in rows}) == len(rows)
        assert len({(r[0] > 0, r[1] > -200) for r in rows}) == 4
        assert (
            sum(320 < x < 920 and abs(z - 0.39 * x + 273) < 40 for x, z, *_ in rows)
            >= 200
        )
        for x, z, height, identifier, *_ in rows:
            assert math.hypot(x, z + 200) <= 2400.01
            assert 0 <= height < 100 and identifier > 0
    # Unknown heights are encoded as zero, but the measured heights and
    # botanical names must survive the inventory export.
    assert sum(row[2] > 0 for row in survey) >= 1500
    assert len({row[4].strip() for row in survey}) >= 250


def test_cover_has_all_surface_classes_and_correct_row_order():
    with gzip.open(GEO / "street-cover.gz") as src:
        cover = np.frombuffer(src.read(), dtype=np.uint8).reshape(8192, 8192)
    # Count in bands so NumPy need not expand the whole tile to int64.
    assert cover.min() == 1 and cover.max() == 10
    counts = sum(
        np.bincount(band.ravel(), minlength=11) for band in np.split(cover, 64)
    )
    assert min(counts[1:]) > 100000
    # Scene Z increases southwards. An inverted tile swaps land and river.
    for x, z, surface in [
        (305, -117, 10),
        (509, -958, 10),
        (-1510, -202, 2),
        (-112, 1214, 5),
    ]:
        assert (
            cover[int((z + 2600) * 8192 / 4800), int((x + 2400) * 8192 / 4800)]
            == surface
        )


def test_width_and_bay_lookups_match_the_baked_drive():
    raw = (GEO / "road-widths.json").read_bytes()
    widths = json.loads(raw)
    parking = json.loads((GEO / "parking-bays.json").read_bytes())
    assert hashlib.sha256(raw).hexdigest() == parking["widths_sha256"]
    graph = (ROOT / "portable" / "roads.json").read_bytes()
    assert (
        widths["roads_sha256"]
        == parking["roads_sha256"]
        == hashlib.sha256(graph).hexdigest()
    )
    with gzip.open(ROOT / "portable" / "drive.gz") as src:
        (size,) = struct.unpack("<I", src.read(4))
        roads = json.loads(src.read(size))["roads"]
    adjusted = [r for r in roads if "travel" in r]
    assert len(adjusted) >= 180
    assert all(0 < r["travel"] <= r["w"] and r["lanes"] >= 1 for r in adjusted)
    # On William St between Murray and Wellington, only the kerbs moved.
    assert any(
        r["a"] == 132
        and r["b"] == 133
        and r["w"] == 12.6
        and r["lanes"] == 2
        and r["travel"] == 7
        for r in adjusted
    )
    bays = parking["bays"]
    assert len({b[-1] for b in bays}) == len(bays) > 350
    for x, z, yaw, length, width, _ in bays:
        assert math.hypot(x, z + 200) < 2400 and math.isfinite(yaw)
        assert length == width == 0 or (length >= 4.95 and width >= 1.9)


def test_reference_images_have_matching_sources_credits_and_license_links(photos):
    credits = (PHOTOS / "ATTRIBUTION.md").read_text(encoding="utf-8")
    assert (
        len(photos)
        == len({p["file"] for p in photos})
        == len({p["source"] for p in photos})
    )
    assert {p["file"] for p in photos} == {p.name for p in PHOTOS.glob("*.jpg")}
    for photo in photos:
        source = urlsplit(photo["source"])
        assert source.scheme == "https" and source.netloc == "commons.wikimedia.org"
        assert source.path.startswith("/wiki/File:") and source.path.lower().endswith(
            ".jpg"
        )
        license_name = photo["license"]
        if license_name == "CC0 1.0":
            license_path = "publicdomain/zero/1.0/"
        else:
            cc, terms, version = license_name.split()
            assert cc == "CC" and terms in {"BY", "BY-SA"}
            license_path = f"licenses/{terms.lower()}/{version}/"
        assert photo["licenseURL"] == "https://creativecommons.org/" + license_path
        section = credits.split("## " + photo["name"] + "\n", 1)[1].split("\n## ", 1)[0]
        for key in ("file", "author", "license", "licenseURL", "source", "notes"):
            assert photo[key].strip() and photo[key] in section
        with Image.open(PHOTOS / photo["file"]) as image:
            assert image.format == "JPEG" and min(image.size) >= 600
            image.load()


def test_photo_anchors_match_their_sites_and_reach_drivable_roads(photos):
    # Approximate site positions in the same metre grid as the native HUD.
    sites = {
        "bell-tower": (305, -117),
        "quay-bridge": (77, -85),
        "perth-station": (509, -958),
        "state-war-memorial": (-978, 93),
        "civic-heart": (-359, 1458),
        "mends-street-jetty": (-112, 1214),
        "parliament-house": (-748, -927),
        "brass-monkey": (400, -1241),
        "perth-mint": (1359, -351),
        "riverside-drive": (598, -67),
        "wellington-buildings": (302, -939),
    }
    with gzip.open(ROOT / "portable" / "drive.gz") as src:
        (size,) = struct.unpack("<I", src.read(4))
        roads = json.loads(src.read(size))["roads"]
    points = np.array([p[:2] for road in roads for p in road["p"]])
    assert sites.keys() <= {Path(p["file"]).stem for p in photos}
    for photo in photos:
        x = (photo["lon"] - 115.855) * 94500
        z = (-31.96 - photo["lat"]) * 110890
        assert math.hypot(x, z + 200) < 2400
        east, south, heading = photo["approach"]
        assert math.dist((x, z), (east, south)) < 175
        assert np.min(np.hypot(points[:, 0] - east, points[:, 1] - south)) < 25
        assert -360 <= heading <= 360
        vx, elevation, vz, yaw, pitch, fov = photo["view"]
        assert math.dist((x, z), (vx, vz)) < 300
        assert 0 < elevation < 200 and -89 < pitch < 89 and 30 <= fov < 120
        assert -360 <= yaw <= 360
        site = Path(photo["file"]).stem
        if site in sites:
            assert math.dist((x, z), sites[site]) < 25
        assert np.min(np.hypot(points[:, 0] - x, points[:, 1] - z)) < 250


def test_unknown_landmark_bakes_are_copied_unchanged(tmp_path):
    src = tmp_path / "custom.bin"
    src.write_bytes(bytes(range(192)))
    dst = tmp_path / "copy.bin"
    upgrade.without_visitors(src, dst)
    assert dst.read_bytes() == bytes(range(192))


def test_original_landmarks_lose_only_the_recorded_visitors(tmp_path):
    src = ROOT / "data" / "landmarks.bin"
    if not src.is_file():
        pytest.skip("Requires the optional v1 landmark mesh")
    with src.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != upgrade.RELEASE:
            pytest.skip("Installed landmark mesh is not the original v1 release")
    dst = tmp_path / "clean.bin"
    upgrade.without_visitors(src, dst)
    assert src.stat().st_size - dst.stat().st_size == 18744 * 192
    with dst.open("rb") as stream:
        assert hashlib.file_digest(stream, "sha256").hexdigest() == upgrade.CLEAN
