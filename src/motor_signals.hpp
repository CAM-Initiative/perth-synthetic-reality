#pragma once

#include "drive.hpp"

namespace motor {
// Signed phases describe the two approaches to a junction. A positive
// value favours the cruise direction. Zero gives both approaches red.
struct Signals {
    using P = simd_float2;
    struct Stop {
        P centre, direction;
        float halfWidth;
        int group;
    };
    // The centres and widths match the transverse paint at the three
    // turns. Lateral tests keep adjacent roads and turning exits clear.
    inline static const Stop lines[] = {
        {{344.f, drive::center(344.f)}, simd_normalize(P{-1, -.3736f}), 3.895f, 1},
        {{377.99f, -310.06f}, simd_normalize(P{.353f, -.936f}), 5.19f, 2},
        {{101.69f, -424.61f}, simd_normalize(P{-.996f, -.099f}), 3.28f, 3},
        // Opposing southbound, eastbound and northbound entries.
        {{333.36f, -172.93f}, simd_normalize(P{-.348f, .937f}), 3.5f, -1},
        {{378.17f, -339.72f}, simd_normalize(P{.925f, .38f}), 3.5f, -2},
        {{74.31f, -413.77f}, simd_normalize(P{.26f, -.966f}), 3.5f, -3},
    };

    // Illustrative timing, in seconds. Give each change three seconds
    // of amber and a second of all-red before releasing the other side.
    static float phase(double t) {
        double s = fmod(t, 48.);
        if (s < 26) return 1;
        if (s < 29) return 2;
        if (s < 30) return 0;
        if (s < 44) return -1;
        if (s < 47) return -2;
        return 0;
    }
    double elapsed = 0;
    F4 heads() const { return {phase(elapsed + 14), phase(elapsed + 3), phase(elapsed + 17), 0}; }

    // Distance left to brake, measured at the centre of the car. Leave
    // the front bumper a metre behind the paint. A driver committed to
    // the junction can finish the turn as the light changes.
    static float gap(F4 lights, P pos, P heading, float speed) {
        float nearest = 1e6f;
        for (const auto &bar : lines) {
            P delta = bar.centre - pos;
            if (simd_length_squared(delta) > 90 * 90 || simd_dot(heading, bar.direction) < .89f)
                continue;
            float lamp = lights[std::abs(bar.group) - 1] * (bar.group < 0 ? -1 : 1);
            if (lamp == 1)
                continue;
            float distance = simd_dot(delta, bar.direction);
            if (distance < 0 || fabsf(simd_dot(delta, P{bar.direction.y, -bar.direction.x})) > bar.halfWidth + .6f)
                continue;
            if (lamp == 2 && distance < speed * 2.f && distance - 3.6f < speed * speed / 8.f)
                continue;
            nearest = std::min(nearest, std::max(0.f, distance - 3.6f));
        }
        return nearest;
    }
    static float limit(float gap) {
        // Reserve a little speed-dependent room for pedal response.
        return gap < .18f ? 0 : sqrtf(4.6f * gap + 3.24f) - 1.8f;
    }
};
} // namespace motor
