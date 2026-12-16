// Exercises the interactive driver and live traffic without a window or GPU.
#include "../src/motor_cruise.hpp"
#include <cassert>
#include <cstdio>

int main() {
    using motor::Foreshore;
    using motor::forward;
    using motor::Point;
    using motor::World;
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
        for (;;) {
            // Include long, short and irregular graphics frames.
            float dt = hz ? 1.f / hz : 1.f / (frames % 3 == 0 ? 15 : frames % 3 == 1 ? 120 : 30);
            if (!route.advance(world, dt))
                break;
            ++frames;
            elapsed += dt;
            assert(elapsed < 435 && route.station >= last);
            last = route.station;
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
        assert(!offRoad && !wrongDeck && passedNarrows);
        assert(route.station >= route.end() - 1 && p.speed == 0 && p.travel > 4830 && p.travel < 4880);
        assert(maxError < 2 && simd_distance(p.point(), Point{-1971.3f, 1163.3f}) < 6);
    }
}
