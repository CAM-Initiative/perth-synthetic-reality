#pragma once
#include "drive.hpp"
#include "drive_signs.hpp"
#include <vector>

namespace motor {
// Shared between the mirror glass and the live-feed visibility tests.
constexpr V rearGlass{-.084f, 1.541f, -.453f};
constexpr V wingGlass(float side) { return {1.135f * side, 1.10f, -.278f}; }

// Cockpit dimensions are in metres, measured from the car centre. Local -Z
// looks forward. Per-vertex part IDs drive rotation in the vertex shader.
inline std::vector<float> interior() {
    std::vector<float> data;
    V black{.058f, .063f, .069f}, leather{.160f, .151f, .139f}, steel{.51f, .52f, .54f};
    V ice{.72f, .90f, 1.f}, gold{.52f, .395f, .266f};
    V X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
    float part = 0;
    auto face = [&](V a, V b, V c, V d, V normal, V col, float m, float emission = 0) {
        V points[] = {a, b, c, d};
        // Dials, lettering and caps include triangular end faces.
        V n = simd_normalize(normal);
        for (int first : {0, 2}) {
            int last = 2 - first;
            V area = simd_cross(points[first + 1] - points[first], points[last] - points[first]);
            if (simd_length_squared(area) < 1.e-16f)
                continue;
            for (int j : {first, first + 1, last}) {
                V p = points[j];
                data.insert(data.end(), {p.x, p.y, p.z, m, n.x, n.y, n.z, emission, float(j == 1 || j == 2),
                                         float(j < 2), -50.f, part, col.x, col.y, col.z, 0.f});
            }
        }
    };
    auto box = [&](V p, V size, V col, float m) {
        for (int i = 0; i < 3; i++)
            for (float sign : {-1.f, 1.f}) {
                V n{}, u{}, v{};
                n[i] = sign;
                u[(i + 1) % 3] = .5f;
                v[(i + 2) % 3] = .5f;
                V mid = p + n * size * .5f;
                face(mid - (u + v) * size, mid + (u - v) * size, mid + (u + v) * size, mid + (v - u) * size,
                     n, col, m);
            }
    };
    auto xy = [&](float angle) -> V { return X * sinf(angle) + Y * cosf(angle); };
    auto dial = [&](V p, float r, V col, float m) {
        for (int j = 0; j < 80; ++j)
            face(p, p + xy(j * 4.5f * rad) * r, p + xy((j + 1) * 4.5f * rad) * r, p, Z, col, m);
    };
    auto rim = [&](V p, float R, float tube, V col, int mat, bool stripe = false, int steps = 128) {
        for (int i = 0; i < steps; ++i)
            for (int j = 0; j < 18; ++j) {
                float a = i * 2 * M_PI / steps, b = j * 20 * rad;
                V paint = stripe && (i == 0 || i == steps - 1) ? gold : col;
                for (int k : {0, 1, 2, 2, 3, 0}) {
                    float t = a + float(k == 1 || k == 2) * 2 * M_PI / steps;
                    float h = b + float(k >= 2) * 20 * rad;
                    V n = xy(t) * cosf(h) + Z * sinf(h);
                    V q = p + xy(t) * R + n * tube;
                    data.insert(data.end(), {q.x, q.y, q.z, float(mat), n.x, n.y, n.z, 0, t, h, -50, part,
                                             paint.x, paint.y, paint.z, 0});
                }
            }
    };
    // The cowl is a loft between the windscreen seal and a rolled lip over
    // the gauges. The padded brow follows the curve of the instrument pack.
    V thread{.49f, .39f, .291f}, shadow{.021f, .026f, .031f};
    auto dash = [&](float x, float t) -> V {
        float u = (x - .308f) / .339f;
        float arch = expf(-u * u * u * u);
        float edge = x * x;
        float z = -.733f + t * .300f + edge * .074f + .021f * arch;
        float y = .962f + .056f * t + .020f * sin(t * 2.99f) + arch * (.024f + .036f * t) - .012f * edge;
        return {x, y, z};
    };
    auto dashNormal = [&](float x, float t) {
        return simd_normalize(
            simd_cross(dash(x, t + .001f) - dash(x, t - .001f), dash(x + .001f, t) - dash(x - .001f, t)));
    };
    auto smoothPanel = [&](V a, V b, V c, V d, V na, V nb, V nc, V nd, V color, int m) {
        V q[] = {a, b, c, d}, ns[] = {na, nb, nc, nd};
        for (int i : {0, 1, 2, 2, 3, 0}) {
            auto p = q[i], n = ns[i];
            data.insert(data.end(), {p.x, p.y, p.z, float(m), n.x, n.y, n.z, 0, 0, 0, -50, part, color.x,
                                     color.y, color.z, 0});
        }
    };
    for (int i = 0; i < 200; ++i) {
        float x = -1.f + i * .01f, x2 = x + .01f;
        for (int j = 0; j < 9; ++j) {
            float t = j / 9.f, s = (j + 1) / 9.f;
            smoothPanel(dash(x, t), dash(x2, t), dash(x2, s), dash(x, s), dashNormal(x, t), dashNormal(x2, t),
                        dashNormal(x2, s), dashNormal(x, s), j == 0 ? black : leather, 18);
        }
        V a = dash(x, 1), b = dash(x2, 1);
        auto lip = [&](float a) -> V { return cosf(a) * Y + sinf(a) * Z; };
        for (int j = 0; j < 12; j++) {
            float t = .176f + j * .217f;
            V n = lip(t), m = lip(t + .217f);
            V u = (n - lip(.176f)) * .016f, v = (m - lip(.176f)) * .016f;
            smoothPanel(a + u, b + u, b + v, a + v, n, n, m, m, j < 8 ? leather : black, 18);
        }
        face(a - Y * .31f, b - Y * .31f, b, a, Z, shadow, 18);
        // Satin charcoal seam with a pair of recessed saddle-stitch lines.
        for (float t : {.774f, .793f}) {
            V start = dash(x, t) + Y * .0007f;
            V end = dash(x + .0068f, t) + Y * .0007f;
            face(start, end, end + Z * .0023f, start + Z * .0023f, dashNormal(x, t), thread, 18);
        }
        face(dash(x, .84f) + Y * .0006f, dash(x2, .84f) + Y * .0006f, dash(x2, .85f) + Y * .0006f,
             dash(x, .85f) + Y * .0006f, Y, black, 18);
        V seal = dash(x, 0), q = dash(x2, 0);
        face(seal, q, q - Z * .018f, seal - Z * .018f, Y, shadow, 18);
    }
    for (float s : {-1.f, 1.f}) {
        // Wrap the pillar into the side of the windshield. The inboard lip
        // only enters the lower corner of the straight-ahead view.
        V foot{s * .979f, .902f, -.59f}, head{s * .907f, 1.616f, -.301f};
        V axis = simd_normalize(head - foot), front = simd_normalize(simd_cross(X, axis));
        auto ring = [&](float a) { return X * cosf(a) + front * sinf(a); };
        for (int i = 0; i < 36; i++) {
            V n = ring(i * 10 * rad), m = ring((i + 1) * 10 * rad);
            V r = n * V{.065f, .063f, .071f}, q = m * V{.065f, .063f, .071f};
            smoothPanel(foot + r, foot + q, head + q * .68f, head + r * .68f, n, m, m, n,
                        s * n.x < -.72f ? leather : black, 18);
        }

        // Soft padded sill and the moulding between the door and the glass.
        V pad{s * .975f, .985f, -.565f};
        for (int j = 0; j < 16; ++j) {
            float a = j * rad * 11.25f;
            V n = X * cosf(a) + Y * sinf(a), m = X * cosf(a + rad * 11.25f) + Y * sinf(a + rad * 11.25f);
            V u = pad + n * V{.068f, .022f, 1}, v = pad + m * V{.068f, .022f, 1};
            smoothPanel(u, v, v + Z * 1.19f, u + Z * 1.19f, n, m, m, n, black * 1.48f, 18);
        }
        V base{s * .935f, .983f, -.641f};
        V outside{s * 1.018f, .993f, -.39f};
        face(base, base + X * (.071f * s), outside, outside - X * (.110f * s), Y, black, 18);
    }

#include "motor_cabin.inc"
#include "motor_gauges.inc"
    part = 1;
    V pivot{.308f, 1.000f, -.116f};
    // A 370 mm wheel with a sculpted 32–38 mm grip and two resting
    // ledges for the thumbs. All trim rotates about the shader pivot.
    constexpr int segments = 192;
    for (int i = 0; i < segments; ++i) {
        float t = i * (2 * M_PI / segments), u = (i + 1) * (2 * M_PI / segments);
        float angle = fabsf(cosf((t + u) * .5f));
        V colour = angle > .81f ? V{.145f, .140f, .134f} : graphite;
        if (i == 0 || i == segments - 1)
            colour = gold;
        if (i == 19 || i == segments - 20 || i == 76 || i == segments - 77)
            colour *= .53f;
        for (int j = 0; j < 18; ++j) {
            auto vertex = [&](float a, float h) {
                float grip = smooth((.74f - fabsf(cosf(a))) / .35f);
                float thumb = expf(-sq((cosf(a) - .323f) / .135f));
                V n = xy(a) * cosf(h) + Z * sinf(h);
                V q = pivot + xy(a) * (.169f - .005f * thumb - .002f * grip) +
                      n * (.0167f + .0023f * grip + .005f * thumb);
                data.insert(data.end(), {q.x, q.y, q.z, 21, n.x, n.y, n.z, 0, a, h, -50, part, colour.x,
                                         colour.y, colour.z, 0});
            };
            float a = j * 20 * rad, b = (j + 1) * 20 * rad;
            vertex(t, a);
            vertex(u, a);
            vertex(u, b);
            vertex(u, b);
            vertex(t, b);
            vertex(t, a);
        }
    }
    // The saddle stitching follows the inside relief of the grip.
    for (int j = 0; j < 198; ++j) {
        auto edge = [&](float index, float h) {
            float a = index * (2 * M_PI / 198);
            float grip = smooth((.74f - fabsf(cosf(a))) / .35f);
            float thumb = expf(-sq((cosf(a) - .323f) / .135f));
            V n = xy(a) * cosf(h) + Z * sinf(h);
            return pivot + xy(a) * (.169f - .005f * thumb - .002f * grip) +
                   n * (.0174f + .0023f * grip + .005f * thumb);
        };
        face(edge(j, 2.16f), edge(j + .67f, 2.34f), edge(j + .67f, 2.41f), edge(j, 2.23f), Z, thread * .73f,
             18);
    }
    // Split lower spoke. The two switch banks are carried by shaped
    // horizontal spokes with an alloy return along the underside.
    for (float s : {-1.f, 1.f}) {
        V a = pivot + X * (s * .019f) - Y * .047f - Z * .009f,
          b = pivot + X * (s * .034f) - Y * .163f - Z * .005f;
        welt(a, b, .011f, graphite);
        welt(a + Z * .009f, b + Z * .009f, .005f, satin, 19);
        V spoke = pivot + X * (s * .101f) - Z * .004f + Y * .003f;
        inset(spoke, X * .123f, Y * .050f, .020f, .028f, graphite);
        V bank = spoke + Z * .006f;
        inset(bank, X * .078f, Y * .047f, .015f, .014f, satin, 19);
        inset(bank + Z * .001f, X * .074f, Y * .043f, .013f, .008f, black);
        V thumb = bank + X * (s * .015f) + Z * .004f;
        inset(thumb, X * .029f, Y * .029f, .014f, .007f, graphite * 1.45f);
        inset(thumb + Z * .001f, X * .016f, Y * .016f, .007f, .003f, black);
        for (float sign : {-1.f, 1.f}) {
            V rocker = bank - X * (s * .014f) + Z * .004f + Y * (sign * .009f);
            inset(rocker, X * .018f, Y * .014f, .004f, .009f, graphite * 1.3f);
            inset(rocker + Z * .001f, X * .007f, Y * .0013f, .0005f, 0, white, 20, .47f);
            if (sign > 0)
                inset(rocker + Z * .0011f, X * .0013f, Y * .007f, .0005f, 0, white, 20, .47f);
            inset(thumb + Z * .002f + Y * (sign * .011f), X * .004f, Y * .0015f, .0006f, 0, white, 20, .36f);
        }
        label(s < 0 ? @"VOL" : @"SET", thumb + Z * .002f, X, Y, .011f, .0033f, white, .46f);
    }
    inset(pivot + Z * .007f, X * .127f, Y * .124f, .059f, .074f, black);
    inset(pivot + Z * .012f, X * .122f, Y * .120f, .058f, .028f, graphite * 1.2f);
    rim(pivot + Z * .014f, .021f, .0016f, steel, 19, false, 48);
    dial(pivot + Z * .014f, .019f, black, 18);
    for (float s : {-1.f, 1.f}) {
        V badge = pivot + Z * .015f;
        face(badge - Y * .008f, badge - Y * .003f, badge + X * (s * .015f) + Y * .006f,
             badge + X * (s * .009f) - Y * .002f, Z, steel, 19);
    }
    part = 0;
    return data;
}
} // namespace motor
