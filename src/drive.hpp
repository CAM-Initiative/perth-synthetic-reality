#pragma once
#include "camera.hpp"
#include "motor_furniture.hpp"

namespace drive {
// Smoothed survey of the westbound carriageway on Riverside Drive. X decreases
// going west. Round off the joins with integrated linear slope transitions.
inline float center(float x) {
    float z = 30.739f + (x - 782.933f) * .4336f;
    auto bend = [&](float at, float change, float width) {
        float d = at - x;
        if (d > width)
            z -= change * d;
        else if (d > -width)
            z -= change * (width + d) * (width + d) / (4 * width);
    };
    bend(782.933f, .4061f - .4336f, 30);
    bend(670.752f, .375f - .4061f, 28);
    bend(508.297f, .4049f - .375f, 19);
    bend(469.514f, .3736f - .4049f, 19);
    return z;
}
inline float heading(float x) { return -90.f + atanf((center(x + 1) - center(x - 1)) * .5f) / rad; }
inline float position(float t) { return 851.f - .931f * (11.f * t + .025f * t * t); }
inline Camera camera(float t) {
    float x = position(t);
    float glance = smooth((t - 1) / 4) * smooth((10 - t) / 5);
    float bob = .009f * sin(6.1f * t) + .004f * sin(13.7f * t) + .002f * sin(42.f * t);
    return {{x, 3.71f + bob, center(x) + 1.50f + .075f * sin(.82f * t)},
            heading(x - 6) - 3.25f * glance + .45f * sin(.57f * t) + 2.75f * smooth((t - 23) / 16),
            1.4f + 2.35f * smooth((t - 23) / 16) + .065f * sin(3.33f * t) + bob * 2,
            .16f * sin(2.24f * t),
            88.f};
}
} // namespace drive

#include "drive_cars.hpp"
namespace drive {
constexpr float surface = 2.46f;
// The first body is reserved for the camera car. Other drivers draw from
// the same coachwork templates, including the same glass and wheel rigs.
struct Finish {
    V paint;
    int model;
};
constexpr Finish fleet[] = {
    {{.58f, .10f, .055f}, 0}, // camera car
    {{.20f, .31f, .43f}, 1},  {{.85f, .85f, .82f}, 0}, {{.20f, .21f, .23f}, 2},
    {{.52f, .54f, .57f}, 1},  {{.14f, .29f, .27f}, 0}, {{.81f, .78f, .70f}, 2},
    {{.24f, .24f, .26f}, 0},  {{.91f, .91f, .89f}, 1}, {{.53f, .135f, .11f}, 2},
    {{.10f, .18f, .27f}, 0},  {{.63f, .67f, .71f}, 0},
};
inline size_t trafficFinish(size_t index) {
    return 1 + index % (std::size(fleet) - 1);
}
struct Vehicle {
    float pass, offset;
    V color;
    int model;
};
// Positive offset is left of the westbound axis. First vehicle leads us.
constexpr Vehicle cars[] = {{0, 1.75f, {.28f, .32f, .36f}, 1},       {9.5f, -1.75f, {.76f, .05f, .045f}, 0},
                            {29, -1.75f, {.8f, .82f, .84f}, 1},      {5.9f, -8.15f, {.9f, .89f, .83f}, 1},
                            {15.2f, -8.15f, {.08f, .15f, .22f}, 2},  {20.1f, -8.15f, {.56f, .58f, .62f}, 1},
                            {32.7f, -8.15f, {.72f, .19f, .08f}, 0},  {2, -11.65f, {.25f, .26f, .29f}, 0},
                            {16.4f, -11.65f, {.73f, .76f, .79f}, 2}, {25, -11.65f, {.86f, .87f, .88f}, 1},
                            {36.8f, -11.65f, {.14f, .15f, .16f}, 1}};
constexpr int count = sizeof(cars) / sizeof(cars[0]);
inline F4 placement(int i, float t) {
    auto &c = cars[i];
    bool east = c.offset < -5;
    float x = east ? position(c.pass) + 11.17f * (t - c.pass) : position(t) - 3.72f * (t - c.pass);
    if (i == 0)
        x = position(t) - 32 - 12 * sin(.11f * t) - .38f * t;
    // Ease into the junction at the western end of the visible road.
    if (x < 380 && !east)
        x = 380 - 32 * tanhf((380 - x) / 32);
    if (east && x < 359.f) {
        // Feed the eastern lanes from the north rather than crossing the square.
        float turn = std::min(1.19f, (359.f - x) / 29.f);
        float a = heading(359.f) * rad + float(M_PI);
        float q = a - turn;
        float tail = 359.f - x - 29.f * turn;
        return {359.f + 29.f * (cos(a) - cos(q)) - tail * sin(q),
                center(359.f) + 1.073f * c.offset + 29.f * (sin(a) - sin(q)) + tail * cos(q), cos(q), sin(q)};
    }
    float a = (heading(x) + (east ? 180 : 0)) * rad;
    return {x, center(x) + 1.073f * c.offset, cos(a), sin(a)};
}
inline std::vector<float> traffic() {
    std::vector<float> verts;
    for (int i = 0; i < count; ++i) {
        auto start = verts.size();
        driveCar(verts, 0, surface, 0, 0, cars[i].color, cars[i].model);
        // Reserve the velocity channel below -100 for a rigid transform index.
        for (size_t j = start; j < verts.size(); j += 16)
            verts[j + 10] = -101 - i;
    }
    return verts;
}
inline float lateral(float x, float z) { return (z - center(x)) * .932f; }
// Replace the atlas underneath the camera with continuous swept road sections.
// U runs in metres across the carriageway, V along it.
inline std::vector<float> street() {
    std::vector<float> verts;
    for (int x = 315; x < 920; x += 2) {
        auto strip = [&](float a, float b, float h0, float h1, float kind, V color) {
            auto pos = [&](float s, float d, float h) -> V {
                return {s, surface + h, center(s) + 1.073f * d};
            };
            V A = pos(x, a, h0), B = pos(x, b, h1), C = pos(x + 2, b, h1), D = pos(x + 2, a, h0);
            V n = simd_normalize(simd_cross(B - A, D - A));
            if (b < a)
                n = -n;
            for (int k : {0, 1, 2, 2, 3, 0}) {
                V p = k == 0 ? A : k == 1 ? B : k == 2 ? C : D;
                float d = k == 0 || k == 3 ? a : b;
                verts.insert(verts.end(), {p.x, p.y, p.z, kind, n.x, n.y, n.z, 0, d, p.x * 1.073f + .39f * d,
                                           0, 0, color.x, color.y, color.z, 0});
            }
        };
        V kerb = {.72f, .69f, .64f};
        for (float c : {-9.9f, 0.f}) {
            strip(c - 3.95f, c + 3.95f, 0, 0, 15, V{.24f, .25f, .26f});
            for (float s : {-1.f, 1.f}) {
                float u = c + 3.95f * s;
                strip(u, u + .04f * s, 0, .132f, 16, V{.48f, .46f, .43f});
                strip(u + .04f * s, u + .075f * s, .132f, .16f, 16, kerb);
                strip(u + .075f * s, u + .28f * s, .16f, .16f, 16, kerb);
            }
        }
        strip(-5.67f, -4.23f, .15f, .15f, 11, V{.35f, .39f, .21f});
        strip(4.23f, 6.4f, .15f, .15f, 16, V{.55f, .50f, .45f});
        strip(6.4f, 6.41f, .15f, -.10f, 16, kerb);
        strip(-14.13f, -16.3f, .15f, .15f, 16, V{.52f, .48f, .43f});
    }
    return verts;
}
} // namespace drive

namespace drive {
// Extra sprays for trees right beside the camera. The template's outer vertices
// provide growth sites, so the silhouettes follow the existing canopy.
inline std::vector<float> foliage(const float *v, int size) {
    std::vector<float> leaves;
    unsigned seed = 19367;
    auto rnd = [&]() {
        seed = 1664525 * seed + 1013904223;
        return (seed >> 8) / 16777216.f;
    };
    for (int i = 0; i < size; i += 48) {
        auto p = v + i + 16;
        if (p[3] != 6 || p[7] < 1.2f)
            continue;
        V root{p[0], p[1], p[2]};
        float angle = 6.283f * rnd();
        V axis{cos(angle), .62f * (rnd() - .6f), sin(angle)};
        V side{-axis.z, 0, axis.x};
        for (int j = 0; j < 7; ++j) {
            V a = root + axis * (.07f * j);
            V b =
                a + (axis * .6f + side * (j % 2 ? 1.f : -1.f) + V{0, rnd() - .8f, 0}) * (.08f + rnd() * .23f);
            V across = axis * (.025f + .058f * rnd());
            V mid = (a + b) * .5f;
            V n = simd_normalize(V{rnd() - .5f, rnd() + .15f, rnd() - .5f});
            float gain = .74f + .84f * rnd();
            for (auto q : {a, mid - across, b, b, mid + across, a})
                leaves.insert(leaves.end(), {q.x, q.y, q.z, 6, n.x, n.y, n.z, .99f, 0, 0, 0, 0, p[12] * gain,
                                             p[13] * gain, p[14] * gain, 0});
        }
    }
    return leaves;
}
template <class Clear>
inline void furniture(std::vector<float> &v, Clear clear, const std::vector<float> &medianLights = {}) {
    V up{0, 1, 0}, steel{.32f, .34f, .36f}, dark{.14f, .16f, .17f}, white{.98f, .82f, .57f};
    auto tube = [&](V a, V b, float r, float end, V tint, float power = 0) {
        V d = simd_normalize(b - a);
        V u = simd_normalize(simd_cross(d, fabs(d.y) > .95 ? V{1, 0, 0} : up)), w = simd_cross(d, u);
        auto n = [&](int i) { return u * cos(i * 36.f * rad) + w * sin(i * 36.f * rad); };
        for (int i = 0; i < 10; ++i) {
            for (int k : {0, 1, 2, 2, 3, 0}) {
                V normal = n(i + (k == 1 || k == 2));
                V p = k >= 2 ? b + normal * end : a + normal * r;
                v.insert(v.end(), {p.x, p.y, p.z, power > 0 ? 14.f : 9.f, normal.x, normal.y, normal.z, power,
                                   0, 0, 0, 0, tint.x, tint.y, tint.z, 0});
            }
        }
    };
    for (int i = 0; i < (medianLights.empty() ? 15 : int(medianLights.size())); i++) {
        float x = medianLights.empty() ? 332.f + i * 37.f : medianLights[i], a = heading(x) * rad;
        V left{-cos(a), 0, -sin(a)};
        V p{x, surface + .15f, center(x) - 5.31f};
        if (!clear(p))
            continue;
        tube(p, p + up * .55f, .18f, .15f, dark);
        tube(p + up * .55f, p + up * 9.2f, .12f, .07f, steel);
        for (float sign : {-1.f, 1.f}) {
            V arm = left * sign;
            V head = p + arm * 2.6f + up * 9.55f;
            tube(p + up * 9.1f, head, .068f, .046f, steel);
            tube(p + up * 8.5f, head - arm * 1.32f - up * .21f, .037f, .031f, steel);
            tube(head - arm * .1f, head + arm * .68f, .114f, .092f, dark);
            tube(head - up * .078f, head + arm * .65f - up * .078f, .084f, .071f, white, 5.f);
        }
    }
    for (int i = 0; medianLights.empty() && i < 64; ++i) {
        float x = 351 + i * 8.2f;
        V p{x, surface - .2f, center(x) + 7.33f};
        if (!clear(p))
            continue;
        tube(p, p + up * .99f, .07f, .067f, dark);
        tube(p + up * .99f, p + up * 1.07f, .067f, .067f, white, 1.32f);
        tube(p + up * 1.07f, p + up * 1.12f, .068f, 0, dark);
    }
    // The centre refuge is staggered east of the kerbside pole. Aligned
    // eastings would put the median pole in the pedestrian crossing.
    for (float offset : {-4.95f, 4.5f}) {
        bool native = !medianLights.empty();
        float x = native && offset < 0 ? 345.f : 341.f;
        V p{x, surface + .15f, center(x) + 1.073f * offset};
        if (!clear(p))
            continue;
        float a = heading(x) * rad;
        motor::furniture(v, 1, p, V{-sin(a), 0, cos(a)},
                         native ? motor::SignalFace::Barrack : motor::SignalFace::Fixed);
    }
}
} // namespace drive
