"""Measure road widths from the City of Perth's Kerb Lines survey.

After geo/extract.py, run geo/.venv/bin/python geo/road_widths.py --refresh
to fetch the survey and update the lookup. Without --refresh the local
GeoJSON is used offline. Only use a locally generated features.pkl cache.
Indices refer to the original mapz edges *before* clipping in collision.py.
"""

import argparse
import hashlib
import json
import pickle
from pathlib import Path

import numpy as np
import shapely as sh

if __package__:
    from .perth_surveys import fetch_survey
else:
    from perth_surveys import fetch_survey

HERE = Path(__file__).resolve().parent
ROADS = HERE.parent / "portable" / "roads.json"
CACHE = HERE.parent / "build" / "measurement" / "kerbs.geojson"
OUTPUT = HERE / "road-widths.json"
SERVICE = (
    "https://services7.arcgis.com/v8XBa2naYNQGOjlG/ArcGIS/rest/services/"
    "INF_RD_KERBLINES_PV/FeatureServer/0/query"
)


def kerb_segments(data):
    # The GeoJSON contains both LineStrings and MultiLineStrings. Never
    # join consecutive parts when splitting the survey into straight lines.
    lines = sh.get_parts(sh.get_parts(sh.from_geojson(data)))
    points, index = sh.get_coordinates(lines, return_index=True)
    points = (points - [115.855, -31.96]) * [94500, -110890]
    return np.stack((points[:-1], points[1:]), axis=1)[np.diff(index) == 0]


def sections(paths):
    """Place transects at roughly four metre intervals away from junctions."""
    lengths = sh.length(paths)
    n = np.maximum(0, np.floor((lengths - 20) / 4).astype(int) + 1)
    edge = np.repeat(np.arange(len(paths)), n)
    along = np.arange(len(edge)) - np.repeat(np.cumsum(n) - n, n)
    d = lengths[edge] / 2 + 4 * (along - (n[edge] - 1) / 2)

    def at(offset):
        return sh.get_coordinates(sh.line_interpolate_point(paths[edge], d + offset))

    tangent = at(1) - at(-1)
    normal = tangent[:, ::-1] * [-1, 1]
    normal /= np.maximum(1e-8, np.linalg.norm(normal, axis=1))[:, None]
    return edge, at(0), normal


def distances(segments, origins, normals):
    """Take the first kerb in each direction, rejecting oblique cuts."""
    cuts = sh.linestrings(np.stack((origins - 24 * normals, origins + 24 * normals), axis=1))
    lines = sh.linestrings(segments)
    i, j = sh.STRtree(lines).query(cuts, predicate="intersects")
    hits = sh.intersection(cuts[i], lines[j])
    # A transect can pass through a kerb vertex or lie on a driveway return.
    point = sh.get_type_id(hits) == 0
    i, j = i[point], j[point]
    intersection = sh.get_coordinates(hits[point])
    distance = np.sum((intersection - origins[i]) * normals[i], axis=1)
    delta = segments[j, 1] - segments[j, 0]
    dot = np.abs(np.sum(delta * normals[i], axis=1)) / np.linalg.norm(delta, axis=1)
    # Consider even kerbs on an angle before selecting the nearest. Looking
    # through a driveway return can pick up an unrelated parallel street.
    result = np.full((len(origins), 2), np.inf)
    side = (distance > 0).astype(int)
    np.minimum.at(result, (i, side), np.abs(distance))
    nearest = np.abs(distance) == result[i, side]
    result[i[nearest & (dot > 0.30)]] = np.inf
    return result


def divided(paths, edge, points, normals, sides, base, oneway):
    """Measure split streets only where both outer kerbs and the two axes agree.

    Perth drives on the left, so the other carriageway crosses the right ray.
    The two centre lines must run in opposite directions (within 14 degrees).
    A first hit on a median kerb will instead use the normal single-road test.
    """
    valid = np.isfinite(sides).all(axis=1) & oneway[edge]
    idx = np.flatnonzero(valid)
    cuts = sh.linestrings(np.stack((points[idx], points[idx] + 18 * normals[idx]), axis=1))
    i, j = sh.STRtree(paths).query(cuts, predicate="crosses")
    i = idx[i]
    use = (edge[i] != j) & oneway[j]
    i, j = i[use], j[use]
    # Ambiguous intersections can be junctions, slip lanes or curved roads.
    unique = np.bincount(i, minlength=len(edge))[i] == 1
    i, j = i[unique], j[unique]
    closest = sh.line_locate_point(paths[j], sh.points(points[i]))
    before = sh.line_interpolate_point(paths[j], np.maximum(0, closest - 1))
    after = sh.line_interpolate_point(paths[j], closest + 1)
    d = sh.get_coordinates(after) - sh.get_coordinates(before)
    d /= np.maximum(np.linalg.norm(d, axis=1), 1e-8)[:, None]
    dot = (d[:, ::-1] * [-1, 1] * normals[i]).sum(axis=1)
    gap = sh.distance(sh.points(points[i]), paths[j])
    outer, across = sides[i].T
    other = across - gap
    # Offset centre lines cannot be moved without changing the map topology.
    # Bound the symmetric widening to leave room for the median and the
    # existing opposing width, and never exceed the two measured outer kerbs.
    limit = np.minimum(gap - 0.35, outer + across - base[j])
    width = np.minimum(2 * outer, limit)
    keep = (
        (dot < -0.97)
        & (gap > base[j] + 0.2)
        & (other >= 1.5)
        & (other <= base[j] / 2 + 3.4)
        & (outer <= base[edge[i]] / 2 + 3.4)
        & (outer - width / 2 <= 1.25)
    )
    opposite = np.full(len(edge), -1)
    target = np.full(len(edge), np.nan)
    cap = np.full(len(edge), np.inf)
    opposite[i[keep]] = j[keep]
    target[i[keep]] = width[keep]
    cap[i[keep]] = limit[keep]
    return opposite, target, cap


def measurements(edges, segments, buildings):
    paths = np.array([sh.LineString(e["p"]) for e in edges])
    base = np.array([e["w"] for e in edges])
    oneway = np.array([e["oneway"] and e["speed"] < 22 for e in edges])
    edge, points, normals = sections(paths)
    sides = distances(segments, points, normals)
    # Exclude cuts entering another road, including the opposite half of
    # a split avenue when the median kerbs are absent from the survey.
    probed = sh.points(points)
    i, j = sh.STRtree(paths).query(probed, predicate="dwithin", distance=24)
    other = edge[i] != j
    i, j = i[other], j[other]
    nearest = np.full(len(edge), np.inf)
    np.minimum.at(nearest, i, sh.distance(probed[i], paths[j]) - base[j] / 2)
    widths = sides.sum(axis=1)
    # Permit up to 3.4 m on each side for shoulders, bus or parking bays.
    # A large centreline offset would put a symmetric road over one kerb.
    valid = (
        np.isfinite(widths)
        & (widths <= base[edge] + 6.8)
        & (sides.min(axis=1) >= 1.5)
        & (sides.max(axis=1) <= nearest)
        & (sides.max(axis=1) <= sides.min(axis=1) + 3.5)
    )
    opposite, target, cap = divided(paths, edge, points, normals, sides, base, oneway)
    # Leave the hand-modelled Riverside Drive film set and freeway decks
    # alone. The film uses a separate carriageway and kerb mesh.
    film = sh.LineString([(315, -150), (508, -76), (671, -15), (783, 31), (920, 90)])
    protected = sh.dwithin(paths, film, 23)
    result, samples, paired = {}, {}, {}
    footprints = sh.STRtree(buildings)
    counts = np.bincount(edge, minlength=len(edges))
    for i, e in enumerate(edges):
        if protected[i] or e["speed"] >= 22 or counts[i] < 4:
            continue
        cuts = edge == i
        ok = valid & cuts
        split = ok.sum() < max(4, counts[i] * 0.5)
        if split:
            ok = cuts & (opposite >= 0)
            if ok.sum() < max(4, counts[i] * 0.5) or len(np.unique(opposite[ok])) != 1:
                continue
        # A representative mid-block width must be supported by several
        # evenly spaced cuts. Reject variable layouts with no clear width.
        values = (target if split else widths)[ok]
        inliers = np.abs(values - np.median(values)) <= 0.85
        if inliers.sum() < max(4, counts[i] * 0.4):
            continue
        if not split and abs(np.median(sides[ok][inliers, 0] - sides[ok][inliers, 1])) > 2.5:
            continue
        width = np.median(values[inliers])
        if split:
            width = min(width, np.min(cap[ok][inliers]))
        measured = round(float(width), 1)
        if measured < base[i] + 0.2:
            continue
        # The renderer keeps the original road axis, so a real asymmetric
        # kerb measurement might otherwise push the opposite side into a wall.
        ribbon = paths[i].buffer(measured / 2, cap_style="flat", join_style="mitre")
        if len(footprints.query(ribbon, predicate="intersects")):
            continue
        result[str(i)] = measured
        samples[str(i)] = int(inliers.sum())
        if split:
            paired[str(i)] = int(opposite[ok][0])
    # Check full polylines after calibration, including the unmeasured ends.
    # Skip pairs that merge or no longer have space for a median.
    for key, j in list(paired.items()):
        other_width = result.get(str(j), base[j])
        if paths[int(key)].distance(paths[j]) < (result[key] + other_width) / 2 + 0.2:
            del result[key], samples[key], paired[key]
    return result, samples, paired


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--refresh", action="store_true", help="fetch the City of Perth kerbs")
    parser.add_argument("--kerbs", type=Path, default=CACHE, help="survey cache path")
    args = parser.parse_args()
    if args.refresh:
        fetch_survey(SERVICE, args.kerbs)
    elif not args.kerbs.is_file():
        parser.error("Missing Kerb Lines GeoJSON. Run with --refresh to fetch it.")
    roads = ROADS.read_bytes()
    edges = json.loads(roads)["edges"]
    kerbs = args.kerbs.read_bytes()
    features = pickle.loads((HERE / "features.pkl").read_bytes())
    buildings = [g for g, tags in features["building"] if not tags.get("min_height")]
    widths, samples, paired = measurements(edges, kerb_segments(kerbs), buildings)
    if not widths:
        raise ValueError("No reliable kerb measurements. Check the inputs.")
    lookup = {
        "roads_sha256": hashlib.sha256(roads).hexdigest(),
        "kerbs_sha256": hashlib.sha256(kerbs).hexdigest(),
        "source": "City of Perth, Kerb Lines (CC BY 4.0), widths derived from perpendicular sections",
        "url": "https://www.arcgis.com/home/item.html?id=a5412ab1df0045df87b748f644831ed2",
        "license": "https://creativecommons.org/licenses/by/4.0/",
        "widths": widths,
        "samples": samples,
        "paired": paired,
    }
    OUTPUT.write_text(json.dumps(lookup, separators=(",", ":")) + "\n")
    length = sum(sh.LineString(edges[int(i)]["p"]).length for i in widths)
    print(f"{len(widths)} widened edges, {length / 1000:.2f} km, {sum(samples.values())} transects")


if __name__ == "__main__":
    main()
