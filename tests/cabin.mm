// Exercise the seat pose and the actual cockpit triangles without a GPU.
#include "../src/motor_cruise.hpp"
#include "../src/motor_interior.hpp"
#include "../src/motor_ride.hpp"
#include <cassert>
#include <cstdio>

static void flatRoadAndBrakes(motor::World &world) {
    world.startRiverside();
    auto &car = world.player;
    motor::CabinPose cabin;
    cabin.update(world, 0, false);
    for (int i = 0; i < 240; ++i) {
        car.x -= .19f;
        car.z = drive::center(car.x) + 1.88f;
        cabin.update(world, 1.f / 60, false);
        assert(cabin.height == drive::surface && cabin.pitch == 0 && cabin.dive == 0);
    }

    // At the same elapsed time the brake response should be independent of
    // the display rate. A single brake frame must not snap the horizon down.
    float reference = 0;
    for (int hz : {30, 60, 120}) {
        cabin.update(world, 0, false);
        for (int i = 0; i < hz / 2; ++i) {
            float previous = cabin.dive;
            cabin.update(world, 1.f / hz, true);
            assert(cabin.dive > previous && cabin.dive - previous < .025f);
        }
        assert(cabin.dive > .04f && cabin.dive < .15f);
        if (reference)
            assert(fabsf(cabin.dive - reference) < .0001f);
        reference = cabin.dive;
        car.speed = 0;
        for (int i = 0; i < hz; ++i)
            cabin.update(world, 1.f / hz, true);
        assert(cabin.dive < .001f);
        car.speed = 12.5f;
    }

    // A teleport onto the Narrows must immediately pick up the deck slope,
    // with the opposite pitch when heading back down the same carriageway.
    car = {-760, 245, 180 * rad, 10};
    car.onDeck = true;
    cabin.update(world, 0, false);
    float uphill = cabin.pitch;
    assert(uphill > .02f && cabin.height > 5 && cabin.dive == 0);
    car.yaw = 0;
    cabin.update(world, 0, false);
    assert(fabsf(cabin.pitch + uphill) < .0001f);
}

static void cruiseMotion(motor::World &world) {
    motor::Foreshore route;
    route.start(world);
    motor::CabinPose cabin;
    cabin.update(world, 0, false);
    const auto &p = world.player;
    constexpr float dt = 1.f / 60;
    int frames = 0;
    float peak = 0, previous = cabin.pitch / rad;
    double squared = 0;
    while (route.advance(world, dt)) {
        cabin.update(world, dt, route.pedal * p.speed < -.1f);
        ++frames;
        assert(frames < 435 * 60);
        assert(fabsf(cabin.height - world.carHeight(p, p.x, p.z)) < .1f);
        float pitch = cabin.pitch / rad - cabin.dive;
        float change = fabsf(pitch - previous);
        previous = pitch;
        peak = std::max(peak, change);
        squared += change * change;
    }
    assert(p.travel > 4830 && frames > 0 && route.station >= route.end() - 1);
    double rms = sqrt(squared / frames);
    printf("Cabin on %.1f m cruise at 60 Hz, pitch change per frame %.4f deg RMS, %.4f deg peak\n",
           p.travel, rms, peak);
    // Roughly two pixels of vertical motion at 1080p and an 87 degree lens.
    assert(rms < .015 && peak < .12f);
}

static void cabinMesh() {
    auto mesh = motor::interior();
    assert(!mesh.empty() && mesh.size() % 48 == 0);
    auto xyz = [](const float *v) -> V { return {v[0], v[1], v[2]}; };
    const V glass[] = {motor::rearGlass, motor::wingGlass(-1), motor::wingGlass(1)};
    float uvArea[3] = {};
    float wheelRadius = 0;
    for (size_t i = 0; i < mesh.size(); i += 48) {
        auto *a = mesh.data() + i, *b = a + 16, *c = b + 16;
        for (auto *p : {a, b, c}) {
            for (int j = 0; j < 16; ++j)
                assert(std::isfinite(p[j]));
            if (p[3] == 21) {
                assert(p[11] == 1); // rim vertices must rotate with the hub
                wheelRadius = std::max(wheelRadius, hypotf(p[0] - .308f, p[1] - 1.f));
            }
            assert(fabsf(simd_length(xyz(p + 4)) - 1) < .001f && p[10] == -50);
        }
        assert(simd_length_squared(simd_cross(xyz(b) - xyz(a), xyz(c) - xyz(a))) >= 1.e-16f);
        if (a[3] != 22)
            continue;
        int id = int(a[7]);
        assert(id >= 0 && id < 3);
        for (auto *p : {a, b, c}) {
            assert(p[3] == 22 && p[7] == id && p[11] == 0);
            assert(p[8] >= -.001f && p[8] <= 1.001f && p[9] >= -.001f && p[9] <= 1.001f);
            V delta = xyz(p) - glass[id];
            // The shader reverses the camera feed once. UVs must increase
            // to the right and down on the glass as seen from the seat.
            assert(simd_length(delta) < .17f);
            assert(delta.x * (p[8] - .5f) >= -1.e-6f && delta.y * (p[9] - .5f) <= 1.e-6f);
        }
        uvArea[id] += .5f * fabsf((b[8] - a[8]) * (c[9] - a[9]) - (b[9] - a[9]) * (c[8] - a[8]));
    }
    assert(2 * wheelRadius > .369f && 2 * wheelRadius < .374f);
    for (float area : uvArea)
        assert(area > .9f && area <= 1.001f);

    // From the right-hand seat, the first surface on each ray should be
    // the expected trim or mirror. Open sightlines must reach the street.
    constexpr V eye{.308f, 1.27f, .18f};
    auto firstHit = [&](V ray) {
        float nearest = 1.e6f;
        const float *hit = nullptr;
        for (size_t i = 0; i < mesh.size(); i += 48) {
            const float *p = mesh.data() + i;
            V a = xyz(p), u = xyz(p + 16) - a, v = xyz(p + 32) - a;
            V h = simd_cross(ray, v), r = eye - a, k = simd_cross(r, u);
            float det = simd_dot(h, u);
            if (fabsf(det) < 1.e-9f)
                continue;
            float s = simd_dot(r, h) / det, t = simd_dot(ray, k) / det;
            if (s < -.00001f || t < -.00001f || s + t > 1.00001f)
                continue;
            float distance = simd_dot(v, k) / det;
            if (distance > 0 && distance < nearest) {
                nearest = distance;
                hit = p;
            }
        }
        return hit;
    };
    for (int id = 0; id < 3; ++id) {
        auto *p = firstHit(glass[id] - eye);
        assert(p && p[3] == 22 && p[7] == id);
    }
    for (V ray : {V{0, 0, -1}, V{-1, 0, 0}, V{1, 0, 0}})
        assert(!firstHit(ray));
    assert(firstHit(V{0, 1, -1}) && firstHit(V{1, 1, 0})); // header and right roof
    assert(firstHit(V{-1, -.16f, .46f}));                  // passenger seat
    printf("Cabin mesh %zu triangles, three mirror feeds with valid UVs\n", mesh.size() / 48);
}

int main() {
    @autoreleasepool {
        motor::World world;
        world.load();
        cabinMesh();
        flatRoadAndBrakes(world);
        cruiseMotion(world);
    }
}
