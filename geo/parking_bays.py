"""Regenerate kerbside car positions after geo/road_widths.py.

Run geo/.venv/bin/python geo/parking_bays.py --refresh to fetch the City
survey. Omit --refresh to reuse build/measurement/bays.geojson offline.
Rows are [east, south, yaw, line length, line width, OBJECTID] in metres
and radians clockwise from north. Zero dimensions suppress the outline.
"""

import argparse
import hashlib
import json
import math
from pathlib import Path

import numpy as np
import shapely as sh

if __package__:
    from .perth_surveys import fetch_survey
else:
    from perth_surveys import fetch_survey

HERE = Path(__file__).resolve().parent
CACHE = HERE.parent / "build" / "measurement" / "bays.geojson"
SERVICE = (
    "https://services7.arcgis.com/v8XBa2naYNQGOjlG/arcgis/rest/services/"
    "PS_AST_PARKINGBAYSEXPLODED_PV/FeatureServer/0/query"
)


def general_parking(data):
    # This layer repeats the same geometry once per restriction. Count all
    # records before filtering, so a time-dependent clearway is never used.
    rows = json.loads(data)["features"]
    shapes = sh.get_parts(sh.from_geojson(data))
    _, index, counts = np.unique(sh.to_wkb(sh.normalize(shapes)), return_index=True, return_counts=True)
    allowed = {"MOTOR VEHICLE PARKING", "MOTOR VEHICLE NO FEE"}
    selected = [
        i
        for i in index[counts == 1]
        if (rows[i]["properties"]["RESTRICT_TYPE"] or "").strip() in allowed
    ]
    polygons = sh.transform(shapes[selected], lambda p: (p - [115.855, -31.96]) * [94500, -110890])
    ids = [rows[i]["properties"]["OBJECTID"] for i in selected]
    return polygons, ids


def rectangle(centre, yaw, length, width):
    axis = np.array([math.sin(yaw), -math.cos(yaw)])
    f = axis * (length / 2)
    a = np.array([axis[1], -axis[0]]) * (width / 2)
    return sh.Polygon(centre + [f + a, f - a, -f - a, -f + a])


def placements(edges, widths, polygons, ids):
    paths = np.array([sh.LineString(e["p"]) for e in edges])
    nominal = np.array([e["w"] for e in edges]) / 2
    traffic = sh.STRtree(paths)
    survey = sh.STRtree(polygons)
    film = sh.LineString([(315, -150), (508, -76), (671, -15), (783, 31), (920, 90)])
    occupied = []
    result = []

    def clear(area, paved):
        nearby = traffic.query(area, predicate="dwithin", distance=nominal.max() + .10)
        return (
            paved.contains_properly(area)
            and np.all(sh.distance(paths[nearby], area) > nominal[nearby] + .10)
            and not sh.dwithin(film, area, 23)
            and not np.any(sh.intersects(occupied, area))
        )

    for i, width in sorted((int(k), w) for k, w in widths.items()):
        # A full-size car needs 1.90 m plus 10 cm on the traffic side
        # and 5 cm at the kerb. Original lane widths remain unchanged.
        if width / 2 - nominal[i] <= 2.05:
            continue
        path = paths[i]
        paved = path.buffer(width / 2 - .05, cap_style="flat")
        candidates = survey.query(paved, predicate="intersects")
        for j in sorted(candidates, key=ids.__getitem__):
            bay = polygons[j]
            box = bay.minimum_rotated_rectangle
            if box.geom_type != "Polygon" or not bay.is_valid:
                continue
            sides = np.diff(sh.get_coordinates(box), axis=0)
            lengths = np.linalg.norm(sides, axis=1)
            length, breadth = lengths.max(), lengths.min()
            if length < 4.95 or breadth < 1.90:
                continue
            centre = sh.get_coordinates(box.centroid)[0].round(4)
            # Leave the entire body within collision.py's 2.4 km city disc.
            if math.hypot(centre[0], centre[1] + 200) > 2397:
                continue
            along = path.project(box.centroid)
            if not 0 < along < path.length:
                continue
            # For east/south coordinates, the left normal is (dz, -dx).
            # Face the traffic on this side, or follow a one-way edge.
            before = path.interpolate(max(0, along - 1))
            after = path.interpolate(along + 1)
            dx, dz = after.x - before.x, after.y - before.y
            offset = centre - sh.get_coordinates(path.interpolate(along))[0]
            direction = np.array([dx, dz])
            if not edges[i]["oneway"] and offset @ [dz, -dx] < 0:
                direction *= -1
            axis = sides[lengths.argmax()] / length
            if axis @ direction < 0:
                axis = -axis
            yaw = round(math.atan2(axis[0], -axis[1]), 7)
            body = rectangle(centre, yaw, 4.95, 1.90)
            if not bay.covers(body) or not clear(body, paved):
                continue
            # Place the centre of a line up to 10 cm wide 8 cm inside
            # the survey rectangle. Skip paint on irregular or clipped bays.
            ml, mw = round(float(length) - .16, 3), round(float(breadth) - .16, 3)
            paint = rectangle(centre, yaw, ml + .10, mw + .10)
            if ml >= 4.95 and mw >= 1.90 and bay.covers(paint) and clear(box, paved):
                occupied.append(paint)
            else:
                ml = mw = 0
                occupied.append(body)
            result.append([*centre, yaw, ml, mw, ids[j]])
    return sorted(result, key=lambda row: row[-1])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--refresh", action="store_true", help="fetch the City of Perth parking survey")
    parser.add_argument("--bays", type=Path, default=CACHE, help="survey cache path")
    args = parser.parse_args()
    if args.refresh:
        fetch_survey(SERVICE, args.bays)
    elif not args.bays.is_file():
        parser.error("Missing parking survey. Run with --refresh to fetch it.")
    roads = (HERE.parent / "portable" / "roads.json").read_bytes()
    widths = (HERE / "road-widths.json").read_bytes()
    measured = json.loads(widths)
    if hashlib.sha256(roads).hexdigest() != measured["roads_sha256"]:
        raise ValueError("Road graph changed. Rebuild geo/road-widths.json first.")
    polygons, ids = general_parking(args.bays.read_bytes())
    bays = placements(json.loads(roads)["edges"], measured["widths"], polygons, ids)
    if not bays:
        raise ValueError("No suitable parking bays. Check the survey and road widths.")
    lookup = {
        "source": "City of Perth, Parking Bays Exploded (CC BY 4.0), derived car positions and outlines",
        "url": "https://www.arcgis.com/home/item.html?id=f0224db0c0784dd88fb5820676eced5f",
        "license": "https://creativecommons.org/licenses/by/4.0/",
        "roads_sha256": measured["roads_sha256"],
        "widths_sha256": hashlib.sha256(widths).hexdigest(),
        "bays": bays,
    }
    (HERE / "parking-bays.json").write_text(json.dumps(lookup, separators=(",", ":")) + "\n")
    print(f"{len(bays)} eligible bays, {sum(b[3] > 0 for b in bays)} with full outlines")


if __name__ == "__main__":
    main()
