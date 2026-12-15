"""Run from the repository root: python -m pytest tests/test_collision.py"""

import gzip
import hashlib
import json
import math
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "portable"))
from collision import (
    DECK,
    ROAD_STEP,
    TERRAIN,
    Grid,
    calibrated_edges,
    drive_data,
    load,
    payload,
    road_runs,
)

ROOF = 4
VEHICLE = 13
GRID = Grid(x_left=0, z_top=0, cols=60, rows=40, res=1.0, centre=(30, 20), radius=1000)


def slab(x0, z0, x1, z1, y, kind):
    """Two triangles for a level rectangle: (corners (2, 3, 3), kinds (2,))."""
    a, b, c, d = (x0, y, z0), (x1, y, z0), (x1, y, z1), (x0, y, z1)
    return np.array([[a, b, c], [a, c, d]], dtype="f4"), np.full(2, kind)


def scene(*slabs):
    return np.concatenate([s[0] for s in slabs]), np.concatenate([s[1] for s in slabs])


def is_set(bits, grid, x, z):
    """Read one cell the way the viewer does: packed bits, most significant bit first."""
    col = math.floor((x - grid.x_left) / grid.res)
    row = math.floor((z - grid.z_top) / grid.res)
    i = row * grid.cols + col
    return bool((bits[i >> 3] >> (7 - (i & 7))) & 1)


def blocked_at(data, x, z):
    return is_set(np.packbits(data["blocked"].ravel()), GRID, x, z)


LAND = slab(0, 0, 60, 30, 2.0, TERRAIN)  # the rows from z = 30 to z = 40 are open water


def test_a_street_is_free_and_a_building_is_blocked():
    data = drive_data(*scene(LAND, slab(10, 10, 20, 20, 12.0, ROOF)), GRID)
    assert blocked_at(data, 15.5, 15.5)
    assert not blocked_at(data, 5.5, 15.5)
    assert not blocked_at(data, 25.5, 15.5)


def test_the_river_is_blocked():
    data = drive_data(*scene(LAND), GRID)
    assert not blocked_at(data, 30.5, 29.5)
    assert blocked_at(data, 30.5, 30.5)


def test_a_bridge_deck_over_the_river_is_free_and_gives_its_height():
    data = drive_data(*scene(LAND, slab(28, 26, 36, 40, 6.0, DECK)), GRID)
    assert not blocked_at(data, 30.5, 35.5)
    assert blocked_at(data, 20.5, 35.5)
    # Height cells are 4 m. The cell at x 28..32, z 32..36 is all deck.
    assert data["height"][8, 7] == 6.0
    assert data["height"][2, 2] == 2.0


def test_a_low_kerb_and_a_small_object_do_not_block():
    kerb = slab(10, 10, 20, 20, 2.3, 0)
    parked_car = slab(30, 10, 32, 14, 3.4, 0)
    data = drive_data(*scene(LAND, kerb, parked_car), GRID)
    assert not blocked_at(data, 15.5, 15.5)
    assert not blocked_at(data, 31.5, 12.5)


def test_vehicle_paint_and_solids_below_a_deck_do_not_block():
    deck = slab(28, 10, 36, 40, 6.0, DECK)
    pier = slab(28, 30, 36, 34, 4.0, 0)
    bus = slab(40, 10, 44, 22, 5.0, VEHICLE)
    data = drive_data(*scene(LAND, deck, pier, bus), GRID)
    assert not blocked_at(data, 30.5, 32.5)
    assert not blocked_at(data, 42.5, 15.5)


def test_everything_outside_the_detailed_radius_is_blocked():
    near = Grid(
        x_left=0, z_top=0, cols=60, rows=40, res=1.0, centre=(10, 10), radius=15
    )
    data = drive_data(*scene(LAND), near)
    assert not data["blocked"][10, 20]
    assert data["blocked"][10, 30]


def test_water_height_cells_take_the_height_of_the_land_beside_them():
    data = drive_data(*scene(LAND), GRID)
    assert data["height"][8, 5] == 2.0  # z 32..36 is water, one cell from the land
    assert data["height"].dtype == np.float32


def test_the_payload_holds_a_header_the_packed_cells_and_the_heights():
    data = drive_data(*scene(LAND, slab(10, 10, 20, 20, 12.0, ROOF)), GRID)
    raw = payload(data, GRID, start=(5.0, 5.0, 1.5))
    (n,) = struct.unpack_from("<I", raw)
    head = json.loads(raw[4 : 4 + n])
    assert head["grid"] == {"x_left": 0, "z_top": 0, "cols": 60, "rows": 40, "res": 1.0}
    assert head["height"] == {
        "x_left": 0,
        "z_top": 0,
        "cols": 15,
        "rows": 10,
        "res": 4.0,
        "scale": 64,
    }
    assert head["start"] == [5.0, 5.0, 1.5]
    bits = np.frombuffer(raw, "u1", 60 * 40 // 8, 4 + n)
    assert is_set(bits, GRID, 15.5, 15.5) and not is_set(bits, GRID, 5.5, 15.5)
    heights = np.frombuffer(raw, "<u2", 150, 4 + n + 300)
    assert heights[0] == 2.0 * 64 and len(raw) == 4 + n + 300 + 300


def test_load_decodes_the_mesh_the_way_the_vertex_shader_does(tmp_path):
    mesh = np.zeros((2, 3, 8), dtype="<i2")
    mesh[0, :, :4] = [[8, 64, 16, 5], [16, 128, 8, 5], [-8, 32, 0, 5]]
    mesh[1, :, :4] = [
        [256, 512, -256, 16 | 9]
    ] * 3  # Civic Heart: 1/256 m from its origin
    path = tmp_path / "city.gz"
    with gzip.open(path, "wb") as f:
        f.write(mesh.tobytes())
    xyz, kind = load(path)
    assert kind.tolist() == [5, 9]
    assert xyz[0].tolist() == [[1, 1, 2], [2, 2, 1], [-1, 0.5, 0]]
    assert xyz[1, 0].tolist() == [-354, 82, 1455]


# Land that climbs to the east: y = 2 + x / 10. Open water from z = 30.
HILL = (
    np.array(
        [[(0, 2, 0), (60, 8, 0), (60, 8, 30)], [(0, 2, 0), (60, 8, 30), (0, 2, 30)]],
        dtype="f4",
    ),
    np.full(2, TERRAIN),
)
STREET = {
    "a": 3,
    "b": 4,
    "oneway": True,
    "speed": 13.4,
    "w": 7.0,
    "p": [[5, 15], [45, 15]],
}


def test_kerb_width_does_not_add_lanes_and_survives_a_cut():
    graph = json.dumps({"edges": [STREET]}).encode()
    lookup = {"roads_sha256": hashlib.sha256(graph).hexdigest(), "widths": {"0": 12.6}}
    with np.testing.assert_raises_regex(ValueError, "Road graph changed"):
        calibrated_edges(graph + b" ", lookup)
    edges = calibrated_edges(graph, lookup)
    data = drive_data(*scene(HILL, slab(20, 10, 30, 20, 30.0, ROOF)), GRID)
    runs = road_runs(edges, data, GRID)
    assert len(runs) == 2
    for segment in runs:
        assert (segment["w"], segment["travel"], segment["lanes"]) == (12.6, 7, 2)


def test_a_road_gets_close_points_with_the_height_of_the_land():
    (run,) = road_runs([STREET], drive_data(*scene(HILL), GRID), GRID)
    assert (run["a"], run["b"], run["oneway"], run["w"]) == (3, 4, True, 7.0)
    assert run["speed"] == 13.4
    p = np.array(run["p"])
    assert p[0, :2].tolist() == [5, 15] and p[-1, :2].tolist() == [45, 15]
    assert np.diff(p[:, 0]).max() <= ROAD_STEP
    assert np.abs(p[:, 2] - (2 + p[:, 0] / 10)).max() < 0.02


def test_a_road_through_a_building_is_cut_and_the_cut_ends_have_no_node():
    data = drive_data(*scene(HILL, slab(20, 10, 30, 20, 30.0, ROOF)), GRID)
    first, second = road_runs([STREET], data, GRID)
    assert (first["a"], first["b"]) == (3, -1) and (second["a"], second["b"]) == (-1, 4)
    assert first["p"][-1][0] < 20 and second["p"][0][0] > 30
    assert first["p"][0][:2] == [5, 15] and second["p"][-1][:2] == [45, 15]


def test_a_road_on_open_water_is_left_out():
    river = dict(STREET, p=[[5, 35], [45, 35]])
    assert road_runs([river], drive_data(*scene(HILL), GRID), GRID) == []


def test_the_payload_ends_with_the_road_mesh_and_the_header_holds_its_size():
    data = drive_data(*scene(HILL), GRID)
    mesh = np.arange(6, dtype="<f4")

    raw = payload(data, GRID, start=(1.0, 2.0, 0.5), mesh=mesh)

    (n,) = struct.unpack_from("<I", raw)
    assert json.loads(raw[4 : 4 + n])["mesh"] == 6
    assert raw.endswith(mesh.tobytes())


def test_a_payload_with_no_road_mesh_has_zero_vertices():
    raw = payload(drive_data(*scene(HILL), GRID), GRID, start=(1.0, 2.0, 0.5))
    (n,) = struct.unpack_from("<I", raw)
    head = json.loads(raw[4 : 4 + n])
    assert (head["mesh"], head["hidden"], head["parked"]) == (0, 0, [])


def test_the_payload_holds_the_parked_cars_and_ends_with_the_hidden_triangles():
    data = drive_data(*scene(HILL), GRID)
    mesh = np.arange(6, dtype="<f4")
    hidden = np.array([1, 0, 0, 1, 0, 0, 0, 0, 1], dtype=bool)  # one bit for a triangle

    raw = payload(
        data,
        GRID,
        start=(1.0, 2.0, 0.5),
        mesh=mesh,
        hidden=hidden,
        parked=[[3, 4, 0.5]],
    )

    (n,) = struct.unpack_from("<I", raw)
    head = json.loads(raw[4 : 4 + n])
    assert head["hidden"] == 9 and head["parked"] == [[3, 4, 0.5]]
    assert raw.endswith(mesh.tobytes() + bytes([0b10010000, 0b10000000]))


def test_the_payload_header_holds_the_roads():
    data = drive_data(*scene(HILL), GRID)
    roads = road_runs([STREET], data, GRID)
    raw = payload(data, GRID, start=(5.0, 5.0, 1.5), roads=roads)
    (n,) = struct.unpack_from("<I", raw)
    assert json.loads(raw[4 : 4 + n])["roads"] == roads
