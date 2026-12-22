"""Read the filtered OpenStreetMap extract once and cache what the street build needs.

Coordinates use the project grid: x = (lon - 115.855) * 94500 east, z = (-31.96 - lat) * 110890
south, in metres. Usage: python streets/osm.py geo/raw/Perth.osm.pbf build/streets/osm.pkl
"""

import pickle
import sys
from pathlib import Path

import osmium

X0, X1, Z0, Z1 = -3200, 3000, -2200, 2900  # the street-level world
DRIVE = {
    "motorway", "trunk", "primary", "secondary", "tertiary", "unclassified", "residential",
    "living_street", "motorway_link", "trunk_link", "primary_link", "secondary_link",
    "tertiary_link", "service", "busway",
}
WALK = {"footway", "pedestrian", "path", "steps", "cycleway", "corridor", "track"}
POINTS = ("highway", "amenity", "natural", "barrier", "leisure", "tourism", "man_made", "railway")


def grid(lon, lat):
    return (lon - 115.855) * 94500, (-31.96 - lat) * 110890


def read(path):
    margin = 260
    ways, rails, barriers, points, restrictions, routes, cliffs = [], [], [], [], [], [], []
    for f in osmium.FileProcessor(str(path)).with_locations():
        if f.is_node():
            if not f.location.valid():
                continue
            x, z = grid(f.location.lon, f.location.lat)
            if not (X0 - margin < x < X1 + margin and Z0 - margin < z < Z1 + margin):
                continue
            t = dict(f.tags)
            if any(k in t for k in POINTS):
                points.append((f.id, round(x, 2), round(z, 2), t))
        elif f.is_way():
            t = dict(f.tags)
            kind = "highway" if "highway" in t else "railway" if "railway" in t else "barrier" if "barrier" in t else "cliff" if t.get("natural") == "cliff" else None
            if not kind:
                continue
            nodes = []
            for n in f.nodes:
                if n.location.valid():
                    x, z = grid(n.location.lon, n.location.lat)
                    nodes.append((n.ref, round(x, 3), round(z, 3)))
            if len(nodes) < 2 or not any(
                X0 - margin < x < X1 + margin and Z0 - margin < z < Z1 + margin for _, x, z in nodes
            ):
                continue
            {"highway": ways, "railway": rails, "barrier": barriers, "cliff": cliffs}[kind].append((f.id, nodes, t))
        elif f.is_relation():
            t = dict(f.tags)
            if t.get("type") == "restriction":
                restrictions.append([(m.type, m.ref, m.role) for m in f.members])
            elif t.get("type") == "route" and "name" in t:
                routes.append((t["name"], [(m.type, m.ref, m.role) for m in f.members]))
    return dict(ways=ways, rails=rails, barriers=barriers, points=points, restrictions=restrictions, routes=routes, cliffs=cliffs)


if __name__ == "__main__":
    out = Path(sys.argv[2])
    out.parent.mkdir(parents=True, exist_ok=True)
    data = read(sys.argv[1])
    out.write_bytes(pickle.dumps(data, protocol=5))
    print({k: len(v) for k, v in data.items()})
