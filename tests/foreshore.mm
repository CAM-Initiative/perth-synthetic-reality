// Exercises the interactive driver and live traffic without a window or GPU.
#include "../src/motor_cruise.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using motor::Foreshore;
    using motor::forward;
    using motor::Point;
    using motor::World;
    // Verify both approaches for every timed signal. The CPU sends the
    // same signed phase to Metal as the one consumed by the drivers.
    using motor::Signals;
    for (auto &bar : Signals::lines) {
        assert(fabsf(simd_length(bar.direction) - 1) < 1e-5f);
        Point car = bar.centre - bar.direction * 30.f;
        F4 lights{};
        auto gap = [&] { return Signals::gap(lights, car, bar.direction, 10); };
        assert(gap() > 26 && gap() < 27);
        int sign = bar.group > 0 ? 1 : -1;
        lights[abs(bar.group) - 1] = sign;
        assert(gap() > 90);
        lights[abs(bar.group) - 1] = -sign;
        assert(gap() < 27);
        lights[abs(bar.group) - 1] = 2 * sign;
        assert(gap() < 27);
        car = bar.centre - bar.direction * 6.f;
        assert(gap() > 90); // committed on amber
        car = bar.centre + bar.direction * 5.f;
        lights = {};
        assert(gap() > 90); // already through
    }
    assert(Signals::phase(25.9) == 1 && Signals::phase(26) == 2 && Signals::phase(29) == 0);
    assert(Signals::phase(30) == -1 && Signals::phase(44) == -2 && Signals::phase(47) == 0);
    assert(Signals::phase(48) == 1);
    World world;
    world.load();
    Foreshore route;
    for (int hz : {60, 72, 0}) {
        route.start(world);
        assert(route.station == 0 && route.end() == 4869 && world.traffic.size() == 160);
        auto &p = world.player;
        assert(simd_distance(p.point(), Point{1739, 386}) < 2);
        float elapsed = 0, maxError = 0, slowest = 100, last = 0;
        int frames = 0, offRoad = 0, wrongDeck = 0;
        bool passedNarrows = false;
        bool waited = false;
        int crossed = 0;
        for (;;) {
            // Include long, short and irregular graphics frames.
            float dt = hz ? 1.f / hz : 1.f / (frames % 3 == 0 ? 15 : frames % 3 == 1 ? 120 : 30);
            if (!route.advance(world, dt))
                break;
            ++frames;
            elapsed += dt;
            assert(elapsed < 435 && route.station >= last);
            last = route.station;
            if (crossed < 3) {
                auto &bar = Signals::lines[crossed];
                float d = simd_dot(bar.centre - p.point(), bar.direction);
                if (simd_distance_squared(bar.centre, p.point()) < 20 * 20) {
                    if (crossed == 0 && world.signals.heads().x <= 0 && p.speed < .01f) {
                        assert(d > 2.6f && d < 5);
                        waited = true;
                    }
                    if (d <= 2.45f) {
                        assert(world.signals.heads()[crossed] == 1);
                        ++crossed;
                    }
                }
            }
            maxError = std::max(maxError, simd_distance(p.point(), route.line[route.station]));
            if (route.station < route.end() - 7)
                slowest = std::min(slowest, p.speed);
            Point f = forward(p.yaw);
            assert(world.clearBody(p.point(), f) && world.canDrive(p.point(), f, false));
            if (p.x >= 350 && p.x < 920 && route.station < 1550) {
                float d = drive::lateral(p.x, p.z);
                if (d > motor::riversideKerb(p.x) - 1 || d < -2.95f)
                    offRoad++;
            }
            if (route.station >= 3235 && route.station <= 3280) {
                passedNarrows = true;
                if (p.onDeck || p.z < 248 || p.z > 254 || world.carHeight(p, p.x, p.z) > 3)
                    ++wrongDeck;
            }
        }
        printf("Foreshore %d Hz, %.1f m in %.2f s, peak error %.2f m, low speed %.2f m/s, kerb %d, deck %d\n",
               hz, p.travel, elapsed, maxError, slowest, offRoad, wrongDeck);
        fflush(stdout);
        assert(!offRoad && !wrongDeck && passedNarrows && waited && crossed == 3);
        assert(route.station >= route.end() - 1 && p.speed == 0 && p.travel > 4830 && p.travel < 4880);
        assert(maxError < 2 && simd_distance(p.point(), Point{-1971.3f, 1163.3f}) < 6);
    }
}
