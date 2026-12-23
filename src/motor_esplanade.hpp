#pragma once
#include "motor_heritage.hpp"
#include "motor_river_signs.hpp"
#include "motor_riverside.hpp"
#include "motor_furniture.hpp"
#include "motor_station.hpp"
#include <array>

namespace motor {
// Way 502654479 includes underground platforms. The aerial mesh extrudes
// their footprint into a 26 m block. Remove only that shell and roof plant.
inline bool stationShell(const float *p) {
    if (p[0] < -10 || p[0] > 59 || p[2] < -400 || p[2] > -288 || (p[3] != 0 && p[3] != 2 && p[3] != 4))
        return false;
    for (int i = 0; i < 48; i += 16) {
        float x = p[i] - 13.523f, z = p[i + 2] + 290.731f;
        float u = .4524f * x - .8918f * z, d = .8918f * x + .4524f * z;
        if (u < -12.6f || u > 112.f || d < -20.6f || d > .07f || p[i + 1] < 3 || p[i + 1] > 29.1f)
            return false;
    }
    return true;
}

namespace esplanadeDetail {
constexpr V silver{.748f, .782f, .79f}, white{.942f, .94f, .898f}, black{.096f, .108f, .113f};
constexpr V green{.038f, .377f, .261f}, blue{.085f, .293f, .54f}, glass{.275f, .39f, .456f};
constexpr V steel{.343f, .351f, .362f}, bone{.809f, .792f, .725f}, rust{.59f, .339f, .254f};

inline void glaze(Masonry &m, float x, float y, float z, float w, float h, float pitch, V tint = glass) {
    size_t k = m.out.size();
    m.panel(x, y, z, w, h, tint, 32);
    for (; k < m.out.size(); k += 16) {
        m.out[k + 7] = pitch;
        m.out[k + 9] -= y;
        m.out[k + 15] = h;
    }
}

// One The Esplanade, facing Barrack Street at 2:14–2:22. The corner of
// way 1134731945 describes the recessed footprint. The three glazed levels
// and the projecting brow sweep past the two recesses on one longer arc.
inline void chevronPodium(Masonry &site, std::vector<F4> &lights) {
    struct Edge {
        V p, normal;
        V at(float y, float offset) const { return p + V{0, y, 0} + normal * offset; }
    };
    std::vector<Edge> edge;
    auto corner = [&](float x, float z, float r, int count, float start) {
        for (int i = 0; i <= count; i++) {
            float a = (start + 90.f * i / count) * rad;
            V n = site.right * sin(a) + site.front * cos(a);
            edge.push_back({site.at(x, 0, z) + r * n, n});
        }
    };
    edge.push_back({site.at(4.85f, 0, -51.5f), -site.right});
    edge.push_back({site.at(.7f, 0, -36.f), -site.right});
    corner(7.5f, -22.6f, 8.3f, 9, -90);
    corner(23.5f, -18.1f, 3.8f, 4, 0);
    edge.push_back({site.at(22.f, 0, -33.f), site.right});
    riverside::Planting plants{{site.out}};
    constexpr V pearl{1.095f, 1.095f, 1.065f}, mist{.338f, .496f, .56f};
    for (size_t i = 1; i < edge.size(); ++i) {
        Edge a = edge[i - 1], b = edge[i];
        V n = simd_normalize(a.normal + b.normal);
        float w = simd_distance(a.p, b.p);
        int bays = std::max(1, int(roundf(w / 1.44f)));
        Masonry m{site.out, a.p, simd_normalize(simd_cross(b.p - a.p, site.up))};
        // The same mitred section wraps the corners, including soffits.
        auto strip = [&](float y, float d, float top, float end, V c, int mat = 0) {
            V normal = y == top ? (d > end ? m.up : -m.up) : n;
            m.quad(a.at(y, d), b.at(y, d), b.at(top, end), a.at(top, end), normal, c, mat);
        };
        strip(-.38f, 0, 3.64f, 0, V{.31f, .355f, .353f}, 24);
        strip(.04f, .045f, .29f, .045f, steel, 9);
        strip(2.82f, .047f, 2.89f, .047f, black, 9);
        strip(3.64f, -.04f, 3.64f, 1.75f, bone);
        strip(3.64f, 1.75f, 3.8f, 1.75f, pearl);
        strip(3.8f, 1.75f, 3.8f, .25f, steel);
        strip(3.8f, .25f, 5.67f, .25f, V{.192f, .241f, .259f}, 33);
        strip(4.49f, .32f, 4.55f, .32f, silver, 9);
        strip(5.67f, .25f, 5.67f, .63f, steel);
        strip(6.69f, .63f, 6.69f, .34f, steel);
        // The tall white return at the end of the east ribbon.
        bool endWall = i >= edge.size() - 3;
        strip(6.69f, .34f, 10.03f, .34f, endWall ? pearl : mist, endWall ? 0 : 33);
        strip(10.03f, .34f, 10.03f, .63f, black);
        strip(12.66f, .63f, 12.66f, -.12f, pearl);
        strip(11.83f, -.12f, 12.66f, -.12f, bone);
        V centre = site.at(13, 11.83f, -27);
        m.quad(a.at(11.83f, -.12f), b.at(11.83f, -.12f), centre, a.at(11.83f, -.12f), m.up, steel);
        for (int k = 0; k < bays; k++) {
            float t = float(k) / bays;
            V p = a.p + t * (b.p - a.p);
            V normal = a.normal + t * (b.normal - a.normal);
            Masonry post{site.out, p, simd_normalize(normal)};
            post.box(0, -.13f, .066f, .072f, 3.77f, .128f, black, 9);
            post.box(0, 3.81f, .317f, .052f, 1.86f, .124f, silver, 9);
            if (!endWall)
                post.box(0, 6.69f, .376f, .038f, 3.34f, .109f, black, 9);
            if (!(k % 2)) {
                V light = p + (b.p - a.p) * (.5f / bays) + 1.02f * normal;
                Masonry lamp{site.out, light, post.front};
                size_t start = site.out.size();
                lamp.box(0, 3.618f, .082f, .147f, .024f, .164f, {1, .866f, .692f}, 14);
                for (size_t j = start; j < site.out.size(); j += 16)
                    site.out[j + 7] = 2.13f;
                if (i % 3 == 0 && k % 6 == 0)
                    lights.push_back(F4{light.x, light.y + 3.5f, light.z, .45f});
            }
        }
        // Folded ceramic blades catch light along the white ribbons.
        for (int j = 0; j < 4 * bays; j++) {
            auto fold = [&](float u, float d) {
                float t = (j + u) / (4 * bays);
                return a.at(0, d) * (1 - t) + b.at(0, d) * t;
            };
            V p = fold(0, .63f), q = fold(.47f, .679f), r = fold(1, .63f);
            for (auto band : {Point{5.67f, 6.69f}, Point{10.03f, 12.66f}}) {
                V low = m.up * band.x, high = m.up * band.y;
                m.quad(p + low, q + low, q + high, p + high, n, pearl);
                m.quad(q + low, r + low, r + high, q + high, n, white);
            }
        }
        if (i <= 2 || i == edge.size() - 1)
            continue;
        // A low continuous raised garden wraps the street side. The
        // rooftop planting is set behind the coping and catches the sun.
        strip(-.34f, 3.39f, .61f, 3.39f, pearl);
        strip(.61f, 3.39f, .61f, 3.22f, white);
        strip(.61f, 3.22f, .61f, 1.83f, V{.212f, .167f, .121f});
        strip(.61f, 1.83f, .61f, 1.68f, white);
        strip(.61f, 1.68f, -.34f, 1.68f, steel);
        if (i == 3 || i == edge.size() - 2) {
            Edge end = i == 3 ? a : b;
            m.quad(end.at(-.34f, 3.39f), end.at(.61f, 3.39f), end.at(.61f, 1.68f), end.at(-.34f, 1.68f),
                   m.right * (i == 3 ? -1 : 1), pearl);
        }
        int count = int(ceilf(simd_distance(a.at(0, 2.55f), b.at(0, 2.55f)) / .595f));
        for (int k = 0; k < count; ++k) {
            float t = (k + .5f) / count;
            auto bed = [&](float y, float d) { return a.at(y, d) * (1 - t) + b.at(y, d) * t; };
            float offset = 2.18f + .66f * plants.random();
            float size = .57f + .51f * plants.random();
            plants.shrub(bed(.55f, offset), .62f, size, V{.252f, .39f, .19f} * size, 25);
            if (k % 3 == 0)
                plants.shrub(bed(11.78f, -1.6f), 1.29f, 1.59f + 1.28f * plants.random(), {.34f, .43f, .21f},
                             45);
        }
    }
}

// The survey's young magnolia line overlaps the driving mesh slightly.
// Keep the spacing, set the trunks just inside the footpath and add the
// larger shade trees at the northern end of the plaza.
using TreeModels = std::array<std::vector<float>, 5>;
inline void chevronGarden(Masonry &site, const World &world, TreeModels *trees) {
    auto ground = [&](float x, float d) {
        V p = site.at(x, 0, d);
        p.y = world.height(p.x, p.z) + .055f;
        return p;
    };
    auto tree = [&](float x, float d, int model, float scale) {
        V p = ground(x, d);
        if (!trees || world.onRoad(p.x, p.z, .48f) || world.blocked(p.x, p.z))
            return;
        auto &group = (*trees)[model];
        group.insert(group.end(), {p.x, p.y - .091f, p.z, scale, 2.17f * x, .938f, 1.02f, .92f});
    };
    // Leave the first two bays clear for the bicycle sign and bench.
    for (int i = 0; i < 3; ++i) {
        float x = 28.03f + i * 8.03f;
        V p = ground(x, -6.42f);
        Masonry pit{site.out, p, site.front};
        pit.box(0, -.168f, .62f, 1.92f, .273f, 1.24f, bone);
        pit.box(0, .105f, .516f, 1.71f, .026f, 1.032f, {.278f, .204f, .152f});
        tree(x, -6.42f, 2, .31f + .02f * i);
    }
    for (float x : {23.1f, 53.8f, 56.4f})
        furniture(site.out, 6, ground(x, -6.71f), -site.front);
    riverside::Planting beds{{site.out}};
    for (float x : {36.f, 46.5f, 55.f, 63.f, 71.f}) {
        float d = x < 41 ? -13.8f : -16.1f;
        V p = ground(x, d);
        Masonry box{site.out, p, site.front};
        box.box(0, -.25f, 2.17f, 7.5f, .89f, 4.34f, rust * .66f);
        box.box(0, .64f, 2.23f, 7.61f, .109f, 4.46f, rust);
        box.box(0, .749f, 2.022f, 7.27f, .029f, 4.044f, {.232f, .186f, .123f});
        for (int k = 0; k < 9; ++k)
            beds.shrub(box.at((k - 4) * .75f, .743f, 1.14f), .73f, .46f + .39f * beds.random(),
                       {.254f, .331f, .133f}, 23);
        tree(x, d, 2, x < 41 ? .58f : .862f);
    }
    tree(74.4f, -8.6f, 0, 1.23f);
    tree(78.3f, -32.f, 0, 1.04f);
    // Yellow post and black-on-white bicycle lane plate (2:19).
    Masonry sign{site.out, ground(21.1f, -6.14f), -site.right};
    sign.shaft(0, -.15f, 0, 2.97f, .037f, .036f, {.963f, .65f, .136f});
    sign.box(0, 2.22f, .053f, .535f, .694f, .057f, white);
    sign.inscription(@"LANE", 0, 2.357f, .063f, .441f, .141f, black);
    auto line = [&](Point a, Point b) {
        V p = sign.at(a.x, a.y, .065f), q = sign.at(b.x, b.y, .065f);
        V side = .011f * simd_normalize(simd_cross(q - p, sign.front));
        sign.quad(p - side, q - side, q + side, p + side, sign.front, black);
    };
    for (float x : {-.127f, .127f}) {
        auto edge = [&](int i) {
            return Point{x, 2.608f} + .086f * Point{cos(i * 30 * rad), sin(i * 30 * rad)};
        };
        for (int i = 0; i < 12; i++)
            line(edge(i), edge(i + 1));
    }
    constexpr Point bike[] = {{.127f, 2.608f}, {.057f, 2.806f},  {.118f, 2.806f},  {.077f, 2.75f},
                              {-.06f, 2.75f},  {-.127f, 2.608f}, {-.012f, 2.608f}, {.077f, 2.75f}};
    for (size_t i = 1; i < std::size(bike); i++)
        line(bike[i - 1], bike[i]);
    line(Point{-.012f, 2.608f}, Point{-.077f, 2.79f});
    line(Point{-.112f, 2.79f}, Point{-.048f, 2.79f});
}

inline void chevron(std::vector<float> &mesh, const World &world, std::vector<F4> &lights,
                    TreeModels *trees) {
    Masonry site{
        mesh, {353.8f, world.height(353.8f, -245.59f), -245.59f}, simd_normalize(V{.936f, 0, .353f})};
    chevronPodium(site, lights);
    chevronGarden(site, world, trees);

    // Extend the slender blades around the full river-facing elevation of
    // way 1134731944. The original aerial shell supplies the office glazing.
    constexpr Point tower[] = {
        {305.16f, -293.48f}, {311.61f, -292.34f}, {314.62f, -290.76f}, {319.64f, -287.21f},
        {343.02f, -283.49f}, {346.16f, -283.78f}, {347.46f, -284.92f}, {348.18f, -288.2f},
        {347.17f, -309.76f}, {348.75f, -313.04f}, {353.19f, -318.32f}, {354.25f, -320.31f},
        {354.63f, -322.46f}, {353.77f, -325.61f}, {352.31f, -326.98f}, {331.02f, -332.44f},
        {318.46f, -337.68f}, {302.12f, -345.94f}, {299.89f, -345.66f}, {297.4f, -343.98f}};
    for (size_t i = 1; i < std::size(tower); i++) {
        Point mid = (tower[i] + tower[i - 1]) * .5f;
        float w = simd_distance(tower[i], tower[i - 1]);
        Point n = left((tower[i - 1] - tower[i]) / w);
        Masonry m{mesh, {mid.x, 0, mid.y}, {n.x, 0, n.y}};
        int count = std::max(1, int(roundf(w / 1.52f)));
        float pitch = w / count;
        // Mitred joints keep the awning continuous around the corners.
        auto join = [&](size_t j) {
            if (!j || j + 1 == std::size(tower))
                return m.front;
            Point a = left(simd_normalize(tower[j - 1] - tower[j]));
            Point b = left(simd_normalize(tower[j] - tower[j + 1]));
            Point v = (a + b) / (1 + simd_dot(a, b));
            return V{v.x, 0, v.y};
        };
        V a = join(i - 1), b = join(i);
        auto band = [&](float y, float d, float h, float e, V facing, V tint, int mat = 0) {
            V p = m.at(-.5f * w, y, 0) + a * d, q = m.at(.5f * w, y, 0) + b * d;
            m.quad(p, q, q + m.up * h + b * (e - d), p + m.up * h + a * (e - d), facing, tint, mat);
        };
        band(1.93f, .51f, 5.2f, .51f, m.front, V{.217f, .297f, .344f}, 33);
        band(7.13f, 0, 0, 2.13f, -m.up, bone);
        band(7.13f, 2.13f, .24f, 2.13f, m.front, white);
        band(7.37f, 2.13f, 0, .69f, m.up, steel);
        band(7.37f, .69f, .526f, .69f, m.front, silver, 9);
        band(7.896f, .69f, 0, 0, m.up, steel);
        for (int k = 0; k < count; ++k) {
            float x = -.5f * w + (k + .5f) * pitch;
            m.box(x, 7.89f, .565f, .139f, 125.1f, .61f, silver, 9);
            m.panel(x, 7.89f, .577f, .146f, 125.1f, white * 1.15f);
            m.box(x, 2.f, .705f, .104f, 5.14f, .27f, silver, 9);
        }
    }
    // The heritage arcade across The Esplanade. Way 147649574.
    Masonry a{
        mesh, {278.47f, world.height(278.47f, -386.55f), -386.55f}, simd_normalize(V{-.358f, 0, .934f})};
    a.box(0, -.64f, .26f, 9.77f, 14.25f, .41f, a.stone);
    for (int i = -1; i <= 1; i++) {
        a.window(3.12f * i, -.16f, 1.18f, 2.96f, .31f, a.cream, true);
        for (float y : {5.17f, 9.14f})
            a.window(3.12f * i, y, .86f, 2.61f, .31f, a.cream, false);
    }
    for (float y : {4.62f, 8.56f, 12.81f})
        a.box(0, y, .58f, 9.93f, .27f, .39f, a.cream);
}

// Chancery House, 30 The Esplanade (2:44–2:49, City heritage record 4336).
// The entrance lies on the short chamfer of way 147699179. Wrap the
// retained stonework and the later office grid around the same three faces.
inline void howard(std::vector<float> &mesh, const World &world) {
    const float datum = world.height(184.36f, -425.27f);
    const V corner[] = {{159.8751f, datum, -434.6777f},
                        {184.3601f, datum, -425.2742f},
                        {186.9777f, datum, -426.3720f},
                        {198.1949f, datum, -455.3143f}};
    constexpr V ashlar{.809f, .734f, .617f}, limestone{.947f, .871f, .752f}, render{.855f, .825f, .768f};
    auto normal = [&](int i) { return simd_normalize(simd_cross(corner[i + 1] - corner[i], V{0, 1, 0})); };
    for (int i = 0; i < 3; ++i) {
        const bool entry = i == 1;
        V a = corner[i], b = corner[i + 1];
        Masonry m{mesh, (a + b) * .5f, normal(i)};
        float w = simd_distance(a, b);
        auto join = [&](int j) {
            if (j == 0 || j == 3)
                return m.front;
            V l = normal(j - 1), r = normal(j);
            return (l + r) / (1.f + simd_dot(l, r));
        };
        V l = join(i), r = join(i + 1);
        auto band = [&](float y, float d, float top, float depth, V color, int mat = 0) {
            V n = y != top ? m.front : d > depth ? m.up : -m.up;
            m.quad(a + l * d + m.up * y, b + r * d + m.up * y, b + r * depth + m.up * top,
                   a + l * depth + m.up * top, n, color, mat);
        };
        // Howard Street's mapped edge touches the wall. Keep the ground
        // storey flush and project the stone string courses overhead.
        band(-.61f, .023f, 4.39f, .023f, ashlar, 36);
        band(4.39f, .098f, 16.72f, .098f, ashlar, 36);
        band(16.72f, .036f, 56.04f - datum, .036f, render);
        for (int j = 1; j < 11; j++)
            band(.396f * j, .034f, .396f * j + .023f, .034f, ashlar * .59f);
        for (float y : {4.39f, 8.47f, 15.43f, 16.72f}) {
            float d = y > 15.f ? .549f : .407f;
            band(y, .017f, y, d - .151f, ashlar);
            band(y, d - .151f, y + .144f, d - .099f, limestone);
            band(y + .144f, d - .099f, y + .166f, d, ashlar);
            band(y + .166f, d, y + .263f, d, limestone);
            band(y + .263f, d, y + .263f, .018f, ashlar);
        }
        int bays = entry ? 1 : i == 0 ? 11 : 13;
        float pitch = w / bays;
        for (int j = 0; j < bays; j++) {
            float x = (j + .5f) * pitch - w * .5f;
            bool arch = entry || j == 0 || j == bays - 1;
            // Ground-level round heads and the deep splayed portal.
            if (entry) {
                m.panel(0, -.16f, .054f, 1.96f, 4.17f, black, 33);
                m.panel(0, 3.29f, .065f, 1.99f, .067f, steel, 9);
                m.panel(0, .035f, .062f, .051f, 3.27f, steel, 9);
                for (float side : {-1.f, 1.f})
                    m.box(side * 1.132f, -.16f, .104f, .263f, 4.28f, .097f, limestone);
                m.box(0, 4.01f, .38f, 2.75f, .218f, .369f, limestone);
            } else {
                float h = arch ? 1.41f : 2.06f;
                m.panel(x, 1.65f, .049f, 1.21f, h, m.pane, 3);
                if (arch)
                    m.arch(x, 1.65f + h, .096f, .605f, .155f, .047f, limestone);
                m.panel(x, 1.544f, .071f, 1.53f, .112f, limestone);
                m.panel(x, 1.65f, .072f, .04f, h, black, 9);
            }
            float radius = entry ? .788f : .629f;
            m.window(x, 5.18f, radius, 2.68f, .128f, limestone, false);
            m.window(x, 9.27f, radius, 2.12f, .128f, limestone, false);
            m.window(x, 12.38f, radius, arch ? 1.81f : 2.41f, .128f, limestone, arch);
            if (arch) {
                for (float s : {-1.f, 1.f}) {
                    float u = x + s * (radius + .32f);
                    m.box(u, 4.66f, .308f, .217f, 10.72f, .22f, ashlar);
                    for (float y : {4.73f, 8.15f, 8.92f, 14.05f, 15.12f})
                        m.box(u, y, .374f, .376f, .164f, .29f, limestone);
                }
            }
            m.box(x, 15.84f, .175f, 1.91f, .73f, .097f, limestone);
            m.panel(x, 15.92f, .189f, 1.73f, .556f, ashlar);
            m.panel(x, 15.996f, .203f, 1.57f, .404f, render);
        }
        // Paired panes alternate with wider openings on the extension.
        float height = (55.79f - datum - 17.f) / 9;
        for (int j = 0; j < bays;) {
            int n = (!entry && j % 3 == 1 && j + 1 < bays) ? 2 : 1;
            float x = (j + n * .5f) * pitch - w * .5f;
            for (int k = 0; k < 9; k++) {
                float y = 17.38f + k * height;
                m.panel(x, y, .072f, n * pitch - .44f, height - .872f, {.156f, .214f, .283f}, 33);
                m.box(x, y - .11f, .173f, n * pitch - .34f, .111f, .154f, render);
                if (n == 2)
                    m.panel(x, y, .091f, .047f, height - .872f, steel, 9);
            }
            m.box(x - n * pitch * .5f + .118f, 17, .182f, .219f, height * 9, .171f, render);
            j += n;
        }
    }
}

// The Quadrant (2:56–3:02). The generic brown office texture obscures
// both the blue vertical fins and the garden terrace below the glass.
inline void quadrant(std::vector<float> &mesh) {
    // Street-facing arcs of ways 147727242 and 147727243.
    constexpr Point tower[] = {{21.88f, -476.82f}, {30.13f, -475.26f}, {37.85f, -474.72f},
                               {45.79f, -475.8f},  {53.58f, -478.24f}, {59.63f, -482.48f},
                               {64.66f, -487.92f}, {69, -494.36f},     {71.66f, -501.12f}};
    constexpr Point base[] = {{16.89f, -463.96f}, {25.01f, -461.88f}, {36.31f, -460.4f},
                              {44.22f, -460.57f}, {54.05f, -462.98f}, {64.79f, -467.56f},
                              {70.87f, -472.f},   {76.03f, -478.5f},  {81.07f, -487.3f}};
    riverside::Planting plants{{mesh}};
    auto clad = [&](Point a, Point b, bool upper) {
        float width = simd_distance(a, b);
        Point mid = (a + b) * .5f, n = left((a - b) / width);
        Masonry m{mesh, {mid.x, 0, mid.y}, {n.x, 0, n.y}};
        V slate{.176f, .261f, .359f};
        float y = upper ? 22.33f : 14.21f;
        float top = upper ? 88.93f : 22.94f;
        int bays = int(roundf(width / 1.55f));
        m.box(0, y, .19f, width + .036f, top - y, .233f, slate, 33);
        for (int j = 0; j < bays; j++) {
            float x = (j / float(bays) - .5f) * width;
            m.box(x, y, .32f, .076f, top - y, .204f, upper ? silver : black, 9);
        }
        if (upper) {
            for (int j = 1; j <= 17; j++)
                m.panel(0, y + j * 3.693f, .208f, width, .062f, slate);
            m.box(-width * .5f, y, .529f, .676f, top - y, .621f, slate, 9);
            return;
        }
        m.box(0, 8.65f, .194f, width + .074f, 5.62f, .348f, rust * .75f);
        m.box(0, 14.27f, .625f, width + .181f, .27f, .713f, bone);
        m.box(0, 18.65f, .33f, width + .087f, .424f, .382f, black, 9);
        m.box(0, 22.81f, 1.19f, width + .426f, .185f, 1.31f, steel, 9);
        m.box(0, 8.16f, 2.74f, width + .25f, 3.64f, 1.69f, bone);
        for (int j = 0; j < bays; j++)
            plants.shrub(m.at((j + .5f) * width / bays - .5f * width, 11.77f, 1.86f), 1.03f,
                         .79f + .67f * plants.random(), {.334f, .475f, .163f}, 19);
    };
    for (size_t i = 1; i < std::size(tower); i++)
        clad(tower[i - 1], tower[i], true);
    for (size_t i = 1; i < std::size(base); i++)
        clad(base[i - 1], base[i], false);
}

// The turn into William Street in the supplied drive (2:46–3:02).
inline void westApproach(std::vector<float> &mesh, const World &world, TreeModels *trees) {
    auto ground = [&](Point p) { return V{p.x, world.height(p.x, p.y) + .069f, p.y}; };
    // Segmented construction hoarding set back behind the benches. Leave
    // the side street opposite Howard and the southbound turn open.
    auto fence = [&](Point a, Point b) {
        float width = simd_distance(a, b);
        V front = simd_normalize(simd_cross(ground(b) - ground(a), V{0, 1, 0}));
        int bays = int(ceilf(width / 2.33f));
        for (int i = 0; i < bays; i++) {
            Point p = a + (b - a) * ((i + .5f) / bays);
            if (world.onRoad(p.x, p.y, 1.24f))
                continue;
            Masonry m{mesh, ground(p), front};
            m.box(0, -.26f, 0, width / bays + .013f, 2.53f, .083f, black * (1.08f + .047f * (i % 3)));
            m.box(width / bays * .5f, -.21f, .031f, .038f, 2.51f, .067f, steel * .636f, 9);
            m.box(0, 2.27f, .026f, width / bays, .048f, .136f, steel, 9);
        }
    };
    fence(Point{214, -385.6f}, Point{186.4f, -396.34f});
    fence(Point{172.7f, -399.8f}, Point{159.1f, -405.05f});
    fence(Point{159.1f, -405.05f}, Point{136.5f, -410.3f});
    fence(Point{136.5f, -410.3f}, Point{113.18f, -413.78f});
    const V street = simd_normalize(V{.203f, 0, -.979f});
    for (Point p : {Point{142.7f, -412.47f}, Point{155.6f, -409.51f}, Point{164.f, -407.68f}})
        furniture(mesh, 6, ground(p), street);
    furniture(mesh, 7, ground(Point{104.34f, -418.55f}), street);
    // Indigo wayfinding column with red directory and inset map.
    const V direction = simd_normalize(V{.848f, 0, .531f});
    Masonry marker{mesh, ground(Point{95.15f, -415.96f}), direction};
    marker.box(0, -.28f, .522f, 1.044f, 5.77f, 1.044f, {.108f, .137f, .236f});
    for (V n : {direction, -direction, marker.right, -marker.right}) {
        Masonry m{mesh, marker.origin, n};
        m.panel(0, .27f, .531f, 1.044f, 2.37f, black);
        m.panel(0, .713f, .545f, .842f, 1.14f, V{.075f, .349f, .428f});
        for (int j = 0; j < 4; j++) {
            m.panel(.17f * j - .256f, 1.284f, .557f, .014f, .526f, bone);
            m.panel(0, 1.318f + j * .141f, .557f, .798f, .015f, bone);
        }
        m.panel(.072f, 1.031f, .559f, .054f, .49f, white);
        m.panel(.135f, 1.099f, .559f, .146f, .045f, white);
        m.panel(.071f, 1.506f, .572f, .068f, .068f, V{.997f, .284f, .178f});
        m.panel(0, 2.64f, .534f, 1.044f, .569f, V{.611f, .114f, .168f});
        m.inscription(@"Elizabeth Quay", 0, 2.323f, .547f, .856f, .086f, white);
        Masonry v{mesh, m.at(0, 4.347f, .536f), m.front, -m.right};
        v.inscription(@"ELIZABETH", 0, .12f, 0, 1.413f, .131f, white);
        v.inscription(@"QUAY", -.348f, -.125f, 0, .712f, .131f, white);
    }
    if (!trees)
        return;
    auto tree = [&](Point p, float size, int model) {
        if (world.onRoad(p.x, p.y, .74f) || world.blocked(p.x, p.y))
            return;
        auto &group = (*trees)[model];
        group.insert(group.end(),
                     {p.x, world.height(p.x, p.y) - .079f, p.y, size, p.x * 1.294f, .996f, 1.16f, .882f});
    };
    tree(Point{159, -419.97f}, .547f, 2);
    tree(Point{147.8f, -423.16f}, .676f, 2);
    tree(Point{128.03f, -426.41f}, 1.24f, 0);
    tree(Point{52.6f, -412.1f}, .78f, 2);
    for (Point p : {Point{55, -421.33f}, Point{43, -426.77f}, Point{31, -431.3f}, Point{19, -435.6f}})
        tree(p, 1.03f, 0);
    for (Point p : {Point{68, -450.58f}, Point{54, -452.71f}, Point{40, -455.61f}, Point{28, -457.56f}})
        tree(p, 1.24f, 2);
}

// Partially finished EQ West podium as seen from William Street. The
// hoardings and cones are temporary features observed at 3:18–3:30.
inline void eqWest(std::vector<float> &mesh, const World &world) {
    Masonry m{mesh, {40.32f, 0, -286.76f}, simd_normalize(V{-.92865f, 0, -.3708f})};
    for (int j = 0; j < 17; j++) {
        float s = 4.35f + j * 8.36f;
        V p = m.at(s, 0, .58f);
        float h = world.height(p.x, p.z);
        glaze(m, s, 1.1f, .53f, 8.36f, 6.69f, 2.09f, V{.178f, .21f, .225f});
        m.box(s, 7.79f, 1.14f, 8.36f, .298f, 1.93f, steel, 9);
        m.box(s, 8.088f, .729f, 8.36f, 8.53f, .91f, rust);
        m.box(s - 4.06f, 8.1f, 1.17f, .28f, 8.41f, .55f, rust, 9);
        if (j % 4 == 1)
            glaze(m, s, 8.65f, .775f, 6.94f, 7.26f, 1.735f, V{.223f, .34f, .39f});
        else
            for (int k = 0; k < 30; k++)
                m.box(s - 3.98f + .275f * k, 8.39f, .928f, .085f, 7.86f, .22f, rust * .84f);
        if (j < 3)
            continue;
        for (int k = 0; k < 3; k++) {
            float x = s + (k - 1) * 2.78f;
            V q = m.at(x, 0, 1.83f);
            if (world.onRoad(q.x, q.z, .46f))
                continue;
            m.box(x, h - .107f, 2.06f, .59f, .19f, .53f, {.724f, .209f, .108f});
            m.shaft(x, h, 1.83f, 2.07f, .031f, .031f, silver, 6, 9);
            for (float dy : {.17f, 1.13f, 2.044f})
                m.box(x - 1.39f, h + dy, 1.83f, 2.79f, .026f, .029f, silver, 9);
        }
    }
    m.box(96.f, 3.96f, 1.9f, 1.49f, .97f, .088f, {.96f, .632f, .134f});
    m.inscription(@"CONSTRUCTION", 96, 4.62f, 1.91f, 1.29f, .15f, black);
    m.inscription(@"VEHICLES", 96, 4.29f, 1.91f, 1.04f, .15f, black);
}
} // namespace esplanadeDetail

// Follow the actual turns in the westbound footage at 2:18, 2:45,
// 2:53 and 3:13. Coordinates are in scene metres, with sign offsets and heights estimated from the footage.
inline void esplanade(std::vector<float> &mesh, const World &world, std::vector<F4> &lights,
                      esplanadeDetail::TreeModels *trees = nullptr) {
    using namespace esplanadeDetail;
    quayStation::build(mesh, world, lights);
    chevron(mesh, world, lights, trees);
    howard(mesh, world);
    quadrant(mesh);
    westApproach(mesh, world, trees);
    eqWest(mesh, world);
    // Unit directions follow each road heading in the local X, Z plane.
    const Point north = simd_normalize(Point{.353f, -.936f});
    const Point west = simd_normalize(Point{-.93f, -.368f});
    const Point bend = simd_normalize(Point{-.983f, -.186f});
    const Point south = simd_normalize(Point{-.391f, .922f});
    auto frame = [&](Point p, Point direction) {
        return Masonry{mesh, {p.x, world.height(p.x, p.y) + .073f, p.y}, {-direction.x, 0, -direction.y}};
    };
    // Route boards, including panel backs for the reverse view. Green
    // posts and the split white/blue convention centre panel are distinctive.
    auto board = [&](Masonry &m, float w, float h) {
        for (float side : {-.351f, .351f})
            m.shaft(w * side, -.31f, 0, h + 2.31f, .054f, .052f, green, 8);
        m.box(0, 1.97f, .122f, w, h, .083f, silver, 9);
        m.panel(0, 2, .128f, w - .06f, h - .06f, green);
        for (float y : {2.24f, 1.68f + h})
            m.box(0, y, -.013f, w - .23f, .056f, .074f, silver, 9);
    };
    auto arrow = [&](Masonry &m, float x, float y, float angle, float length) {
        V d = m.up * cos(angle) + m.right * sin(angle), l = m.right * cos(angle) - m.up * sin(angle);
        V tip = m.at(x, y, .157f);
        V heel = tip - length * d;
        m.quad(heel - l * .029f, heel + l * .029f, tip + l * .029f, tip - l * .029f, m.front, white);
        V foot = tip - .18f * d;
        m.quad(tip, foot - l * .153f, foot + l * .153f, tip, m.front, white);
    };
    auto badge = [&](Masonry &m, float x, float y, NSString *number) {
        m.panel(x, y - .141f, .142f, .28f, .282f, blue);
        m.inscription(number, x, y, .155f, .24f, .17f, white);
    };
    auto first = frame(Point{358.39f, -257.76f} - left(north) * 10.77f, north);
    board(first, 3.35f, 2.69f);
    first.panel(0, 2, .134f, 3.29f, .51f, blue);
    first.panel(0, 3.57f, .134f, 2.33f, .292f, white);
    first.panel(0, 4.089f, .134f, 3.29f, .025f, white);
    first.inscription(@"City Centre", -.51f, 4.36f, .147f, 1.93f, .204f, white);
    badge(first, .74f, 4.36f, @"53");
    arrow(first, 1.28f, 4.55f, 0, .39f);
    first.inscription(@"THE ESPLANADE", 0, 3.717f, .148f, 2.06f, .179f, black);
    arrow(first, -1.47f, 3.25f, -90 * rad, .46f);
    first.inscription(@"TO", -.69f, 3.25f, .147f, .352f, .154f, white);
    badge(first, -.2f, 3.25f, @"2");
    first.inscription(@"Freeway", .716f, 3.25f, .148f, 1.38f, .221f, white);
    badge(first, -.84f, 2.809f, @"5");
    first.inscription(@"Fremantle", .426f, 2.809f, .148f, 1.92f, .21f, white);
    arrow(first, -1.47f, 2.25f, -90 * rad, .418f);
    first.inscription(@"CONVENTION CENTRE", .262f, 2.25f, .148f, 2.435f, .153f, white);

    auto second = frame(Point{138.42f, -419.62f} - left(bend) * 5.69f, bend);
    board(second, 3.06f, 1.67f);
    second.panel(0, 2.82f, .134f, 3.f, .032f, white);
    second.inscription(@"TO", -1.139f, 3.224f, .147f, .335f, .14f, white);
    badge(second, -.617f, 3.224f, @"2");
    second.inscription(@"Freeway", .34f, 3.405f, .148f, 1.31f, .197f, white);
    second.inscription(@"North", .165f, 3.075f, .148f, .951f, .187f, white);
    arrow(second, 1.25f, 3.47f, 0, .516f);
    arrow(second, -1.39f, 2.45f, -90 * rad, .452f);
    second.inscription(@"TO", -.839f, 2.607f, .147f, .292f, .14f, white);
    badge(second, -.409f, 2.607f, @"2");
    badge(second, -.409f, 2.244f, @"5");
    second.inscription(@"Freeway", .493f, 2.607f, .147f, 1.21f, .188f, white);
    second.inscription(@"Fremantle", .601f, 2.244f, .147f, 1.425f, .188f, white);
    auto third = frame(Point{47.2f, -332.27f} + left(south) * 9.12f, south);
    board(third, 3.13f, 3.29f);
    badge(third, -.96f, 4.959f, @"5");
    third.panel(0, 4.818f, .134f, 1.52f, .29f, white);
    third.inscription(@"BIRDIYA DR", 0, 4.961f, .147f, 1.38f, .17f, black);
    third.inscription(@"Fremantle", -.282f, 4.547f, .147f, 1.94f, .196f, white);
    badge(third, -.79f, 4.13f, @"2");
    third.inscription(@"FWY SOUTH", .324f, 4.13f, .147f, 1.64f, .18f, white);
    third.panel(-.332f, 3.571f, .134f, 2.17f, .309f, blue);
    third.inscription(@"CONVENTION CENTRE", -.332f, 3.72f, .147f, 2.061f, .147f, white);
    arrow(third, -1.14f, 3.439f, 0, 1.314f);
    third.panel(-.745f, 2.125f, .144f, .056f, .686f, white);
    arrow(third, -.239f, 2.784f, 90 * rad, .535f);
    third.panel(.69f, 2.79f, .134f, 1.51f, .286f, white);
    third.inscription(@"MITCHELL FWY", .69f, 2.937f, .148f, 1.41f, .138f, black);
    third.inscription(@"Joondalup", .69f, 2.48f, .147f, 1.39f, .18f, white);
    badge(third, .69f, 3.316f, @"2");

    // Directional paint conforms to the surveyed grade. The green cycle
    // strip starts past the Ritz, in the wider uphill section of Barrack St.
    auto paint = [&](Point p, Point f, float x, float w, float y, float h, V tint) {
        auto at = [&](float u, float v) -> V {
            Point q = p + f * v - left(f) * u;
            return {q.x, world.height(q.x, q.y) + .019f, q.y};
        };
        auto m = frame(p, f);
        m.quad(at(x, y), at(x + w, y), at(x + w, y + h), at(x, y + h), m.up, tint, 31);
    };
    for (int i = 0; i < 37; i++) {
        Point p = Point{353.8f, -245.59f} + north * (2.f * i);
        paint(p, north, -5.16f, 1.15f, 0, 2, V{.225f, .585f, .483f});
        paint(p, north, -4.01f, .095f, 0, 2, white);
    }
    auto turn = [&](Point p, Point f) {
        Masonry m{mesh, {p.x, 0, p.y}, {0, 1, 0}, {f.x, 0, f.y}};
        size_t start = mesh.size();
        m.panel(.29f, -2.25f, 0, .269f, 2.75f, white, 31);
        auto bendPoint = [&](int i, float r) {
            return m.at(-.172f + r * cos(i * 15 * rad), .5f + r * sin(i * 15 * rad), 0);
        };
        for (int i = 0; i < 6; i++)
            m.quad(bendPoint(i, .33f), bendPoint(i, .599f), bendPoint(i + 1, .599f), bendPoint(i + 1, .33f),
                   m.front, white, 31);
        m.panel(-.342f, .83f, 0, .34f, .269f, white, 31);
        V tip = m.at(-1.15f, .966f, 0);
        m.quad(tip, m.at(-.489f, .241f, 0), m.at(-.489f, 1.691f, 0), tip, m.front, white, 31);
        for (size_t i = start; i < mesh.size(); i += 16)
            mesh[i + 1] = world.height(mesh[i], mesh[i + 2]) + .023f;
    };
    for (float x : {-1.76f, 1.76f})
        turn(Point{375.236f, -302.95f} + left(north) * x, north);
    turn(Point{154.38f, -416.12f} + left(bend) * 1.75f, bend);
    turn(Point{112.21f, -423.44f} + left(bend) * 1.75f, bend);
    for (float y : {0.f, 5.5f})
        for (int i = 0; i < 10; i++)
            paint(Point{378.6f, -311.69f}, north, -5.15f + i * 1.03f, .582f, y, .116f, white);
    paint(Point{378.6f, -311.69f}, north, -5.19f, 10.38f, -1.9f, .328f, white);
    const Point crossing{100.38f, -424.74f}, approach = simd_normalize(Point{-.996f, -.099f});
    paint(crossing, approach, -3.28f, 6.56f, -1.47f, .307f, white);
    for (float y : {0.f, 4.17f})
        for (int i = 0; i < 7; i++)
            paint(crossing, approach, -3.4f + i, .541f, y, .102f, white);
    // Repeated route markings on the right-hand lane at 2:49 and 2:53.
    for (Point p : {Point{156.3f, -415.71f}, Point{132.2f, -420.62f}}) {
        Point f = p.x > 140 ? simd_normalize(Point{-23.07f, -5.04f}) : simd_normalize(Point{-21.45f, -3.04f});
        Masonry m{mesh, {p.x, 0, p.y}, {0, 1, 0}, {f.x, 0, f.y}};
        size_t start = mesh.size();
        m.inscription(@"FWY", 1.64f, 1.73f, 0, 2.19f, 2.51f, white);
        m.inscription(@"NTH", 1.64f, -1.73f, 0, 2.19f, 2.51f, white);
        for (size_t i = start; i < mesh.size(); i += 16) {
            mesh[i + 1] = world.height(mesh[i], mesh[i + 2]) + .021f;
            mesh[i + 3] = 31;
        }
    }

    // Align near and far heads to the same stop bar. The opposite
    // phases guard eastbound traffic on The Esplanade and northbound
    // traffic on William Street. The corresponding OSM stubs are skipped.
    auto signal = [&](Point p, Point d, SignalFace phase = SignalFace::Fixed) {
        auto m = frame(p, d);
        if (!world.onRoad(p.x, p.y, .43f) && !world.general(p.x, p.y))
            furniture(mesh, 1, m.origin, m.front, phase);
    };
    signal(Point{372.71f, -313.91f}, north, SignalFace::Esplanade);
    signal(Point{392.6f, -319.6f}, north, SignalFace::Esplanade);
    signal(Point{393.38f, -353.95f}, north, SignalFace::Esplanade);
    signal(Point{380.55f, -334.23f}, -west, SignalFace::Eastbound);
    signal(Point{295.6f, -367.1f}, west);
    signal(Point{98.47f, -429.89f}, approach, SignalFace::William);
    signal(Point{98.2f, -419.96f}, approach, SignalFace::William);
    signal(Point{64.6f, -419.41f}, approach, SignalFace::William);
    for (Point p : {Point{86.39f, -414.71f}, Point{82.86f, -454.45f}})
        signal(p, simd_normalize(Point{.26f, -.966f}), SignalFace::Northbound);
    signal(Point{46.1f, -314.46f}, south);
    for (auto p :
         {Point{319.6f, -189.5f}, Point{334.7f, -219.65f}, Point{349.1f, -259.7f}, Point{361.15f, -292.02f}})
        quayLamp(frame(p, north), 1, lights, p.y > -214);
    for (auto p : {Point{360.4f, -331.f}, Point{321.82f, -346.68f}, Point{264.22f, -368.64f},
                   Point{219.34f, -386.94f}})
        quayLamp(frame(p, west), 1, lights, false);
    for (auto p : {Point{52.8f, -325.f}, Point{30.38f, -268.85f}, Point{13.4f, -226.28f}})
        quayLamp(frame(p, south), 1, lights, false);
    riverside::Planting beds{{mesh}};
    for (int i = 0; i < 92; i++) {
        Point p = Point{52.5f, -344.2f} + south * (i * .534f) + left(south) * (8.02f + beds.random() * 1.89f);
        if (!world.onRoad(p.x, p.y, .72f) && !world.blocked(p.x, p.y))
            beds.rush(frame(p, south).origin - V{0, .145f, 0}, 1.1f + .68f * beds.random());
    }
}
} // namespace motor
