#pragma once
#include "motor_heritage.hpp"

namespace motor::quayStation {
constexpr V white{.927f, .92f, .892f}, zinc{.695f, .737f, .754f}, iron{.112f, .142f, .184f},
    charcoal{.195f, .218f, .24f}, cement{.63f, .61f, .561f}, teal{.215f, .365f, .392f},
    green{.022f, .672f, .392f}, blue{.079f, .328f, .615f}, amber{1, .659f, .104f};

// Keizo Ushio, Oushi Zokei, Mobius in Space (2009). Local study of the
// granite loop at OSM node 4148987763. A half-turn of the cut around the
// ring joins the two banks at the top. The kerf widens at each drill hole.
inline void sculpture(std::vector<float> &mesh, const World &world) {
    Masonry m{mesh,
              {58.59f, world.height(58.59f, -392.16f) + .109f, -392.16f},
              simd_normalize(V{.525f, 0, -.852f})};
    constexpr V granite{.522f, .526f, .533f}, rose{.922f, .898f, .871f}, red{.55f, .192f, .185f};
    constexpr float h = .723f, major = .705f, minor = .32f;
    auto foot = [&](float x, float z, float s) {
        return m.at(x * (1.105f - .102f * s), -.176f + (h + .176f) * s, z * (.675f - .105f * s));
    };
    for (float s : {-1.f, 1.f}) {
        m.quad(foot(s, -1, 0), foot(s, 1, 0), foot(s, 1, 1), foot(s, -1, 1), s * m.right, granite, 39);
        m.quad(foot(-1, s, 0), foot(1, s, 0), foot(1, s, 1), foot(-1, s, 1), s * m.front, granite, 39);
    }
    m.quad(foot(-1, -1, 1), foot(1, -1, 1), foot(1, 1, 1), foot(-1, 1, 1), m.up, granite, 39);
    m.box(-.682f, h, .489f, .412f, .013f, .255f, zinc * .81f, 9);
    V centre = m.at(0, h + major + minor - .029f, 0);
    constexpr int slices = 144, facets = 13;
    auto arc = [&](int i) { return m.right * sinf(i * 2.5f * rad) + m.up * cosf(i * 2.5f * rad); };
    auto gate = [&](int i) {
        float x = (i % 8 - 4) * .41f;
        float drill = std::max(0.f, 1.f - x * x);
        return .0215f + .058f * sqrtf(drill);
    };
    auto along = [&](int i, int j, int side) {
        float a = i * 1.25f * rad + (side + .5f) * float(M_PI);
        float margin = asinf(gate(i) / minor);
        a += margin + (float(M_PI) - 2.f * margin) * (j / float(facets));
        return centre + arc(i) * (major + minor * cosf(a)) + m.front * (minor * sinf(a));
    };
    auto tint = [&](float y, float noise) {
        return y + .18f * noise < 1.63f ? red * (.78f + .27f * noise) : rose;
    };
    for (int i = 0; i < slices; ++i) {
        for (int side = 0; side < 2; ++side) {
            V a = along(i, 0, side), b = along(i + 1, 0, side);
            m.quad(a, b, along(i + 1, facets, side), along(i, facets, side), along(i, facets, 1 - side) - a,
                   red * .61f, 39);
            for (int j = 1; j <= facets; ++j) {
                V c = along(i + 1, j, side), d = along(i, j, side);
                V out = a - centre - major * arc(i);
                float y = (a.y + b.y + c.y + d.y) * .25f - m.origin.y;
                float n = sinf(float(57 * i + 143 * j)) * sinf(float(37 * i + 58 * j));
                // The unworked granite sweeps over the front of the lower
                // rim from the inside on the left to the outside on the right.
                V color = tint(y, n);
                size_t first = mesh.size();
                m.quad(a, b, c, d, out, color, 39);
                constexpr Point uv[] = {{0, -1}, {1, -1}, {1, 0}, {1, 0}, {0, 0}, {0, -1}};
                for (size_t k = first; k < mesh.size(); k += 16) {
                    Point offset = uv[(k - first) / 16];
                    float across = j + offset.y - 6.5f - (i + offset.x - 72) * .21f;
                    float blend = side == 1 ? std::clamp(3.f - fabsf(across), 0.f, 1.f) : 0.f;
                    V albedo = color + (rose - color) * blend;
                    V p{mesh[k], mesh[k + 1], mesh[k + 2]};
                    V normal = simd_normalize(p - centre - major * arc(i + int(offset.x)));
                    for (int axis = 0; axis < 3; axis++) {
                        mesh[k + 4 + axis] = normal[axis];
                        mesh[k + 12 + axis] = albedo[axis];
                    }
                }
                // Shallow wine-red dimples continue past the rough lower edge.
                if (y > 1.53f && y < 2.07f && n > (y - 1.83f) * 2.f) {
                    V p = .25f * (a + b + c + d) + .004f * simd_normalize(out);
                    V u = .37f * (b - a), v = .22f * (d - a);
                    m.quad(p - u, p + v, p + u, p - v, out, red, 39);
                }
                a = d;
                b = c;
            }
        }
    }
}

// The long axis runs north along William St. The transverse arch terminates
// on a skew plane over the forecourt (way 502654479). Each pair of diagonal
// steel ribs meets over alternate columns along the glazed frontage.
inline void canopy(Masonry &m, std::vector<F4> &lights) {
    constexpr int spans = 10, pieces = 24;
    constexpr float spacing = 10.8f;
    auto end = [](int i, int j) {
        float t = j / float(pieces);
        return -5.8f + spacing * i + (i % 2 ? -1 : 1) * (t - .5f) * 9.f;
    };
    auto roof = [&](int i, int j) {
        float q = 2.f * j / pieces - 1;
        return m.at(end(i, j), 7.33f - 3.16f * q * q, -9.7f - 10.4f * q);
    };
    for (int i = 0; i <= spans; ++i) {
        for (int j = 0; j < pieces; ++j) {
            V a = roof(i, j), b = roof(i, j + 1), top = m.up * .105f;
            V web = m.up * .316f;
            if (i < spans) {
                V c = roof(i + 1, j + 1), d = roof(i + 1, j);
                m.quad(a, b, c, d, m.up, zinc);
                m.quad(a - web, b - web, c - web, d - web, -m.up, white);
                if (j == 0)
                    m.quad(a, d, d - web, a - web, m.front, zinc, 9);
                if (j == pieces - 1)
                    m.quad(b, c, c - web, b - web, -m.front, zinc, 9);
            }
            V u = m.right * (i == spans ? .205f : .118f);
            for (float s : {-1.f, 1.f}) {
                V l = a + u * s, r = b + u * s;
                m.quad(l + top, r + top, r - web, l - web, u * s, zinc, 9);
                m.quad(l - web, r - web, r - web * 1.66f, l - web * 1.66f, u * s, iron);
            }
            m.quad(a - u + top, b - u + top, b + u + top, a + u + top, m.up, zinc, 9);
            m.quad(a - u - web * 1.66f, b - u - web * 1.66f, b + u - web * 1.66f, a + u - web * 1.66f, -m.up,
                   iron);
        }
    }
    // Tapered concrete piers and the rectangular cantilevered aprons
    // cover the guardrail side of the station (3:09–3:16).
    for (int i = 0; i < 10; i++) {
        float x = 2.1f + i * 10.55f;
        for (float d : {-.33f, -19.14f}) {
            m.box(x, -1.2f, d + .26f, .57f, 5.44f, .53f, cement);
            m.box(x, 3.57f, d + .36f, .77f, .37f, .72f, iron, 9);
        }
        const float nose = i == 9 ? 2.29f : 2.96f;
        m.box(x - 2.46f, 3.79f, nose, 10.51f, .223f, nose - .39f, zinc);
        m.box(x - 2.46f, 3.64f, nose - .04f, 10.51f, .15f, nose - .45f, white);
        for (float u : {-.12f, .12f}) {
            V p = m.at(x + u, 2.89f, -.11f);
            m.quad(p, m.at(x + u, 3.69f, nose - .12f), m.at(x + u, 3.69f, -.11f), p, m.right * u, charcoal,
                   9);
        }
        V lamp = m.at(x - 2.4f, 3.62f, 1.52f);
        size_t begin = m.out.size();
        m.box(x - 2.4f, 3.6f, 1.65f, 1.51f, .044f, .26f, white, 14);
        for (size_t j = begin; j < m.out.size(); j += 16)
            m.out[j + 7] = 2.1f;
        if (!(i % 2))
            lights.push_back(F4{lamp.x, lamp.y, lamp.z, .76f});
    }
    // Clerestory, ticket concourse and suspended supports glimpsed through
    // the open end. Do not extrude a facade through the entrance stairs.
    for (float x : {83.f, 92.6f, 97.2f}) {
        for (float d : {-4.3f, -15.1f})
            m.shaft(x, -.57f, d, 6.92f, .069f, .068f, iron, 8);
        m.box(x, 3.27f, -1.2f, .14f, .185f, 17.25f, charcoal);
        m.box(x, 3.53f, -1.2f, .085f, .084f, 17.25f, iron);
    }
    // Dark tie running down the ridge and paired lamps at the arch.
    m.box(50, 6.87f, -9.63f, 104, .146f, .145f, iron);
    for (float d : {-2.8f, -6.4f, -13.f, -16.6f}) {
        float q = (d + 9.7f) / 10.4f;
        float y = 6.83f - 3.16f * q * q;
        float x = 101.76f + .43f * (9.7f + d) * -1.f;
        m.box(x, y - .39f, d + .421f, .214f, .49f, .842f, charcoal);
        size_t first = m.out.size();
        for (float offset : {-.181f, .181f})
            m.box(x + .025f, y - .404f, d + .105f + offset, .16f, .023f, .21f, white, 14);
        for (size_t j = first; j < m.out.size(); j += 16)
            m.out[j + 7] = 1.24f;
        V light = m.at(x, y - .43f, d);
        lights.push_back(F4{light.x, light.y, light.z, 1.34f});
    }
    for (int i = 0; i < 49; ++i) {
        float x = 1.76f + i * 1.71f;
        float h = i < 41 ? 2.35f : 3.96f;
        m.panel(x, -.82f, -.63f, 1.71f, h + .82f, teal, 33);
        m.box(x - .855f, -.82f, -.568f, .075f, h + .87f, .15f, i < 41 ? zinc : iron, 9);
        m.panel(x, h - .16f, -.613f, 1.71f, .12f, zinc);
        if (i >= 41)
            m.panel(x, 1.06f, -.614f, 1.71f, .041f, white);
    }
    m.box(34.f, 3.01f, -3.52f, 75, .34f, 15.1f, charcoal, 9);
    m.panel(37, -.73f, -4.06f, 74, 3.81f, zinc * .56f, 24);
    for (float y : {0.18f, .49f})
        m.box(33, y, 2.52f, 77, .142f, .151f, zinc, 9);
    for (int i = 0; i <= 26; i++)
        m.box(-4.f + i * 2.87f, -1.1f, 2.41f, .122f, 1.74f, .11f, charcoal, 9);
}

// Ticket booths, gates and displays are set well behind the open plaza.
inline void concourse(Masonry &m, std::vector<F4> &lights) {
    Masonry hall{m.out, m.at(95, 0, -9.7f), m.right};
    hall.box(0, -.91f, -9.41f, 19.4f, 4.49f, .92f, charcoal);
    for (int i = 0; i < 11; i++) {
        float x = (i - 5) * 1.62f;
        hall.panel(x, -.81f, -9.34f, 1.591f, 3.93f, teal, 33);
        hall.panel(x, 1.29f, -9.33f, 1.591f, .071f, zinc);
    }
    hall.box(0, 3.01f, .24f, 17.9f, .34f, 1.66f, iron);
    hall.box(0, 3.34f, .266f, 18.1f, .066f, 1.82f, zinc, 9);
    hall.panel(0, 2.71f, .252f, 1.87f, .319f, green);
    hall.inscription(@"Elizabeth Quay", 0, 2.863f, .263f, 1.75f, .138f, white);
    for (int i = -6; i <= 6; i++) {
        hall.box(1.04f * i, -.64f, -4.29f, .041f, 3.75f, .089f, zinc, 9);
        hall.panel(1.04f * i, .13f, -4.23f, .97f, 2.43f, teal, 33);
    }
    for (float side : {-1.f, 1.f}) {
        float x = side * 6.76f;
        hall.box(x, -1, .09f, 4.07f, 4.04f, 4.75f, cement);
        hall.box(x, 1.01f, .119f, 3.76f, 1.62f, .041f, teal, 33);
        hall.box(x, .94f, .334f, 3.81f, .115f, .33f, iron, 9);
        for (int i = -1; i <= 1; i++)
            hall.panel(x + i * .94f, 1.03f, .139f, .061f, 1.59f, charcoal);
        // Backlit departure boards.
        x = side * 2.65f;
        hall.box(x, 2.53f, .321f, 3.16f, .723f, .153f, iron);
        size_t start = hall.out.size();
        for (int j = 0; j < 3; j++)
            for (int k = 0; k < 16; k++)
                if (k % 5 != j && k != 12)
                    hall.panel(x + .184f * (k - 7.5f), 2.677f + .198f * j, .33f, .132f, .067f, amber, 14);
        for (size_t k = start; k < hall.out.size(); k += 16)
            hall.out[k + 7] = 1.35f;
        V lamp = hall.at(x, 2.94f, .39f);
        lights.push_back(F4{lamp.x, lamp.y, lamp.z, .67f});
    }
    for (int i = -4; i <= 4; i++) {
        float x = i * 1.04f;
        hall.box(x, -.52f, 1.72f, .28f, 1.66f, 1.45f, zinc, 9);
        hall.box(x, 1.14f, 1.67f, .27f, .113f, 1.3f, iron);
        hall.panel(x, .65f, 1.733f, .251f, .312f, i > 0 ? green : V{.826f, .082f, .053f});
        if (i != 4)
            hall.panel(x + .52f, .38f, 1.05f, .721f, .67f, teal, 33);
    }
    for (float d : {-8.f, -10.75f}) {
        for (float x : {105.6f, 108.6f, 111.6f})
            m.shaft(x, -.34f, d, 1.4f, .038f, .038f, zinc, 8, 9);
        m.box(108.6f, 1.014f, d + .034f, 6.15f, .075f, .068f, zinc, 9);
    }
    // A glazed link and soffit carry the eye towards the busport.
    m.box(87, 3.26f, -19.8f, 54.1f, .271f, 4.33f, zinc);
    m.box(107.4f, 3.27f, -20.1f, 8.8f, .32f, 21.4f, zinc);
    for (int j = 0; j < 5; j++)
        m.box(109.6f, -1.f, -20.35f - j * 5.1f, .26f, 4.38f, .26f, iron);
    m.box(103, -.99f, -19.67f, 5.43f, 4.37f, 3.68f, cement);
    m.panel(103, .03f, -19.63f, 5.15f, 2.63f, teal, 24);
    m.panel(81, -.65f, -20.3f, 33.86f, 3.8f, iron, 24);
    for (int i = 0; i < 16; i++)
        m.box(64.1f + 2.24f * i, -.58f, -20.17f, .085f, 3.88f, .162f, zinc, 9);
}

// Two glass-block plant rooms flank the approach from Mounts Bay Road.
inline void enclosure(Masonry &m, float width, float depth) {
    for (int i = 0; i < 4; i++) {
        float w = i % 2 ? depth : width, d = i % 2 ? width : depth;
        Masonry face{m.out, m.origin, (i % 2 ? m.right : m.front) * (i < 2 ? 1.f : -1.f)};
        int n = int(roundf(w / .157f));
        face.panel(0, -.5f, d * .5f, w, 3.66f, V{.451f, .559f, .596f}, 9);
        for (int k = 0; k <= n; k++)
            face.panel(w * (k / float(n) - .5f), -.32f, d * .5f + .012f, .024f, 3.5f, zinc);
        for (int k = 0; k <= 16; k++)
            face.panel(0, k * .197f, d * .5f + .024f, w, .021f, zinc);
        face.box(-w * .31f, -.4f, d * .5f + .057f, .662f, 3.58f, .079f, zinc, 9);
        face.panel(-w * .31f, 1.17f, d * .5f + .068f, .32f, .115f, white);
    }
    m.box(0, 3.143f, depth * .5f + .077f, width + .154f, .19f, depth + .154f, zinc, 9);
}

inline void forecourt(Masonry &m, const World &world) {
    auto ground = [&](float x, float d) {
        V p = m.at(x, 0, d);
        p.y = world.height(p.x, p.z) + .114f;
        return p;
    };
    // Align the dark paving courses and steel bollards with the kerb.
    auto edge = [](float x) { return -.31f - .29f * (x - 108.f); };
    auto paving = [&](float x, float d) { return ground(x, edge(x) + d); };
    size_t plaza = m.out.size();
    for (int i = 0; i < 16; i++) {
        float x = 94.f + 2.5f * i;
        for (int j = 0; j < 9; j++) {
            float d = -2.4f - j * 2.6f;
            m.quad(paving(x, d), paving(x + 2.5f, d), paving(x + 2.5f, d + 2.6f), paving(x, d + 2.6f), m.up,
                   V{.692f, .60f, .555f}, 34);
        }
        if (i % 3 == 1) {
            V u = m.up * .011f;
            for (int j = 0; j < 9; j++) {
                float d = -2.4f - j * 2.6f;
                m.quad(paving(x, d) + u, paving(x + .42f, d) + u, paving(x + .42f, d + 2.6f) + u,
                       paving(x, d + 2.6f) + u, m.up, charcoal, 34);
            }
        }
    }
    for (size_t j = plaza; j < m.out.size(); j += 16) {
        V v{m.out[j], 0, m.out[j + 2]};
        m.out[j + 8] = simd_dot(v, m.right);
        m.out[j + 9] = simd_dot(v, m.front);
    }
    for (int i = 0; i < 26; i++) {
        float x = 92.2f + i * 1.564f;
        V p = paving(x, -.35f);
        if (world.onRoad(p.x, p.z, .38f))
            continue;
        Masonry post{m.out, p, m.front};
        post.shaft(0, -.21f, 0, 1.19f, .087f, .087f, zinc, 10, 9);
        post.shaft(0, .98f, 0, .027f, .087f, .087f, iron, 10);
        post.shaft(0, 1.007f, 0, .006f, .087f, .0001f, zinc, 10, 9);
    }
    V street = simd_normalize(m.front + .29f * m.right);
    Masonry a{m.out, paving(121.5f, -2.5f), street};
    Masonry b{m.out, paving(118.5f, -14.53f), street};
    enclosure(a, 7.74f, 2.52f);
    enclosure(b, 4.63f, 2.15f);
    for (float x : {117.6f, 123.2f, 128.8f}) {
        Masonry bench{m.out, paving(x, -16.98f), street};
        bench.box(0, -.28f, .42f, 2.9f, .658f, .84f, cement, 39);
        bench.box(0, .378f, .44f, 2.96f, .102f, .88f, zinc, 9);
    }
    // Green vertical station marker and adjoining tourist map.
    Masonry sign{m.out, paving(131.5f, -5.8f), simd_normalize(m.front * .66f + m.right)};
    sign.box(0, -.34f, .16f, 1.33f, 5.96f, .317f, green);
    sign.panel(0, 4.054f, .172f, 1.31f, .043f, white);
    // The operator's name stays off the model: the timetable's terms keep it out of products that use the data.
    sign.inscription(@"Trains", 0, 4.45f, .182f, 1.07f, .117f, white);
    Masonry vert{m.out, sign.at(.43f, 2.f, .177f), sign.front, -sign.right};
    vert.inscription(@"Elizabeth Quay", 0, 0, 0, 3.22f, .235f, white);
    vert.inscription(@"Yanchep / Mandurah Lines", 0, -.196f, 0, 3.22f, .112f, white);
    auto disc = [&](V p, float r, V tint) {
        auto q = [&](int k) {
            return p + r * (sign.up * cosf(k * 15 * rad) + sign.right * sinf(k * 15 * rad));
        };
        for (int i = 0; i < 24; i++)
            sign.quad(p, q(i), q(i + 1), p, sign.front, tint);
    };
    disc(sign.at(0, 5.11f, .177f), .244f, white);
    disc(sign.at(-.245f, 2.137f, .177f), .365f, white);
    disc(sign.at(-.245f, 2.137f, .185f), .339f, green);
    sign.inscription(@"T", -.245f, 2.137f, .202f, .45f, .43f, white);
    Masonry info{m.out, paving(129.7f, -8.26f), sign.front};
    info.box(0, -.29f, .148f, .481f, 3.08f, .299f, iron);
    info.panel(0, 2.21f, .16f, .48f, .58f, {.95f, .132f, .052f});
    info.inscription(@"i", 0, 2.493f, .169f, .163f, .38f, white);
    info.panel(0, .66f, .16f, .421f, .69f, white);
    for (int j = 0; j < 6; j++)
        info.panel(0, 1.449f + .116f * j, .16f, .366f, .028f, zinc);
    sculpture(m.out, world);
}

// The blue horizontal spandrels on the offices opposite The Esplanade
// (3:00). The measured corners remain on the existing aerial shell.
inline void officeWall(std::vector<float> &mesh, V a, V b, int bays, bool logo) {
    Masonry m{mesh, .5f * (a + b), simd_normalize(simd_cross(b - a, V{0, 1, 0}))};
    float w = simd_distance(a, b);
    m.box(0, 6, .18f, w, 29.63f, .24f, iron);
    m.panel(0, 7, .226f, w, 5.62f, iron, 24);
    for (int i = 0; i < 6; i++) {
        float y = 12.61f + i * 3.89f;
        m.panel(0, y, .21f, w, 1.55f, {.177f, .227f, .293f}, 9);
        m.panel(0, y + 1.55f, .214f, w, 2.34f, {.342f, .552f, .684f}, 33);
    }
    for (int i = 0; i <= bays; i++)
        m.box(w * (float(i) / bays - .5f), 8, .25f, .049f, 27.72f, .148f, iron, 9);
    for (int i = 0; i <= 6; i++)
        m.box(0, 12.61f + 3.89f * i, .232f, w, .074f, .061f, iron, 9);
    m.box(0, 35.97f, 1.65f, w + 1.96f, .38f, 4.8f, zinc, 9);
    m.box(0, 12.47f, 2.04f, w + .44f, .16f, 2.5f, zinc, 9);
    if (!logo)
        return;
    m.inscription(@"EY", -16.42f, 30.77f, .376f, 3.06f, 1.38f, white);
    V tip = m.at(-15.f, 30.16f, .365f);
    m.quad(tip, m.at(-10, 30.79f, .365f), m.at(-10, 31.99f, .365f), tip, m.front, amber);
}

inline void build(std::vector<float> &mesh, const World &world, std::vector<F4> &lights) {
    const auto start = mesh.size(), lamps = lights.size();
    Masonry m{
        mesh, {13.523f, world.height(13.523f, -290.731f), -290.731f}, simd_normalize(V{.8918f, 0, .4524f})};
    canopy(m, lights);
    concourse(m, lights);
    // Shear the long roof and glazing with the surveyed street grade.
    float slope = (world.height(58.48f, -379.35f) - m.origin.y) / 99.37f;
    V grade = m.right * slope - .024f * m.front;
    auto rise = [&](float x, float z) { return grade.x * (x - m.origin.x) + grade.z * (z - m.origin.z); };
    for (size_t k = start; k < mesh.size(); k += 16) {
        mesh[k + 1] += rise(mesh[k], mesh[k + 2]);
        V n{mesh[k + 4], mesh[k + 5], mesh[k + 6]};
        n = simd_normalize(n - grade * n.y);
        for (int i = 0; i < 3; i++)
            mesh[k + 4 + i] = n[i];
    }
    for (size_t i = lamps; i < lights.size(); i++)
        lights[i].y += rise(lights[i].x, lights[i].z);
    forecourt(m, world);
    V corner{11.5952f, 0, -428.9225f};
    officeWall(mesh, V{-1.6443f, 0, -392.4619f}, corner, 27, true);
    officeWall(mesh, corner, V{-57.1536f, 0, -453.6732f}, 51, false);
}
} // namespace motor::quayStation
