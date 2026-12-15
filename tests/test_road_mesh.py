"""Tests for the road layer of the drive mode (portable/road_mesh.py)."""

import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "portable"))

from road_mesh import ASPHALT, KERB, LIFT, PAINT, road_mesh


def flat(points):
    return np.full(len(points), 5.0)


def road(p, w=7.0, oneway=False, a=-1, b=-1):
    return {"a": a, "b": b, "oneway": oneway, "w": w, "p": [[x, z, 0] for x, z in p]}


def layer(mesh, colour):
    """The triangles of one colour, as (n, 3, 2) x and z."""
    chosen = mesh[(mesh["rgba"][:, :3] == colour).all(axis=1)]
    return chosen["p"][:, [0, 2]].reshape(-1, 3, 2).astype("f8")


def area(triangles):
    u, v = triangles[:, 1] - triangles[:, 0], triangles[:, 2] - triangles[:, 0]
    return np.abs(u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0]).sum() / 2


def covers(triangles, x, z):
    a, b, c = (triangles[:, i] - (x, z) for i in range(3))
    sides = [u[:, 0] * v[:, 1] - u[:, 1] * v[:, 0] for u, v in ((a, b), (b, c), (c, a))]
    return bool(
        (
            np.all([s >= -1e-9 for s in sides], axis=0)
            | np.all([s <= 1e-9 for s in sides], axis=0)
        ).any()
    )


def test_a_street_is_an_asphalt_strip_of_its_width_with_a_kerb_on_each_side():
    mesh = road_mesh([road([(0, 0), (30, 0)])], flat)

    asphalt, kerb = layer(mesh, ASPHALT), layer(mesh, KERB)
    assert len(mesh) % 3 == 0
    assert np.isclose(area(asphalt), 30 * 7.0, atol=0.01)
    assert np.isclose(np.abs(asphalt[..., 1]).max(), 3.5)
    assert 3.5 < np.abs(kerb[..., 1]).max() < 4.0


def test_extra_kerbside_space_is_unmarked_asphalt():
    street = road([(0, 0), (30, 0)], w=12.6)
    mesh = road_mesh([dict(street, travel=7, lanes=2)], flat)
    assert np.isclose(area(layer(mesh, ASPHALT)), 30 * 12.6)
    paint = layer(mesh, PAINT)
    assert covers(paint, 14, 0) and np.max(np.abs(paint[..., 1])) < 0.1


def test_the_mesh_lies_a_small_distance_above_the_land_at_each_vertex():
    def slope(points):
        return points[:, 0] * 0.1 + points[:, 1] * 0.02

    mesh = road_mesh([road([(0, 0), (30, 0), (60, 10)])], slope)

    x, y, z = mesh["p"][:, 0], mesh["p"][:, 1], mesh["p"][:, 2]
    assert np.allclose(y, x * 0.1 + z * 0.02 + LIFT, atol=1e-4)


def test_the_kerb_comes_first_then_the_asphalt_then_the_paint():
    mesh = road_mesh([road([(0, 0), (30, 0)]), road([(0, 50), (30, 50)])], flat)

    def where(colour):
        return np.flatnonzero((mesh["rgba"][:, :3] == colour).all(axis=1))

    assert where(KERB).max() < where(ASPHALT).min()
    assert where(ASPHALT).max() < where(PAINT).min()


def test_a_two_way_street_has_a_continuous_centre_line():
    paint = layer(road_mesh([road([(0, 0), (30, 0)])], flat), PAINT)

    assert np.isclose(area(paint), 30 * 0.16, atol=0.01)
    assert np.abs(paint[..., 1]).max() < 0.1


def test_a_one_way_street_has_dashes_between_its_lanes():
    paint = layer(road_mesh([road([(0, 0), (30, 0)], oneway=True)], flat), PAINT)

    # Dashes of 3 m at 0, 12 and 24 m.
    assert np.isclose(area(paint), 3 * 3 * 0.16, atol=0.01)
    assert covers(paint, 13, 0) and not covers(paint, 6, 0)


def test_a_wide_two_way_road_has_dashes_between_the_lanes_of_each_direction():
    paint = layer(road_mesh([road([(0, 0), (30, 0)], w=14.0)], flat), PAINT)

    assert covers(paint, 6, 0)  # the centre line is continuous
    assert covers(paint, 13, 3.5) and covers(paint, 13, -3.5)
    assert not covers(paint, 6, 3.5)


def test_a_narrow_street_has_no_paint():
    mesh = road_mesh([road([(0, 0), (30, 0)], w=5.0)], flat)

    assert len(layer(mesh, PAINT)) == 0


def test_a_bend_keeps_the_road_at_its_width():
    mesh = road_mesh([road([(0, 0), (20, 0), (20, 20)], w=6.0)], flat)

    asphalt = layer(mesh, ASPHALT)
    assert covers(asphalt, 22.5, -2.5)  # the outer corner
    assert not covers(asphalt, 16, 4)  # the inner corner


def test_a_junction_is_filled_and_the_paint_stops_before_it():
    east = road([(0, 0), (30, 0)], b=7)
    south = road([(30, 0), (30, 30)], a=7)

    mesh = road_mesh([east, south], flat)

    assert covers(layer(mesh, ASPHALT), 32, -2)
    paint = layer(mesh, PAINT).reshape(-1, 2)
    assert np.hypot(paint[:, 0] - 30, paint[:, 1]).min() >= 0.5 * 7.0 + 2 - 0.1


def test_a_cut_end_has_no_junction():
    mesh = road_mesh([road([(0, 0), (30, 0)])], flat)

    assert not covers(layer(mesh, ASPHALT), 31, 0)


def test_a_road_with_no_length_gives_no_triangles():
    assert len(road_mesh([road([(4, 4), (4, 4)])], flat)) == 0
    assert len(road_mesh([], flat)) == 0


def test_two_equal_points_in_a_road_are_no_problem():
    mesh = road_mesh([road([(0, 0), (15, 0), (15, 0), (30, 0)])], flat)

    assert np.isfinite(mesh["p"]).all()
    assert np.isclose(area(layer(mesh, ASPHALT)), 30 * 7.0, atol=0.01)
