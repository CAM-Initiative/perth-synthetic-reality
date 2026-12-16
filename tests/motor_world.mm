// From the repo root on macOS:
// clang++ -std=c++20 -O2 -fobjc-arc tests/motor_world.mm -framework Foundation -lz -o build/test_world &&
// build/test_world
#include "../src/motor_world.hpp"
#include <cassert>
#include <cstdio>

// Independently project both vehicles onto their longitudinal and lateral
// axes. At least one axis must separate the two body rectangles.
static void checkSeparation(const motor::World &world) {
    const auto &p = world.player;
    for (const auto &c : world.traffic) {
        auto delta = c.point() - p.point();
        if (simd_length_squared(delta) > 30)
            continue;
        auto a = motor::forward(c.yaw), b = motor::forward(p.yaw);
        bool separate = false;
        for (auto n : {a, b, motor::left(a), motor::left(b)}) {
            auto extent = [&](motor::Point f) {
                return 2.45f * fabsf(simd_dot(n, f)) + 1.03f * fabsf(simd_dot(n, motor::left(f)));
            };
            if (fabsf(simd_dot(delta, n)) >= extent(a) + extent(b))
                separate = true;
        }
        assert(separate);
    }
}

int main() {
    motor::World world;
    world.load();
    // Snap to the open lane past the west wall on Howard Street and
    // ensure the full sedan, including the rear corners, fits at each point.
    const motor::Point from{201.77f, -456.76f}, to{187.88f, -423.f};
    const auto south = simd_normalize(to - from);
    for (int i = 0; i <= 100; ++i) {
        motor::Point p = from + (to - from) * (i * .01f);
        motor::Car candidate;
        assert(world.roadSpot(p.x, p.y, atan2f(south.x, -south.y), candidate));
        auto facing = motor::forward(candidate.yaw);
        assert(simd_dot(south, facing) > .96f);
        assert(simd_distance(candidate.point(), p) < .85f);
        assert(world.clearBody(candidate.point(), facing));
        assert(world.canDrive(candidate.point(), facing, false));
    }
    assert(!world.onRoad(197.84f, -454.19f)); // Chancery House window
    auto &car = world.player;
    auto spawn = car.point();
    assert(!world.blocked(car.x, car.z));
    assert(world.blocked(0, 500)); // Swan River
    assert(world.blocked(-2500, -200));
    assert(world.height(car.x, car.z) == drive::surface);
    assert(motor::forward(car.yaw).x < -.9f);
    assert(drive::lateral(car.x, car.z) > 1);
    assert(world.traffic.size() == 160);
    assert(world.kerbside.size() > 200);
    assert(motor::riversideKerb(800) == 3.95f);
    assert(motor::riversideKerb(445) > 7.7f);
    assert(motor::riversideKerb(364) == 3.95f);
    for (float x : {381.f, 393.f, 407.f}) {
        assert(fabsf(motor::riversideKerb(x) - 7.1f) < .01f);
        assert(world.onRoad(x, drive::center(x) + 5.5f * 1.073f, -1.f));
    }
    int riverBays = 0;
    for (const auto &c : world.kerbside) {
        assert(world.carHeight(c, c.x, c.z) == world.roadHeight(c.x, c.z, false));
        if (world.riverside(c.x, c.z)) {
            ++riverBays;
            assert(drive::lateral(c.x, c.z) > 4.95f);
            assert(world.carHeight(c, c.x, c.z) == drive::surface);
        }
        auto f = motor::forward(c.yaw);
        assert(!world.canDrive(c.point(), f, false));
        for (float a : {-2.475f, 2.475f})
            for (float b : {-.95f, .95f}) {
                auto q = c.point() + a * f + b * motor::left(f);
                assert(world.onRoad(q.x, q.y));
            }
        motor::Car next;
        assert(world.roadSpot(c.x, c.z, c.yaw, next));
        assert(simd_distance(next.point(), c.point()) < 9);
        assert(world.clearBody(next.point(), motor::forward(next.yaw)));
    }
    assert(riverBays == 5);
    assert(world.parked.size() > 500 && world.parked.size() < 1712);
    if (auto data = gzopen("geo/street-cover.gz", "rb")) {
        std::vector<uint8_t> cover(8192 * 8192);
        assert(gzread(data, cover.data(), unsigned(cover.size())) == int(cover.size()));
        gzclose(data);
        world.filterParking(cover.data());
        assert(world.parked.size() > 500);
        for (const auto &p : world.parked) {
            int x = int((p.x + 2400.f) * 8192 / 4800), z = int((p.z + 2600.f) * 8192 / 4800);
            assert(cover[z * 8192 + x] == 4 || cover[z * 8192 + x] == 8);
        }
    }
    for (const auto &p : world.parked) {
        auto f = motor::forward(p.yaw);
        assert(p.stationary && world.clearBody(p.point(), f));
        for (float t : {-2.2f, 0.f, 2.2f}) {
            auto q = p.point() + f * t;
            assert(!world.onRoad(q.x, q.y, 2.9f));
        }
    }

    // Traverse the same centrelines that draw the full map. Every midpoint
    // must snap within ten metres and leave room for the complete car.
    int spans = 0;
    double metres = 0;
    float farthest = 0;
    world.eachRoadSegment([&](float x, float z, float bx, float bz, float width) {
        float cx = (x + bx) * .5f, cz = (z + bz) * .5f;
        assert(world.onRoad(cx, cz) && width >= 3.5f);
        motor::Car candidate;
        assert(world.roadSpot(cx, cz, 0, candidate));
        auto f = motor::forward(candidate.yaw);
        assert(world.canDrive(candidate.point(), f, candidate.onDeck));
        assert(world.clearBody(candidate.point(), f));
        farthest = std::max(farthest, hypotf(candidate.x - cx, candidate.z - cz));
        metres += hypotf(bx - x, bz - z);
        ++spans;
    });
    assert(spans > 19500 && metres > 182000 && farthest <= 10.01f);
    printf("%d map segments, %.1f km. Worst midpoint snap %.2fm, %zu clear parked cars.\n", spans,
           metres / 1000, farthest, world.parked.size());
    assert(!world.onRoad(0, 500) && !world.onRoad(-2500, -200));
    assert(!world.teleport(0, 500, 0));
    assert(world.teleport(-778, 362, 0));
    assert(car.onDeck && world.carHeight(car, car.x, car.z) > 8);
    assert(world.teleport(-765, 250, 0));
    assert(!car.onDeck);
    // The coarse-only checkout has no native terrain beneath the upper deck.
    if ([[NSFileManager defaultManager] fileExistsAtPath:@"data/geo.bin"])
        assert(world.carHeight(car, car.x, car.z) < 2.2f && world.height(car.x, car.z) > 6.f);
    world.reset();
    int near = 0, distant = 0;
    bool rightLane = false;
    for (const auto &other : world.traffic) {
        assert(other.edge >= 0 && other.speed > 0);
        near += simd_distance(other.point(), spawn) < 100;
        distant += simd_distance(other.point(), spawn) > 1000;
        float side = drive::lateral(other.x, other.z);
        if (other.x < 800 && other.x > 550 && side < 0 && side > -3.5f && motor::forward(other.yaw).x < 0)
            rightLane = true;
        for (const auto &c : world.traffic)
            if (&other != &c)
                assert(simd_distance(c.point(), other.point()) >= 33);
    }
    assert(near > 2 && near <= 8 && distant > 80 && rightLane);
    // A car behind us waits and pulls out to pass the stopped player.
    bool waited = false, passed = false;
    for (int i = 0; i < 12 * 60; i++) {
        world.step(1.f / 60, 0, 0, false);
        checkSeparation(world);
        for (const auto &other : world.traffic) {
            float d = simd_distance(other.point(), spawn);
            assert(d > 2.f);
            assert(world.onRoad(other.x, other.z));
            assert(world.clearBody(other.point(), motor::forward(other.yaw)));
            if (d < 10 && other.wait > 2.5f)
                waited = true;
            if (waited && d < 5 && fabsf(other.shift) > 2)
                passed = true;
        }
    }
    assert(waited && passed);
    assert(simd_distance(spawn, car.point()) == 0);

    world.reset();
    world.step(1, 1, 0, false);
    assert(car.speed > 9 && car.speed < 11 && car.travel > 4 && car.travel < 6);
    assert(car.gear == 1 && car.rpm > 2000 && car.rpm < 3500);
    assert(car.x < spawn.x - 4 && car.z < spawn.y);
    float yaw = car.yaw;
    world.step(.25f, 0, 1, true);
    assert(car.wheel > .35f);
    assert(car.steer > .99f && car.yaw > yaw && car.speed < 9 && car.lateral < 0);
    world.reset();
    world.step(1, -1, 0, false);
    assert(car.speed < 0 && car.travel < 0 && car.x > spawn.x);
    world.step(1, 0, 0, true);
    assert(fabsf(car.speed) < .001f);

    // Catch the car ahead and bounce from its rear bumper.
    world.reset();
    car.speed = 40;
    bool bounced = false;
    for (int i = 0; i < 120; i++) {
        world.step(1.f / 60, 0, 0, false);
        checkSeparation(world);
        if (car.speed < 0) {
            bounced = true;
            break;
        }
    }
    assert(bounced && car.travel > 10);

    // A tangential hit should slide. A perpendicular hit must bounce at the
    // edge of the carriageway before entering the park and river.
    world.reset();
    world.traffic.clear();
    car.yaw -= 90 * rad;
    car.speed = 30;
    world.step(.09f, 0, 0, false);
    assert(car.speed < 0 && car.z > spawn.y && !world.blocked(car.x, car.z));
    for (int i = 0; i < 180; i++) {
        world.step(1.f / 60, 1, 0, false);
        assert(world.onRoad(car.x, car.z, .35f));
    }

    world.reset();
    assert(!world.teleport(-5600, -5200, 0));
    assert(simd_distance(spawn, car.point()) == 0);
    assert(world.teleport(180, -417, 0)); // Esplanade
    assert(simd_distance(car.point(), motor::Point{180, -417}) < 50);
    assert(car.speed == 0 && car.travel == 0 && !world.blocked(car.x, car.z));
    assert(world.teleport(800, drive::center(800), 90 * rad));
    assert(motor::forward(car.yaw).x < -.9f); // one-way, despite heading east
    assert(world.teleport(-2300, -260, 0));   // sparse edge of the playable area
    for (const auto &other : world.traffic)
        assert(other.edge >= 0);

    auto street = drive::street();
    size_t before = street.size();
    world.openJunctions(street);
    assert(street.size() < before && street.size() % 96 == 0);

    auto mesh = world.roadMesh();
    assert(mesh.size() % 48 == 0 && mesh.size() > 400000 * 16);
    int counts[24] = {};
    bool twoLanes = false, threeLanes = false, kerbSpace = false;
    for (size_t i = 0; i < mesh.size(); i += 16) {
        const float *v = mesh.data() + i;
        int mat = int(v[3]);
        assert(mat == 12 || mat == 16 || mat == 17 || mat == 23);
        counts[mat]++;
        // Lane pitch is negative for odd lane counts, which puts the
        // middle tyre tracks astride the centre of the road.
        assert(v[5] >= 0 && v[7] >= 1.75f && fabsf(v[15]) >= 3 && fabsf(v[15]) <= 5);
        if (mat == 17) {
            twoLanes |= v[7] == 3.5f && v[15] == 3.5f;
            threeLanes |= v[7] == 5.25f && v[15] == -3.5f;
            kerbSpace |= fabsf(v[7] - 6.3f) < .001f && v[15] == 3.5f;
        }
        if (world.riverside(v[0], v[2]))
            assert(v[1] < drive::surface);
        // No footway should span a side street or a junction. Allow a small
        // overlap for bevelled kerb faces on the inner edge of tight bends.
        if (i % 48 == 0 && (mat == 16 || mat == 23)) {
            float x = (v[0] + v[16] + v[32]) / 3, z = (v[2] + v[18] + v[34]) / 3;
            assert(!world.onRoad(x, z, mat == 23 ? 0.f : -.3f));
        }
    }
    assert(counts[12] && counts[16] && counts[17] && counts[23] > 100000);
    assert(twoLanes && threeLanes && kerbSpace);
    printf("Passed drive physics, collision, traffic, teleport and %zu road triangles.\n", mesh.size() / 48);
}
