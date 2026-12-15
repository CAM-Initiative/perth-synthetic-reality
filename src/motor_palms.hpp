#pragma once
#include "camera.hpp"
#include <cstdint>
#include <vector>

namespace motor {
// Both instanced crowns are 10.3 m tall at unit scale. Bark UVs run around
// the stem and up it in metres. Each blade has its own root-to-tip UVs.
inline std::vector<float> riversidePalm(int model) {
    const bool date = model == 1; // Phoenix canariensis or Washingtonia
    const V up{0, 1, 0};
    const float crown = date ? 6.35f : 8.62f;
    std::vector<float> mesh;
    mesh.reserve((date ? 10800 : 8400) * 48);
    uint32_t seed = 12345;
    auto random = [&]() {
        seed = seed * 1664525u + 1013904223u;
        return float(seed >> 8) / 16777216.f;
    };
    auto axis = [&](float y) {
        float t = y / crown;
        return V{.23f * t - .070f * sin(5.f * t), y, -.122f * t * t};
    };
    struct Point {
        V p;
        float u, v, light;
    };
    auto triangle = [&](Point a, Point b, Point c, V tint, float material = 30.f) {
        V n = simd_normalize(simd_cross(b.p - a.p, c.p - a.p));
        if (material == 29.f) {
            V outward = simd_normalize((a.p - axis(a.p.y)) + (b.p - axis(b.p.y)) + (c.p - axis(c.p.y)));
            if (simd_dot(n, outward) < 0)
                n = -n;
        } else if (n.y < 0)
            n = -n;
        for (Point v : {a, b, c}) {
            V col = tint * v.light;
            V normal = n;
            if (material == 29.f) {
                V radial = simd_normalize(v.p - axis(v.p.y));
                normal = simd_normalize(radial + n * (date ? .24f : .48f));
            }
            mesh.insert(mesh.end(), {v.p.x, v.p.y, v.p.z, material, normal.x, normal.y, normal.z, float(date),
                                     v.u, v.v, 0, 0, col.x, col.y, col.z, 0});
        }
    };

    // Stagger pruned leaf bases like scales. The two raised vertices form
    // the saw cut, deeper and more irregular on Washingtonia's narrow trunk.
    const int sides = date ? 10 : 8, rows = date ? 37 : 40;
    auto bark = [&](float row, float column, float relief, float light) {
        float t = row / rows, u = (column + .072f * row) / sides;
        float angle = u * (360.f * rad);
        angle += .064f * sin(row * .77f) + .047f * sin(3.f * angle + row * 2.04f);
        float y = t * (crown + .6f) - .32f + .027f * sin(3.f * angle + 2.3f * row);
        float radius = (date ? .337f : .155f) *
                       (1.f - .14f * t + .31f * smooth((.12f - t) / .12f) + .30f * smooth((t - .78f) / .20f));
        radius *= 1.f + .045f * sin(11.f * t + angle) + .022f * cos(29.f * t - angle * 3.f);
        V p = axis(y) + V{cos(angle), 0, sin(angle)} * (radius + relief);
        float ao = (.58f + .42f * smooth(y / .72f)) * (1.f - .42f * smooth((t - .66f) / .33f));
        return Point{p, u, y, light * ao};
    };
    for (int j = 0; j < rows; ++j) {
        for (int k = 0; k < sides; ++k) {
            float u = k + .5f * (j % 2);
            Point l = bark(j, u - .5f, 0, .89f), r = bark(j, u + .5f, 0, .89f);
            Point base = bark(j - 1, u, 0, .82f), top = bark(j + 1, u, 0, .89f);
            float fresh = smooth((float(j) / rows - .65f) / .32f);
            float relief = (date ? .009f : .021f) * (.32f + random() + 1.1f * fresh);
            if (j < 4)
                relief *= .16f;
            float cut = j + .09f + .38f * random();
            Point a = bark(cut, u - .22f, relief, 1.08f);
            Point b = bark(cut + .18f * (random() - .5f), u + .22f, relief, 1.04f);
            V tint = (date ? V{.412f, .359f, .312f} : V{.45f, .392f, .34f}) * (.83f + .32f * random());
            triangle(base, l, a, tint, 29);
            triangle(base, a, b, tint * .94f, 29);
            triangle(base, b, r, tint, 29);
            triangle(l, top, a, tint * .88f, 29);
            triangle(a, top, b, tint * 1.05f, 29);
            triangle(b, top, r, tint * .89f, 29);
        }
    }

    // A phyllotactic spiral places young spears high inside the older,
    // arching fronds. Short amber fronds hang below the living crown.
    const int count = date ? 50 : 49;
    for (int i = 0; i < count; ++i) {
        float age = std::clamp((i + 3.8f * (random() - .5f)) / (count - 1), 0.f, 1.f);
        bool dry = age > (date ? .93f : .855f);
        float angle = 2.39996f * i + .24f * random();
        V out{cos(angle), 0, sin(angle)}, side{-sin(angle), 0, cos(angle)};
        V origin = axis(crown + .25f - age * (date ? .70f : .43f));
        V tint = date ? V{.217f, .321f, .178f} : V{.285f, .382f, .249f};
        if (dry)
            tint = V{.465f, .337f, .17f} * (.66f + .34f * random());
        tint *= (.86f + .24f * random()) * (1.20f - .39f * age);
        V stalk = tint * V{1.44f, 1.04f, .75f};
        // Integrate the changing inclination of the central rib. This
        // keeps its length as older fronds curl away from the crown.
        float pitch = ((date ? 87.f - age * 64.f : 81.f - age * 126.f) + random() * 12.f) * rad;
        float curl = (date ? 51.f + age * 83.f : 5.f + age * 19.f) * rad;
        float length = (date ? 4.56f : .80f) * (.91f + .16f * random()) * (dry ? .73f : 1.f);
        float twist = (.5f - random()) * (date ? .85f : .24f);
        auto rib = [&](float t) {
            float a = pitch - t * curl;
            return origin + (out * (sin(pitch) - sin(a)) + up * (cos(a) - cos(pitch))) * (length / curl) +
                   side * (twist * t * t);
        };
        int sections = date ? 9 : 4;
        for (int j = 0; j < sections; ++j) {
            auto edge = [&](int k, float u) {
                float t = float(k) / sections;
                return Point{rib(t) + side * ((u - .5f) * (.15f - t * (date ? .14f : .10f))), u, t,
                             .58f + .42f * t};
            };
            Point a = edge(j, 0), b = edge(j, 1), c = edge(j + 1, 1), d = edge(j + 1, 0);
            triangle(a, b, c, stalk);
            triangle(a, c, d, stalk);
        }
        if (date) {
            // Paired leaflets. Each side has a slightly different pitch,
            // sweep and bend, with the longest feathers near mid-frond.
            for (float sign : {-1.f, 1.f}) {
                for (int k = 0; k < 25; ++k) {
                    float t = .095f + .0355f * (k + .48f * random());
                    float a = pitch - curl * t;
                    V along = out * cos(a) + up * sin(a), normal = up * cos(a) - out * sin(a);
                    float spread = .16f + .52f * sin(t * 3.14f);
                    float size = spread * (.82f + .31f * random());
                    V sweep = side * (sign * size) + along * (.21f + .18f * t);
                    float s = t * sections;
                    int j = int(s);
                    V root = rib(float(j) / sections) * (j + 1 - s) + rib(float(j + 1) / sections) * (s - j);
                    V bend = root + sweep * .58f + normal * (size * (.33f * random() - .09f));
                    V tip = root + sweep - up * (size * (.16f + .38f * age));
                    float light = .55f + .45f * smooth(t / .65f);
                    V w = along * (.072f + .021f * random());
                    Point l{root - w, 0, 0, light}, r{root + w, 1, 0, light};
                    Point m{bend - w * .92f, 0, .56f, light + .13f};
                    Point n{bend + w * .92f, 1, .56f, light + .19f};
                    V green = tint * (.84f + .30f * random());
                    triangle(l, r, m, green);
                    triangle(m, r, n, green);
                    triangle(m, n, {tip, .5f, 1, 1.06f}, green * V{1.09f, 1.f, .94f});
                }
            }
        } else {
            // Fold the fan along radial creases. Adjacent pleats meet at
            // the base and separate into ragged, gravity-bent fingers.
            float a = pitch - curl + (.5f - random()) * .55f;
            V along = out * cos(a) + up * sin(a), normal = up * cos(a) - out * sin(a);
            float span = dry ? .78f : 1.27f, size = (.82f + .25f * random()) * (dry ? .79f : 1.f);
            Point base{rib(1), .5f, 0, .64f};
            auto ray = [&](float k) {
                float b = (k / 9.f - 1.f) * span;
                return (along * cos(b) + side * sin(b)) * size;
            };
            for (int k = 0; k < 18; ++k) {
                V left = ray(k), right = ray(k + 1), mid = ray(k + .5f);
                Point l{base.p + left * .52f - up * .06f, 0, .5f, .85f};
                Point r{base.p + right * .52f - up * .06f, 1, .5f, .82f};
                Point fold{base.p + mid * .64f + normal * .04f - up * .07f, .5f, .62f, 1.15f};
                float reach = .70f + .10f * random();
                V bend = base.p + mid * reach - up * (.08f + age * .13f);
                V half = (right - left) * (.21f + random() * .14f);
                Point p{bend - half, 0, .78f, .98f}, q{bend + half, 1, .78f, .91f};
                V tip = base.p + mid * (.86f + .22f * random()) - up * (.15f + .43f * age + .29f * random());
                V green = tint * (.85f + .32f * random());
                triangle(base, l, fold, green);
                triangle(base, fold, r, green);
                triangle(l, p, fold, green);
                triangle(fold, p, q, green);
                triangle(fold, q, r, green);
                triangle(p, {tip, .5f, 1, 1.12f}, q, green * V{1.15f, 1.f, .89f});
            }
        }
    }
    float height = 0;
    for (size_t i = 1; i < mesh.size(); i += 16)
        height = std::max(height, mesh[i]);
    for (size_t i = 1; i < mesh.size(); i += 16)
        mesh[i] *= 10.3f / height;
    return mesh;
}
} // namespace motor
