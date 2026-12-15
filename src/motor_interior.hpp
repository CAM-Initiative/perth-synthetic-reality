#pragma once
#include "camera.hpp"
#include "drive_signs.hpp"
#include <vector>

namespace motor {
// Cockpit dimensions are in metres, measured from the car centre. Local -Z
// looks forward. Per-vertex part IDs drive rotation in the vertex shader.
inline std::vector<float> interior() {
    std::vector<float> data;
    V black{.058f, .063f, .069f}, leather{.160f, .151f, .139f}, steel{.51f, .52f, .54f};
    V ice{.72f, .90f, 1.f}, gold{.52f, .395f, .266f};
    V X{1, 0, 0}, Y{0, 1, 0}, Z{0, 0, 1};
    float part = 0;
    auto face = [&](V a, V b, V c, V d, V normal, V col, float m, float emission = 0) {
        for (int j : {0, 1, 2, 2, 3, 0}) {
            V p = j == 0 ? a : j == 1 ? b : j == 2 ? c : d;
            V n = simd_normalize(normal);
            data.insert(data.end(), {p.x, p.y, p.z, m, n.x, n.y, n.z, emission, float(j == 1 || j == 2),
                                     float(j < 2), -50.f, part, col.x, col.y, col.z, 0.f});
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
        for (int j = 0; j < 18; ++j) {
            float t = j / 18.f, s = (j + 1) / 18.f;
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
        V foot{s * .979f, .902f, -.59f}, head{s * .922f, 1.86f, -.235f};
        V axis = simd_normalize(head - foot), front = simd_normalize(simd_cross(X, axis));
        auto ring = [&](float a) { return X * cosf(a) + front * sinf(a); };
        for (int i = 0; i < 36; i++) {
            V n = ring(i * 10 * rad), m = ring((i + 1) * 10 * rad);
            V r = n * V{.065f, .063f, .071f}, q = m * V{.065f, .063f, .071f};
            smoothPanel(foot + r, foot + q, head + q * .68f, head + r * .68f, n, m, m, n,
                        s * n.x < -.72f ? leather : black, 18);
        }
        box(V{s * .963f, .707f, -.056f}, V{.121f, .552f, 1.05f}, black, 18);
        // Soft padded sill and the moulding between the door and the glass.
        V pad{s * .975f, .985f, -.565f};
        for (int j = 0; j < 16; ++j) {
            float a = j * rad * 11.25f;
            V n = X * cosf(a) + Y * sinf(a), m = X * cosf(a + rad * 11.25f) + Y * sinf(a + rad * 11.25f);
            V u = pad + n * V{.068f, .022f, 1}, v = pad + m * V{.068f, .022f, 1};
            smoothPanel(u, v, v + Z * .98f, u + Z * .98f, n, m, m, n, black * 1.48f, 18);
        }
        V base{s * .935f, .983f, -.641f};
        V outside{s * 1.018f, .993f, -.39f};
        face(base, base + X * (.071f * s), outside, outside - X * (.110f * s), Y, black, 18);
        // Recessed side vents. A narrow curved silver surround catches the sky.
        V vent{.308f + s * .452f, .977f, -.346f};
        auto edge = [&](int i, float r) {
            int side = (i % 36) / 9;
            float t = rad * (90 * side + 11.25f * (i % 9));
            return vent + V{(side == 0 || side == 3 ? .097f : -.097f) + r * cosf(t),
                            (side < 2 ? .030f : -.030f) + r * sinf(t), 0.f};
        };
        for (int i = 0; i < 36; i++) {
            V a = edge(i, .018f), b = edge(i + 1, .018f);
            face(a, b, vent, vent, Z, black, 18);
            face(a, b, edge(i + 1, .015f) + Z * .004f, edge(i, .015f) + Z * .004f, Z + Y, steel * .70f, 19);
        }
        for (int i = -2; i <= 2; ++i)
            box(vent + V{0, .012f * i, .002f}, V{.213f, .003f, .005f}, steel * .31f, 19);
    }

#include "motor_gauges.inc"
    part = 1;
    V pivot{.308f, 1.000f, -.116f};
    // A padded rim with raised welt, recessed cross-stitching and a narrow
    // bronze alignment mark. All details turn around the same column.
    rim(pivot, .171f, .0142f, V{.127f, .125f, .121f}, 21, true, 256);
    rim(pivot + Z * .0097f, .1604f, .0008f, black, 18, false, 192);
    for (int j = 0; j < 208; ++j) {
        float t = j * 2 * M_PI / 208;
        V a = xy(t), b = xy(t + .021f);
        V p = pivot + Z * .0115f;
        face(p + a * .1618f, p + b * .1632f, p + b * .1640f, p + a * .1626f, Z, thread * .82f, 18);
    }
    for (float s : {-1.f, 1.f}) {
        V a = pivot + s * X * .044f, b = pivot + s * X * .166f + Y * .018f - Z * .01f;
        face(a - Y * .04f, b - Y * .015f, b + Y * .026f, a + Y * .026f, Z, black, 18);
        face(a - Y * .04f, b - Y * .015f, b - Y * .009f, a - Y * .032f, Z, steel, 19);
        for (int j = 0; j < 3; j++)
            box(pivot + V{s * (.086f + j * .02f), .01f, .008f}, V{.017f, .018f, .009f}, leather, 18);
    }
    dial(pivot + Z * .006f, .066f, black, 18);
    rim(pivot + Z * .009f, .021f, .0018f, steel, 19);
    part = 0;
    // Rear camera feed behind a thin bevel with clipped corners.
    V mirror{-.232f, 1.574f, -.416f};
    box(mirror + Y * .092f - Z * .02f, V{.021f, .144f, .025f}, black, 18);
    // Rounded mirror housing and a metallic lip around the glass.
    auto outline = [&](int i, float r, float depth) -> V {
        int side = (i % 36) / 9;
        float theta = rad * (side * 90.f + (i % 9) * 11.25f);
        return mirror + V{(side == 0 || side == 3 ? .133f : -.133f) + r * cos(theta),
                          (side < 2 ? .028f : -.028f) + r * sin(theta), depth};
    };
    for (int j = 0; j < 36; j++) {
        V p = outline(j, .018f, .009f), q = outline(j + 1, .018f, .009f);
        face(mirror, p, q, mirror, Z, black, 18);
        face(p, q, q - Z * .021f, p - Z * .021f, simd_cross(q - p, Z), black, 18);
        face(p, q, outline(j + 1, .015f, .011f), outline(j, .015f, .011f), Z, steel * .53f, 19);
    }
    mirror += Z * .012f;
    V w = X * .144f, h = Y * .039f;
    face(mirror - w - h, mirror + w - h, mirror + w + h, mirror - w + h, Z, ice, 22);
    return data;
}
} // namespace motor
