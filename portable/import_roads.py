"""Convert the Perth road graph of the mapz drive game to this repository's grid.

Usage: python portable/import_roads.py /path/to/mapz/web/perth/roads.json

mapz builds its graph from OpenStreetMap ways (© OpenStreetMap contributors, ODbL 1.0).
Its scene uses metres on GDA2020 MGA zone 50 (EPSG:7850) from an origin on St Georges
Terrace, with +X east and +Z south. This step needs pyproj. collision.py reads the result.
"""

import json
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
MAPZ_CRS, MAPZ_ORIGIN = (
    7850,
    (-31.9550, 115.8600),
)  # mapz scripts/cities.py: lat, lon of scene (0, 0)
CENTRE, REACH = (
    (0, -200),
    2450,
)  # collision.py blocks the cells more than 2400 m from the centre


def to_scene(points, to_grid):
    """mapz scene points (n, 2) to this repository's scene: FORMAT.md."""
    east, north = to_grid.transform(MAPZ_ORIGIN[1], MAPZ_ORIGIN[0])
    lon, lat = to_grid.transform(
        east + points[:, 0], north - points[:, 1], direction="INVERSE"
    )
    return np.stack([(lon - 115.855) * 94500, (-31.96 - lat) * 110890], axis=1)


def convert(graph, to_grid):
    """Keep the edges that come within REACH of the city centre. Each edge keeps its end
    nodes (a, b), its points (p), its one-way flag, its speed in m/s and its carriageway
    width (w)."""
    edges = []
    for edge in graph["edges"]:
        p = to_scene(np.array(edge["p"], dtype="f8"), to_grid)
        if np.hypot(p[:, 0] - CENTRE[0], p[:, 1] - CENTRE[1]).min() > REACH:
            continue
        edges.append(
            {
                "a": edge["a"],
                "b": edge["b"],
                "oneway": edge["oneway"],
                "speed": edge["speed"],
                "w": edge["w"],
                "p": p.round(2).tolist(),
            }
        )
    return {
        "source": "mapz web/perth/roads.json, © OpenStreetMap contributors, ODbL 1.0",
        "edges": edges,
    }


if __name__ == "__main__":
    from pyproj import Transformer

    source = json.loads(Path(sys.argv[1]).read_text())
    roads = convert(source, Transformer.from_crs(4326, MAPZ_CRS, always_xy=True))
    (HERE / "roads.json").write_text(json.dumps(roads, separators=(",", ":")))
    print(f"roads.json: {len(roads['edges'])} of {len(source['edges'])} edges")
