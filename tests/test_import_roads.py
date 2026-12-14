"""Tests for the road graph import (portable/import_roads.py)."""

import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "portable"))

from import_roads import convert, to_scene  # noqa: E402


class FlatGrid:
    """In place of pyproj: a metric grid with the scale that this scene uses."""

    def transform(self, x, y, direction="FORWARD"):
        if direction == "INVERSE":
            return x / 94500, y / 110890
        return x * 94500, y * 110890


def test_the_mapz_origin_goes_to_its_place_in_this_scene():
    # mapz (0, 0) is 0.005 degrees east and 0.005 degrees north of this scene's origin.
    points = to_scene(np.array([[0.0, 0.0], [100.0, 50.0]]), FlatGrid())

    assert np.allclose(points, [[472.5, -554.45], [572.5, -504.45]], atol=1e-6)


def test_convert_keeps_the_near_roads_with_their_nodes_width_and_direction():
    near = {
        "a": 1,
        "b": 2,
        "oneway": True,
        "speed": 14,
        "w": 7.0,
        "p": [[0, 0], [50, 0]],
    }
    far = dict(near, a=2, b=3, p=[[5000, 0], [5050, 0]])

    roads = convert({"nodes": [], "edges": [near, far]}, FlatGrid())

    (edge,) = roads["edges"]
    assert (edge["a"], edge["b"], edge["oneway"], edge["w"]) == (1, 2, True, 7.0)
    assert edge["speed"] == 14
    assert edge["p"] == [[472.5, -554.45], [522.5, -554.45]]
    assert "OpenStreetMap" in roads["source"]
