"""Tests for the stationary vehicles of the city mesh (portable/vehicles.py)."""

import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "portable"))

from vehicles import parked_cars, vehicle_boxes, vehicle_parts  # noqa: E402

TERRAIN, MATTE, GLASS, PAINT = 5, 0, 3, 13


def scene(*parts):
    """Each part is (triangles (n, 3, 3) as x, y, z, kind)."""
    xyz = np.concatenate([np.array(t, dtype="f4").reshape(-1, 3, 3) for t, _ in parts])
    kind = np.concatenate([np.full(len(t), k) for t, k in parts])
    return xyz, kind


def flat(x0, z0, x1, z1, y):
    """Two triangles: a level rectangle."""
    return [
        [(x0, y, z0), (x1, y, z0), (x1, y, z1)],
        [(x0, y, z0), (x1, y, z1), (x0, y, z1)],
    ]


def car(x, z, y=2.0):
    """A car 1.8 m by 4.2 m on land at height y: paint, one pane of glass, one wheel."""
    return [
        (flat(x, z, x + 1.8, z + 4.2, y + 0.9), PAINT),
        (
            [
                [
                    (x + 0.2, y + 1.0, z + 1),
                    (x + 1.6, y + 1.0, z + 1),
                    (x + 0.9, y + 1.4, z + 2),
                ]
            ],
            GLASS,
        ),
        ([[(x, y, z + 0.5), (x, y + 0.6, z + 0.8), (x, y, z + 1.1)]], MATTE),
    ]


LAND = (flat(0, 0, 60, 40, 2.0), TERRAIN)


def test_the_paint_the_glass_and_the_wheels_of_a_car_are_vehicle_parts():
    xyz, kind = scene(LAND, *car(10, 10))

    assert vehicle_parts(xyz, kind).tolist() == [False, False, True, True, True, True]


def test_the_things_near_a_car_are_not_vehicle_parts():
    wall = ([[(9, 2, 12), (13, 2, 12), (13, 8, 12)]], MATTE)  # goes through the car
    post = ([[(16, 2, 10), (16, 3, 10), (16.2, 2, 10)]], MATTE)  # 4 m from the car
    window = ([[(10.2, 8, 11), (11.6, 8, 11), (11, 9, 11)]], GLASS)  # above the car

    xyz, kind = scene(*car(10, 10), wall, post, window)

    assert vehicle_parts(xyz, kind).tolist() == [
        True,
        True,
        True,
        True,
        False,
        False,
        False,
    ]


def test_each_group_of_paint_is_one_vehicle():
    xyz, kind = scene(*car(10, 10), *car(30, 10))
    lo, hi = vehicle_boxes(xyz, kind)
    assert len(lo) == 2
    assert sorted(lo[:, 0].round(1).tolist()) == [10.0, 30.0]
    assert np.allclose(hi - lo, [1.8, 0, 4.2], atol=1e-5)

    touching = scene(*car(10, 10), *car(11.5, 10))
    assert len(vehicle_boxes(*touching)[0]) == 1


def test_a_mesh_with_no_vehicles_has_no_vehicle_parts():
    xyz, kind = scene(LAND)

    assert not vehicle_parts(xyz, kind).any()
    assert len(vehicle_boxes(xyz, kind)[0]) == 0


# A two-way street 7 m wide from west to east along z = 0.
STREET = [{"a": 0, "b": 1, "oneway": False, "w": 7.0, "p": [[0, 0, 2], [60, 0, 2]]}]


def paint(x0, z0, x1, z1):
    return (flat(x0, z0, x1, z1, 2.9), PAINT)


def everywhere(points):
    return np.ones(len(points), dtype=bool)


def test_a_vehicle_beside_a_road_becomes_a_parked_car_along_the_road():
    north = paint(20, -7, 24.2, -5.2)  # the left side of the east-bound traffic
    south = paint(40, 5.2, 44.2, 7)

    cars = parked_cars(*scene(north, south), STREET, everywhere)

    assert np.allclose(
        cars, [[22.1, -6.1, np.pi / 2], [42.1, 6.1, -np.pi / 2]], atol=0.01
    )


def test_a_vehicle_on_the_road_gives_no_parked_car():
    assert len(parked_cars(*scene(paint(20, -1, 24.2, 0.8)), STREET, everywhere)) == 0


def test_a_long_group_of_vehicles_becomes_a_row_of_parked_cars():
    cars = parked_cars(*scene(paint(20, -7, 30.4, -5.2)), STREET, everywhere)

    assert len(cars) == 2
    assert np.allclose(cars[:, 1], -6.1) and np.isclose(cars[:, 0].mean(), 25.2)
    assert 4.5 < abs(cars[1, 0] - cars[0, 0]) < 6


def test_a_vehicle_in_a_building_or_on_water_gives_no_parked_car():
    def nowhere(points):
        return np.zeros(len(points), dtype=bool)

    assert len(parked_cars(*scene(paint(20, -7, 24.2, -5.2)), STREET, nowhere)) == 0


def test_two_groups_at_one_place_give_one_parked_car():
    near = scene(paint(20, -7, 22, -6.5), paint(23.2, -7, 24.2, -6.5))

    assert len(parked_cars(*near, STREET, everywhere)) == 1


def test_with_no_road_a_parked_car_lies_along_its_long_side():
    cars = parked_cars(*scene(paint(20, 50, 21.8, 54.2)), [], everywhere)

    assert np.allclose(cars, [[20.9, 52.1, 0]], atol=0.01)
