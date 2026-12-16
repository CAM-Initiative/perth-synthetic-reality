#pragma once
#include "motor_heritage.hpp"

namespace motor {
// Swan Bells. The two drums and the feet of the sails sit on OSM way
// 147704624 in the 21-degree frame used by landmarks/build.py. The taper,
// cladding and shade rings follow the Riverside approach at 02:02–02:06.
inline void swanBells(std::vector<float> &mesh, const World &world) {
    Masonry m{mesh, {304.12f, world.height(304.12f, -114.2f), -114.2f}, {-.358368f, 0, .93358f}};
    const V alloy{.90f, .92f, .93f}, steel{.42f, .475f, .48f}, trim{.12f, .16f, .17f},
        copper{.515f, .345f, .288f}, basalt{.241f, .242f, .241f}, granite{.667f, .632f, .591f},
        emerald{.153f, .775f, .63f};

    // Dark pool with a rounded, jointed coping and a raised crossing to
    // the entrance facing the jetties.
    auto rim = [&](int k, float y, float offset) {
        float a = k * (2.f * M_PI / 64);
        return m.at((10.5f + offset) * cosf(a), y, (16.5f + offset) * sinf(a));
    };
    for (int i = 0; i < 64; ++i) {
        V a = rim(i, .34f, 0), b = rim(i + 1, .34f, 0), c = rim(i + 1, .34f, -.52f), d = rim(i, .34f, -.52f);
        m.quad(a, b, c, d, m.up, basalt * (.96f + .015f * (i % 6)));
        m.quad(a, b, b - m.up * .54f, a - m.up * .54f, a - m.origin, basalt * .8f);
        m.quad(d, c, c - m.up * .12f, d - m.up * .12f, m.origin - a, trim);
        V p = m.at(0, .264f, 0);
        m.quad(p, d - m.up * .076f, c - m.up * .076f, p, m.up, V{.166f, .31f, .32f}, 3);
    }
    m.box(0, .1f, 16.85f, 6.64f, .36f, 7.93f, granite);
    for (int j = 0; j < 3; ++j) {
        float h = .34f - .12f * j, z = 17.71f + .895f * j;
        m.box(0, -.14f, z, 7.42f + .8f * j, .14f + h, .896f, granite * .92f);
        m.box(0, h - .052f, z + .016f, 7.42f + .8f * j, .06f, .104f, granite);
    }
    for (float x : {-3.23f, 3.23f}) {
        m.box(x, 1.42f, 16.74f, .075f, .075f, 6.65f, alloy, 9);
        for (int i = 0; i < 6; ++i)
            m.shaft(x, .45f, 10.18f + 1.3f * i, 1.f, .044f, .044f, steel, 6, 9);
    }

    // Projecting horizontal sunshades, complete with shadowed undersides
    // and narrow metal edges. The northern drum is octagonal above them.
    auto ring = [&](V centre, float inner, float outer, float h, int n, V edge) {
        auto at = [&](int i, float r) {
            float a = i * 2.f * M_PI / n;
            return centre + r * (m.front * cosf(a) + m.right * sinf(a));
        };
        for (int i = 0; i < n; ++i) {
            V a = at(i, inner), b = at(i + 1, inner), c = at(i + 1, outer), d = at(i, outer), dy = m.up * h;
            m.quad(a, b, c, d, m.up, steel, 9);
            m.quad(a - dy, b - dy, c - dy, d - dy, -m.up, steel * .7f);
            m.quad(c, d, d - dy, c - dy, d - centre, edge, 9);
        }
    };
    constexpr float centreX = .64f, centreZ = -4.94f, top = 26.6f;
    auto radius = [](float y) { return 4.7f - .043f * y; };
    constexpr int bays = 16;
    for (int i = 0; i < bays; ++i) {
        float a = i * 2.f * M_PI / bays;
        V ray = m.front * cosf(a) + m.right * sinf(a);
        for (int j = 0; j < 8; ++j) {
            float y0 = j * top / 8, y1 = (j + 1) * top / 8;
            auto point = [&](float y, float t) {
                float theta = a + t * 2.f * M_PI / bays;
                return m.at(centreX, y, centreZ) +
                       radius(y) * (m.front * cosf(theta) + m.right * sinf(theta));
            };
            V p = point(y0, 0), q = point(y0, 1), r = point(y1, 1), s = point(y1, 0);
            V c = emerald * (.80f + .049f * ((i * 7 + j * 3) % 5));
            m.quad(p, q, r, s, ray, c, 35);
            V offset = ray * .062f;
            m.quad(p + offset, p + offset + .05f * (q - p), s + offset + .05f * (r - s), s + offset, ray,
                   alloy, 9);
            m.quad(p + offset + (s - p) * .76f, q + offset + (r - q) * .76f, q + offset + (r - q) * .775f,
                   p + offset + (s - p) * .775f, ray, steel, 9);
        }
    }
    for (int j = 1; j <= 8; ++j) {
        float y = j * top / 8;
        ring(m.at(centreX, y, centreZ), radius(y) - .6f, radius(y) + 1.21f, .19f, bays, alloy);
    }

    // Faceted emerald glazing with darker perimeter members and diagonal
    // trusses visible through the glass. The steel lantern carries on above it.
    constexpr int sides = 8, tiers = 15;
    auto spire = [&](int i, int j) {
        float a = i * 2.f * M_PI / sides;
        float y = top + j * 2.08f;
        return m.at(centreX, y, centreZ) + (radius(y) - .17f) * (m.front * cosf(a) + m.right * sinf(a));
    };
    for (int i = 0; i < sides; ++i) {
        for (int j = 0; j < tiers; ++j) {
            V p = spire(i, j), q = spire(i + 1, j), r = spire(i + 1, j + 1), s = spire(i, j + 1);
            V n = simd_normalize(simd_cross(q - p, s - p));
            V shift = n * .015f;
            V c = emerald * (.91f + .043f * ((i * 3 + j * 7) % 5));
            m.quad(p, q, r, s, n, c, 35);
            m.quad(p + shift, p + shift + .05f * (q - p), s + shift + .05f * (r - s), s + shift, n, trim);
            m.quad(p + shift, q + shift, q + shift + .05f * (r - q), p + shift + .05f * (s - p), n, steel, 9);
            m.quad(p + shift * .5f, p + shift * .5f + .03f * (q - p), r + shift * .5f,
                   r + shift * .5f + .03f * (s - r), n, c * .71f, 35);
            m.quad(s + shift * .6f, s + shift * .6f + .03f * (r - s), q + shift * .6f,
                   q + shift * .6f + .03f * (p - q), n, c * .71f, 35);
        }
    }
    constexpr float lantern = top + tiers * 2.08f;
    ring(m.at(centreX, lantern, centreZ), 1.46f, 2.18f, .136f, sides, alloy);
    m.shaft(centreX, lantern, centreZ, 18.6f, 1.64f, .52f, alloy, 12, 9);
    for (int j = 0; j < 22; ++j) {
        float r = 1.66f - j * .051f;
        m.shaft(centreX, lantern + j * .845f, centreZ, .091f, r, r, steel, 12, 9);
    }
    m.shaft(centreX, lantern + 18.6f, centreZ, 6.1f, .473f, .064f, alloy, 10, 9);
    size_t beacon = mesh.size();
    m.shaft(centreX, 82.24f, centreZ, .26f, .119f, .096f, V{1, .15f, .07f}, 8, 7);
    for (size_t i = beacon; i < mesh.size(); i += 16)
        mesh[i + 7] = 2.3f;

    // Copper sails. Each course is cut to the changing section of the
    // shell. Leave actual openings between the battens high in both tips.
    for (float sign : {-1.f, 1.f}) {
        constexpr int rows = 50, strips = 18;
        auto sail = [&](int i, float j, float inset = 0.f) {
            float u = i / float(strips), v = j / rows;
            // The road-facing edge sweeps back sharply from its narrow
            // foot, revealing the glass drum and projecting sunshades.
            float curve = sinf(M_PI * v);
            float north = -14.1f * powf(1.f - v, 3.8f) + 1.02f * curve;
            float south = 10.9f * (1.f - .29f * v - .707f * v * v);
            float z = north + (south - north) * u;
            float bow = 2.25f + .76f * u + 4.25f * sinf(M_PI * u);
            float x = bow + (3.14f - bow) * v * v + curve * (.29f + 3.55f * (1.f - u) * (1.f - u));
            return m.at(.36f + sign * (x - inset), 1.12f + v * 32.6f - .86f * (1.f - v) * powf(1.f - u, 4.f),
                        z);
        };
        V facing = m.right * sign;
        for (int j = 0; j < rows; ++j) {
            for (int i = 0; i < strips; ++i) {
                V a = sail(i, j), b = sail(i + 1, j), c = sail(i + 1, j + .95f), d = sail(i, j + .95f);
                bool slot = j >= 34 && j < 39 && i >= 5 && i <= 13 && i % 2;
                bool open = j >= 40 && j <= 45 && i >= 5 && i <= 12 && (i - 5) % 3 < 2;
                V color = copper * (.972f + .012f * ((i * 13 + j * 5) % 6));
                if (!open)
                    m.quad(a, b, c, d, facing, slot ? trim : color, slot ? 0 : 41);
                if (slot) {
                    for (int k = 0; k < 4; ++k) {
                        float y = j + .24f * k;
                        m.quad(sail(i, y, -.026f), sail(i + 1, y, -.026f), sail(i + 1, y + .074f, -.026f),
                               sail(i, y + .074f, -.026f), facing, color);
                    }
                }
                m.quad(d, c, sail(i + 1, j + 1), sail(i, j + 1), facing, trim);
                if (open)
                    m.quad(d, c, sail(i + 1, j + .95f, .17f), sail(i, j + .95f, .17f), m.up, steel);
                if (j == 0)
                    m.quad(a, b, sail(i + 1, 0, .26f), sail(i, 0, .26f), -m.up, basalt);
            }
            for (int i : {0, strips}) {
                V n = i ? m.front : -m.front;
                m.quad(sail(i, j), sail(i, j + 1), sail(i, j + 1, .26f), sail(i, j, .26f), n, copper * .69f);
            }
        }
    }

    // Glazed south drum, vestibule and stainless entry frames.
    m.shaft(.17f, .14f, 5.17f, 22.7f, 5.14f, 4.52f, emerald * .77f, 24, 35);
    m.shaft(.17f, 22.8f, 5.17f, .18f, 4.69f, .023f, steel, 24, 9);
    for (int i = 1; i <= 7; ++i) {
        float y = i * 3.265f;
        ring(m.at(.17f, y, 5.17f), 5.f - .027f * y, 5.295f - .027f * y, .16f, 24, steel);
    }
    for (int i = -3; i <= 3; ++i) {
        float a = i * M_PI / 12;
        V ray = m.front * cosf(a) + m.right * sinf(a), w = simd_cross(m.up, ray) * .043f;
        V p = m.at(.17f, .21f, 5.17f) + 5.18f * ray, q = m.at(.17f, 22.83f, 5.17f) + 4.57f * ray;
        m.quad(p - w, p + w, q + w, q - w, ray, steel, 9);
    }
    m.box(0, .43f, 10.78f, 5.41f, 2.58f, 1.62f, trim, 35);
    m.box(0, 2.97f, 11.19f, 5.61f, .75f, 1.99f, basalt);
    m.inscription(@"THE BELL TOWER", 0, 3.34f, 11.21f, 4.65f, .368f, alloy);
    for (int i = -3; i <= 3; ++i)
        m.box(i * .89f, .46f, 10.86f, .068f, 2.52f, .115f, alloy, 9);
    for (float x : {-.136f, .136f})
        m.box(x, 1.24f, 10.95f, .039f, 1.f, .181f, alloy, 9);
}
} // namespace motor
