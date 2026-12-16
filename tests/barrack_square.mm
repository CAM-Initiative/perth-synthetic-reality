// From the repository root on macOS, with portable/drive.gz present:
// mkdir -p build
// export DEVELOPER_DIR=/Library/Developer/CommandLineTools
// clang++ -std=c++20 -O2 -fobjc-arc tests/barrack_square.mm -framework Foundation -framework AppKit -lz -o build/test_square
// ./build/test_square
#include "../src/motor_riverside.hpp"
#include "../src/motor_river_signs.hpp"
#include <cassert>
#include <cstdio>

// Check the finished triangles from the driver's perspective. The centre
// line used to extend through the pedestrian crossing towards the plaza.
static void checkTurn(const motor::World &world, const std::vector<float> &street) {
    using motor::Point;
    std::vector<float> signs;
    std::vector<F4> lights;
    motor::riversideSigns(signs, world, lights);
    Point origin{344, drive::center(344)}, west = motor::forward(drive::heading(344) * rad);
    auto local = [&](const float *v) {
        Point d = Point{v[0], v[2]} - origin;
        return Point{simd_dot(d, west), simd_dot(d, motor::left(west))};
    };
    auto global = [&](Point p) { return origin + p.x * west + p.y * motor::left(west); };
    // No upright kerb or unbroken barrier through the refuge.
    for (size_t i = 0; i < street.size(); i += 16) {
        auto p = local(&street[i]);
        if (p.x > 2.2f && p.x < 7.2f && p.y > -6 && p.y < -3.9f)
            assert(street[i + 1] <= drive::surface + .035f);
    }
    int divider = 0, near = 0, far = 0, guides = 0;
    Point prev{};
    for (size_t i = 0; i < signs.size(); i += 48) {
        auto v = signs.data() + i;
        if (v[3] != 31)
            continue;
        Point a = local(v), b = local(v + 16), c = local(v + 32);
        float start = std::min({a.x, b.x, c.x}), end = std::max({a.x, b.x, c.x});
        Point p = (a + b + c) / 3.f;
        if (p.y > -14 && p.y < 4)
            assert((start >= 7.22f || end <= 2.21f) && "Longitudinal paint in the pedestrian crossing");
        if (fabsf(p.y) < .1f && start < -25 && fabsf(end) < .3f)
            ++divider;
        if (p.y > -4 && p.y < 4) {
            near += fabsf(p.x - 2.12f) < .09f;
            far += fabsf(p.x - 7.3f) < .09f;
        }
        // Follow the short dashes around the bend. Each rectangle
        // contributes two triangles with the same long diagonal.
        if (start < 7.5f || end > 30 || p.y < -15 || p.y > .2f ||
            fabsf(simd_distance(b, c) - .64f) > .01f || fabsf(simd_distance(a, b) - .114f) > .01f)
            continue;
        Point centre = (a + c) * .5f;
        if (simd_distance(centre, prev) < .001f)
            continue;
        if (guides) {
            float spacing = simd_distance(centre, prev);
            assert(spacing > 1.4f && spacing < 1.8f);
            assert(centre.x >= prev.x && centre.y <= prev.y);
        } else
            assert(centre.x < 8.5f && fabsf(centre.y) < .1f);
        // Each dash must guide two driveable lanes. Test a sedan on
        // either side using the painted tangent, independent of the map.
        Point f = simd_normalize(global(c) - global(b));
        for (float d : {-1.52f, 1.52f}) {
            Point lane = global(centre) + d * motor::left(f);
            assert(world.canDrive(lane, f, false) && world.clearBody(lane, f));
            for (float along : {-2.45f, 2.45f})
                for (float across : {-1.02f, 1.02f}) {
                    Point corner = lane + along * f + across * motor::left(f);
                    assert(world.onRoad(corner.x, corner.y));
                }
        }
        prev = centre;
        ++guides;
    }
    assert(divider == 2 && near == 14 && far == 14);
    assert(guides == 19 && prev.x > 29 && prev.y < -14);
    printf("Barrack turn passed, %d dashes and two clear crossing edges.\n", guides);
}

int main() {
    using motor::Point;
    motor::World world;
    world.load();
    auto &car = world.player;

    // Try dropping a pin on each leg while looking against the one-way flow.
    auto pin = [&](Point p, Point direction) {
        assert(world.teleport(p.x, p.y, atan2f(-direction.x, direction.y)));
        assert(simd_distance(car.point(), p) < .5f);
        assert(simd_dot(motor::forward(car.yaw), simd_normalize(direction)) > .97f);
    };
    pin(Point{367.54f, -106.49f}, Point{-.4f, 1});
    pin(Point{301.57f, -41.42f}, Point{-1, -.4f});
    pin(Point{273.17f, -102.86f}, Point{.42f, -1});

    // Follow the same directed segments the map sees. Check the whole loop
    // including the short links at the two bends, regardless of storage order.
    Point p{375.77f, -126.46f}, exit{320.29f, -158.52f};
    std::vector<Point> path{p};
    float length = 0;
    while (simd_distance(p, exit) > .2f) {
        Point end{};
        int matches = 0;
        world.eachRoadSegment([&](float x, float z, float bx, float bz, float width) {
            if (fabsf(width - 7.4f) < .01f && simd_distance(p, Point{x, z}) < .2f) {
                end = Point{bx, bz};
                ++matches;
            }
        });
        assert(matches == 1);
        float span = simd_distance(p, end);
        length += span;
        assert(span > .2f && length < 310);
        Point f = (end - p) / span;
        int steps = int(ceilf(span));
        for (int i = 1; i <= steps; ++i) {
            Point q = p + (end - p) * (float(i) / steps);
            assert(world.onRoad(q.x, q.y, -3.55f));
            assert(world.canDrive(q, f, false) && world.clearBody(q, f));
            path.push_back(q);
        }
        p = end;
    }
    assert(fabsf(length - 308.63f) < .5f);

    // Extend the trajectory onto Barrack Street beyond the last turn.
    for (int i = 1; i <= 18; ++i)
        path.push_back(exit + (Point{326.9f, -175.6f} - exit) * (i / 18.f));

    // Check the raised kerb vertices at the entrance independently of
    // the collision map. A painted or mapped opening alone is insufficient.
    auto street = motor::riversideStreet(world);
    world.openJunctions(street);
    @autoreleasepool {
        checkTurn(world, street);
    }
    std::vector<Point> kerb;
    for (size_t i = 0; i < street.size(); i += 16) {
        auto v = street.data() + i;
        if (v[0] >= 362 && v[0] <= 409 && v[3] == 16 && v[1] > drive::surface + .07f)
            kerb.push_back(Point{v[0], v[2]});
    }
    assert(!kerb.empty());

    // Steer towards a point six metres ahead, using only player input.
    auto runLoop = [&](size_t target) {
        for (int tick = 0; tick < 60 * 100 && simd_distance(car.point(), path.back()) > 1; ++tick) {
            while (target + 1 < path.size() && simd_distance(car.point(), path[target]) < 6)
                ++target;
            Point delta = path[target] - car.point(), f = motor::forward(car.yaw);
            float curvature = -2 * simd_dot(delta, motor::left(f)) / simd_length_squared(delta);
            float steer = atanf(2.7f * curvature) * (1 + car.speed / 10) / .55f;
            world.step(1.f / 60, .0053f + .5f * (4 - car.speed), steer, false);
            assert(tick < 120 || car.speed > 3.5f);
            f = motor::forward(car.yaw);
            assert(world.clearBody(car.point(), f));
            for (float along : {-2.5f, 2.5f})
                for (float across : {-1.05f, 1.05f}) {
                    Point corner = car.point() + along * f + across * motor::left(f);
                    assert(world.onRoad(corner.x, corner.y));
                }
            if (car.x > 359)
                for (Point v : kerb) {
                    Point d = v - car.point();
                    assert(fabsf(simd_dot(d, f)) > 2.5f || fabsf(simd_dot(d, motor::left(f))) > 1.05f);
                }
        }
        assert(target + 1 == path.size() && simd_distance(car.point(), path.back()) <= 1);
        assert(car.travel > 330 && car.travel < 360);
        printf("Barrack Square passed, %.2f m of connected streets and %.2f m driven with %zu cars.\n",
               length, car.travel, world.traffic.size());
    };

    assert(world.teleport(400, drive::center(400) + 1.88f, drive::heading(400) * rad));
    world.traffic.clear();
    runLoop(0);

    // B starts in the dedicated pocket. Follow the left-turn arrow to the
    // apron rather than driving back to the main carriageway's centreline.
    size_t turn = 0;
    while (simd_distance(path.front(), path[turn + 1]) < 10.f)
        ++turn;
    path[turn] = Point{379.5f, drive::center(379.5f) + 5.5f * 1.073f};
    for (bool traffic : {false, true}) {
        world.approachJetty();
        assert(drive::lateral(car.x, car.z) > 5.f && motor::forward(car.yaw).x < -.9f);
        assert(!world.traffic.empty());
        if (!traffic)
            world.traffic.clear();
        runLoop(turn);
    }
}
