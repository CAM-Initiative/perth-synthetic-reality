#pragma once
#include "motor_world.hpp"

namespace motor {
// City of Perth tree IDs and stem locations (geo/perth-trees.json.gz).
// Heights are missing in the survey. Estimate crown size and lift from the
// westbound drive at 01:58–02:04. 13825 is A. columnaris, the compact,
// dense tree beside the tower. The others are A. heterophylla.
struct QuayPine {
    unsigned id;
    float x, z, height, radius, lift;
};
inline constexpr QuayPine quayGrove[] = {
    {13555, 398.65f, -137.12f, 22, 4.2f, 5},    {13560, 371.78f, -144.34f, 20, 3.6f, 5.4f},
    {13561, 376.14f, -144.78f, 24, 3.9f, 5},    {13821, 355.84f, -108.48f, 22, 4.7f, 3.8f},
    {13822, 351.33f, -92.24f, 19, 3.9f, 5},     {13823, 339.29f, -99.94f, 25, 4.4f, 4.8f},
    {13824, 335.16f, -106.31f, 28, 4.6f, 3.4f}, {13825, 337.65f, -113.05f, 14, 2.9f, 1.5f},
    {13839, 335.03f, -65, 20, 4.1f, 4.1f},      {13841, 313.58f, -59.83f, 19, 4, 3.7f}};
inline constexpr const QuayPine *quayPine(unsigned id) {
    for (const auto &p : quayGrove)
        if (p.id == id)
            return &p;
    return nullptr;
}

template <class Grove>
inline void grovePines(std::vector<float> &mesh, const World &world, const Grove &grove) {
    const V up{0, 1, 0}, bark{.33f, .28f, .233f};
    auto triangle = [&](V a, V b, V c, V n, V tint, float lace = 0.f) {
        for (V p : {a, b, c})
            mesh.insert(mesh.end(), {p.x, p.y, p.z, lace ? 6.f : 0.f, n.x, n.y, n.z, lace, 0, 0, 0, 0, tint.x,
                                     tint.y, tint.z, 0});
    };
    auto ray = [](float a) -> V { return {cos(a), 0, sin(a)}; };
    for (auto &p : grove) {
        bool compact = p.id == 13825;
        uint32_t seed = p.id * 2654435761u;
        auto random = [&]() {
            seed = seed * 1664525u + 1013904223u;
            return float(seed >> 8) / 16777216.f;
        };
        V origin{p.x, world.height(p.x, p.z), p.z};
        float direction = 6.283f * random();
        V lean = ray(direction) * (.21f + .56f * random());
        auto axis = [&](float y) { return origin + up * y + lean * (y / p.height); };
        auto radius = [&](float y) {
            return .012f * p.height * (1.f - .964f * y / p.height + .32f * smooth(1.f - y / .9f));
        };
        // Root flare and straight, tapering shaft in the gaps between the whorls.
        float low = -.28f;
        for (float high : {.94f, .45f * p.height, .81f * p.height, p.height}) {
            for (int k = 0; k < 9; k++) {
                V a = ray(k * 40.f * rad), b = ray((k + 1) * 40.f * rad);
                V l = axis(low) + a * radius(low), r = axis(low) + b * radius(low);
                V u = axis(high) + a * radius(high), v = axis(high) + b * radius(high);
                V n = simd_normalize(a + b);
                V tint = bark * (.81f + .28f * random());
                triangle(l, r, u, n, tint);
                triangle(r, v, u, n, tint);
            }
            low = high;
        }

        // Each whorl is a small set of radial boughs. Keep the lower
        // storeys open, with occasional bare branches and upturned tips.
        int levels = compact ? 17 : int((p.height - p.lift) / 1.14f);
        V foliage = compact ? V{.27f, .356f, .17f} : V{.233f, .314f, .218f};
        if (p.id == 13821)
            foliage = V{.354f, .381f, .211f};
        float phase = 6.283f * random();
        for (int i = 0; i <= levels; i++) {
            float t = float(i) / levels;
            float y = p.lift + (p.height - p.lift - .32f) * t;
            float spread = p.radius * (1.f - .93f * (compact ? t : t * t));
            int branches = 5 + int(2.8f * random());
            phase += .37f + .38f * random();
            for (int k = 0; k < branches; k++) {
                if (!compact && random() < .18f * (1.f - t))
                    continue;
                V f = ray(phase + 6.283f * k / branches + .26f * random()), side{-f.z, 0, f.x};
                V root = axis(y + .15f * (random() - .5f));
                float length = spread * (.72f + .37f * random());
                float rise = (.22f * t - .035f + .14f * (random() - .5f)) * length;
                auto bough = [&](float s) {
                    return root + f * (s * length) + up * (rise * s - .38f * length * s * (1.f - s));
                };
                V w = side * (.011f + .012f * length);
                V elbow = bough(.49f), end = bough(1.f);
                triangle(root - w, root + w, elbow, up, bark * .78f);
                triangle(root - w, elbow, root + w + up * simd_length(w), side, bark * .70f);
                triangle(elbow - .57f * w, elbow + .57f * w, end, up, bark);
                if (!compact && t < .53f && random() < .071f)
                    continue;

                // Overlapping fans, some tilted almost vertical to read
                // edge-on from the lane. The foliage shader opens gaps.
                V tint = foliage * (.82f + .34f * random() + .14f * t);
                int pairs = 3 + int(.78f * length);
                float fullness = std::min(1.f, length * .63f) * (compact ? 1.14f : 1.f);
                for (int j = 0; j < pairs; j++) {
                    float s = (j + .6f) / pairs;
                    V a = bough(s - .52f / pairs), b = bough(s + .68f / pairs);
                    V heart = bough(s) + up * (.34f * fullness);
                    triangle(a, b, heart, simd_normalize(side + up * .53f), tint * .76f, .99f);
                    for (float sign : {-1.f, 1.f}) {
                        float reach = (.37f + .43f * random()) * (1.f - .48f * s) * fullness;
                        V offset = side * sign * reach + up * ((random() - .35f) * .81f * fullness);
                        V tip = b + offset;
                        V n = simd_normalize(side * sign + up * .93f + f * s);
                        triangle(a, heart, tip, n, tint * .86f, .66f);
                        triangle(heart, b, tip, n, tint * (.91f + .27f * random()), .66f);
                    }
                }
            }
        }
    }
}
inline void quayPines(std::vector<float> &mesh, const World &world) { grovePines(mesh, world, quayGrove); }
} // namespace motor
