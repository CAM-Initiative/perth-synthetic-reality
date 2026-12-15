"""Offline checks. Run geo/.venv/bin/python -m unittest geo.test_road_widths."""

import hashlib
import importlib.util
import json
import unittest

import numpy as np

if importlib.util.find_spec("shapely") is None:
    raise unittest.SkipTest("Kerb survey tests require the geo environment")

if __package__:
    from . import road_widths as roads
else:
    import road_widths as roads


def edge(z=0, width=7, oneway=False, reverse=False):
    points = [[0, z], [100, z]]
    return {"w": width, "p": points[::-1] if reverse else points, "oneway": oneway, "speed": 13.4}


def kerbs(*levels):
    return np.array([[[0, z], [100, z]] for z in levels], dtype=float)


class Kerbs(unittest.TestCase):
    def test_projection_keeps_multipart_lines_separate(self):
        lines = [[[115.855, -31.96], [115.856, -31.96]], [[115.855, -31.961], [115.856, -31.961]]]
        geom = {"type": "MultiLineString", "coordinates": lines}
        data = {"type": "FeatureCollection", "features": [{"type": "Feature", "geometry": geom}]}
        expected = [[[0, 0], [94.5, 0]], [[0, 110.89], [94.5, 110.89]]]
        np.testing.assert_allclose(roads.kerb_segments(json.dumps(data)), expected, atol=1e-5)

    def test_measure_both_sides_and_ignore_a_short_island(self):
        survey = np.vstack((kerbs(-5, 5), [[[44, 2], [56, 2]]]))
        widths, samples, pairs = roads.measurements([edge()], survey, [])
        self.assertEqual(widths, {"0": 10})
        self.assertGreaterEqual(samples["0"], 15)
        self.assertEqual(pairs, {})

    def test_no_one_sided_widening_narrowing_or_large_offset(self):
        for survey in (kerbs(-5), kerbs(-3, 3), kerbs(-2, 8), kerbs(-10, 10)):
            self.assertFalse(roads.measurements([edge()], survey, [])[0])

    def test_confirm_opposing_carriageways_and_leave_a_median(self):
        split = [edge(oneway=True), edge(9, oneway=True, reverse=True)]
        widths, _, pairs = roads.measurements(split, kerbs(-5, 14), [])
        self.assertEqual(pairs, {"0": 1, "1": 0})
        self.assertGreater(widths["0"], 7)
        self.assertLess((widths["0"] + widths["1"]) / 2, 8.8)
        split[1]["p"].reverse()
        self.assertFalse(roads.measurements(split, kerbs(-5, 14), [])[0])

    def test_buildings_motorways_short_edges_and_film_are_protected(self):
        building = roads.sh.box(40, 4, 50, 7)
        self.assertFalse(roads.measurements([edge()], kerbs(-5, 5), [building])[0])
        for path in (dict(edge(), speed=26.8), dict(edge(), p=[[0, 0], [25, 0]])):
            self.assertFalse(roads.measurements([path], kerbs(-5, 5), [])[0])
        film = dict(edge(), p=[[700, 10], [800, 10]])
        self.assertFalse(roads.measurements([film], kerbs(5, 15) + [700, 0], [])[0])

    def test_bundled_indices_match_source_and_retain_median_clearance(self):
        raw = roads.ROADS.read_bytes()
        edges = json.loads(raw)["edges"]
        lookup = json.loads(roads.OUTPUT.read_bytes())
        self.assertEqual(hashlib.sha256(raw).hexdigest(), lookup["roads_sha256"])
        widths = lookup["widths"]
        self.assertEqual(widths.keys(), lookup["samples"].keys())
        for key, width in widths.items():
            self.assertGreater(width, edges[int(key)]["w"])
            self.assertGreaterEqual(lookup["samples"][key], 4)
        for key, j in lookup["paired"].items():
            a, b = edges[int(key)], edges[j]
            self.assertTrue(a["oneway"] and b["oneway"])
            distance = roads.sh.LineString(a["p"]).distance(roads.sh.LineString(b["p"]))
            self.assertGreaterEqual(distance, (widths[key] + widths.get(str(j), b["w"])) / 2 + 0.2)


if __name__ == "__main__":
    unittest.main()
