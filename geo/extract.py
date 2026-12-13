"""Retain Perth building outlines, land classification, waterways, and road axes."""

import sys
import os
import pickle
import json
from pathlib import Path
import numpy as np
import osmium
import shapely
from shapely.geometry import box, Polygon, Point
import shapely.affinity as affinity

ROOT = Path(__file__).resolve().parent
REGION = box(-7800, -7800, 7800, 7800)
WORLD = box(
    115.855 - 7800 / 94500, -31.96 - 7800 / 110890, 115.855 + 7800 / 94500, -31.96 + 7800 / 110890
)


def local(geom):
    return affinity.affine_transform(geom, [94500, 0, 0, -110890, -115.855 * 94500, -31.96 * 110890])


def classify(tags):
    natural = tags.get("natural")
    land = tags.get("landuse")
    if tags.get("building", "no") != "no":
        return "building"
    if "building:part" in tags:
        return "part"
    if (
        natural in ["water", "bay"]
        or tags.get("waterway") in ["riverbank", "dock"]
        or land in ["basin", "reservoir"]
    ):
        return "water"
    if (
        land
        in [
            "meadow",
            "grass",
            "forest",
            "orchard",
            "village_green",
            "recreation_ground",
            "cemetery",
            "allotments",
        ]
        or natural in ["wood", "grassland", "scrub", "heath", "shrubbery", "wetland", "tree_row"]
        or tags.get("leisure")
        in ["park", "golf_course", "pitch", "garden", "nature_reserve", "common", "track"]
    ):
        return "green"
    return "other"


def save(data, name):
    out = ROOT / name
    with open(out.with_suffix(".tmp"), "wb") as file:
        pickle.dump(data, file, protocol=5)
    os.replace(out.with_suffix(".tmp"), out)
    print({k: len(v) for k, v in data.items()}, flush=True)


def raw_dataset():
    return {k: [] for k in ["building", "part", "road", "tree", "green", "water", "other", "line"]}


def export_downtown(path):
    data = raw_dataset()
    for f in json.loads(Path(path).read_text())["elements"]:
        if f["type"] != "way" or len(f["geometry"]) < 4:
            continue
        g = local(Polygon([(p["lon"], p["lat"]) for p in f["geometry"]]))
        d = dict(f["tags"], id=f["id"])
        data[classify(d)].append((g, d))
    save(data, "downtown.pkl")


def extract(path):
    data = raw_dataset()
    needed = [
        "building",
        "building:part",
        "highway",
        "natural",
        "water",
        "waterway",
        "landuse",
        "leisure",
        "amenity",
        "aeroway",
        "railway",
        "man_made",
        "place",
        "tourism",
        "bridge",
        "barrier",
        "surface",
        "area:highway",
    ]
    processor = (
        osmium.FileProcessor(str(path))
        .with_locations()
        .with_areas()
        .with_filter(osmium.filter.KeyFilter(*needed))
    )
    geom = osmium.geom.WKBFactory()
    bad = 0
    for f in processor:
        try:
            if f.is_node():
                if f.tags.get("natural") != "tree":
                    continue
                if not WORLD.contains(Point(f.lon, f.lat)):
                    continue
                data["tree"].append(
                    (Point((f.lon - 115.855) * 94500, (-31.96 - f.lat) * 110890), dict(f.tags, id=f.id))
                )
            elif f.is_way():
                road = "highway" in f.tags
                if not (
                    road
                    or "railway" in f.tags
                    or "barrier" in f.tags
                    or "waterway" in f.tags
                    or "man_made" in f.tags
                    or f.tags.get("natural") in ["coastline", "tree_row"]
                ):
                    continue
                if len(f.nodes) < 2:
                    continue
                g = shapely.from_wkb(geom.create_linestring(f))
                if not g.intersects(WORLD):
                    continue
                d = dict(f.tags, id=f.id)
                data["road" if road else "line"].append((local(g), d))
            elif f.is_area():
                g = shapely.from_wkb(geom.create_multipolygon(f))
                if not g.intersects(WORLD):
                    continue
                if not g.is_valid:
                    g = g.buffer(0)
                d = dict(f.tags, id=f.orig_id(), osm_type="way" if f.from_way() else "relation")
                category = classify(d)
                for sub in shapely.get_parts(local(g)):
                    if sub.geom_type == "Polygon" and sub.area > 0.3 and sub.intersects(REGION):
                        data[category].append((sub, d))
        except (RuntimeError, ValueError, shapely.errors.GEOSException):
            bad += 1
    print("Invalid geometry skipped", bad, flush=True)
    save(data, "features.pkl")


if __name__ == "__main__":
    path = Path(sys.argv[1])
    if path.suffix == ".json":
        export_downtown(path)
    else:
        extract(path)
