#pragma once
#include "motor_heritage.hpp"

namespace motor {
// Western forecourt of Perth Station, Wellington Street. OSM way 8026162
// and artwork node 13333194874. Dimensions below the 7 m tip are estimates
// from the Public Transport Authority's 2024 evening photograph.
inline void perthStation(std::vector<float> &mesh, const World &world) {
    constexpr V sandstone{.83f, .737f, .613f}, red{.546f, .195f, .128f}, enamel{.09f, .08f, .068f},
        steel{.63f, .61f, .573f}, gold{.92f, .647f, .206f}, ivory{.986f, .899f, .736f};
    const V front = simd_normalize(V{-.471f, 0, .882f});
    auto foot = [&](float x, float z) { return V{x, world.height(x, z), z}; };
    Masonry m{mesh, foot(389.77f, -961.92f), simd_normalize(V{-.586f, 0, .81f})};
    // The dark ovoid and a faceted white lantern touch at a single point.
    m.shaft(0, -.12f, 0, .21f, .51f, .5f, steel, 32, 9);
    struct Section {
        float y, x, rx, rz;
    };
    constexpr Section body[] = {{.084f, 0, .337f, .336f},     {.59f, 0, .398f, .416f},
                                {1.47f, 0, .532f, .517f},     {2.25f, .016f, .609f, .58f},
                                {2.60f, .048f, .594f, .557f}, {2.91f, .101f, .496f, .476f},
                                {3.17f, .128f, .317f, .324f}, {3.315f, .137f, .054f, .068f}};
    auto ring = [&](Section r, float a) { return m.at(r.x + r.rx * cosf(a), r.y, r.rz * sinf(a)); };
    for (size_t j = 1; j < std::size(body); ++j)
        for (int i = 0; i < 40; i++) {
            float a = i * .15707963f, b = a + .15707963f;
            V n = m.right * cosf(a) + m.front * sinf(a);
            m.quad(ring(body[j - 1], a), ring(body[j - 1], b), ring(body[j], b), ring(body[j], a), n, enamel,
                   39);
        }
    for (float side : {-1.f, 1.f}) {
        // A dark recessed rim around each convex brass eye.
        float cx = .054f + .317f * side, cy = 2.608f - .098f * side;
        V axis = simd_normalize(side * m.right * .59f + m.front + .26f * m.up);
        Masonry eye{mesh, m.at(cx, cy, .438f), axis};
        for (int i = 0; i < 28; i++) {
            auto circle = [&](int j, float r, float z) {
                float a = j * 6.283185f / 28;
                return eye.at(r * cosf(a), r * sinf(a), z);
            };
            auto annulus = [&](float r, float d, float k, float z, V color, int mat) {
                eye.quad(circle(i, r, d), circle(i + 1, r, d), circle(i + 1, k, z), circle(i, k, z), axis,
                         color, mat);
            };
            annulus(.219f, -.082f, .183f, .062f, enamel, 39);
            annulus(.183f, .062f, .132f, .031f, V{.064f, .043f, .029f}, 0);
            annulus(.132f, .031f, .083f, .071f, gold, 9);
            annulus(.083f, .071f, .003f, .089f, gold, 9);
        }
    }
    constexpr Section lantern[] = {{3.31f, .144f, .054f, .054f},
                                   {3.91f, .08f, .578f, .46f},
                                   {4.53f, .051f, .534f, .512f},
                                   {5.85f, .007f, .398f, .322f},
                                   {6.76f, -.08f, .261f, .227f}};
    for (int j = 1; j < 5; ++j)
        for (int i = 0; i < 8; ++i) {
            auto point = [&](int k, int u) {
                float a = u * .78539816f + k * .331f;
                V p = ring(lantern[k], a);
                if (k == 4)
                    p.y += .235f * sinf(a) + .097f * cosf(a);
                return p;
            };
            V a = point(j - 1, i), b = point(j - 1, i + 1), c = point(j, i + 1), d = point(j, i);
            V n = a - m.origin;
            n.y = 0;
            m.quad(a, b, c, a, n, ivory, 40);
            m.quad(c, d, a, c, n, ivory * .9f, 40);
            if (j == 4)
                m.quad(d, c, m.at(-.08f, 6.76f, 0), d, m.up, ivory, 40);
        }
    // The single-storey west arcade is recessed relative to the two-storey wing.
    // Its 26 m wall was previously only the featureless city extrusion.
    Masonry wing{mesh, foot(399.9051f, -971.7845f), front};
    const float span = 26.5f, pitch = span / 7;
    wing.box(span * .5f, -.52f, .196f, span, 7.39f, .33f, red, 25);
    wing.box(span * .5f, 4.45f, .393f, span, .15f, .6f, sandstone);
    wing.box(span * .5f, 5.72f, .41f, span, .23f, .6f, red * .92f);
    wing.box(span * .5f, 6.12f, .51f, span, 2.12f, 1.12f, {.403f, .168f, .143f});
    for (int j = 0; j < 56; j++)
        wing.box((j + .5f) * span / 56, 6.12f, .572f, .041f, 2.12f, .11f, red * .62f);
    for (int i = 0; i < 7; i++) {
        float x = (i + .5f) * pitch;
        wing.panel(x, -.22f, .227f, 3.19f, 2.84f, enamel);
        wing.arch(x, 2.62f, .63f, 1.594f, .175f, .394f, sandstone);
        wing.panel(x, .16f, .272f, 2.67f, 2.01f, {.203f, .207f, .189f}, 24);
        for (float h : {.11f, 1.89f, 2.13f})
            wing.box(x, h, .38f, 2.86f, .071f, .147f, steel, 9);
        for (float s : {-1.f, 1.f}) {
            wing.box(x + 1.72f * s, -.26f, .562f, .22f, 2.89f, .42f, red, 25);
            wing.box(x + 1.72f * s, 2.54f, .69f, .36f, .18f, .55f, sandstone);
            for (int b = 0; b < 4; b++)
                wing.box(x + s * (1.28f + .082f * b), -.1f, .346f, .032f, 2.66f, .071f, steel, 9);
        }
        wing.box(x, 2.496f, .38f, 1.195f, .073f, .128f, ivory, 12);
        for (int k = -3; k <= 3; k++) {
            wing.panel(x + k * .501f, 4.68f, .271f, .19f, .892f, enamel);
            wing.arch(x + k * .501f, 5.453f, .313f, .101f, .046f, .05f, sandstone, false);
        }
        wing.box(x - .5f * pitch, 4.39f, .5f, .352f, 1.59f, .58f, red, 25);
        wing.box(x - .5f * pitch, 5.94f, .547f, .434f, .18f, .617f, sandstone);
    }
    wing.box(5.68f, 2.28f, .81f, 6.04f, .661f, .197f, enamel);
    wing.inscription(@"PERTH STATION", 5.68f, 2.61f, .832f, 4.1f, .323f, ivory);
    // At the Wellington St frontage the pale fabric canopy is continuous
    // across both sections of wall, behind the angling line of bollards.
    Masonry awning{mesh, foot(425.9115f, -964.244f), front};
    V a = awning.at(0, 4.6f, .41f), c = awning.at(50.72f, 3.79f, 5.24f);
    awning.quad(a, a + 50.72f * awning.right, c, c - 50.72f * awning.right, awning.up, ivory);
    awning.box(25.36f, 3.58f, 5.24f, 50.72f, .21f, .153f, ivory);
    awning.box(25.36f, 3.42f, 5.23f, 50.72f, .16f, .187f, enamel);
    awning.box(25.36f, 3.41f, 5.19f, 50.72f, .065f, 4.54f, enamel);
    for (int i = 0; i <= 10; i++) {
        float x = 5.072f * i;
        awning.column(x, -.47f, 4.78f, 4.245f, .07f, steel);
        awning.box(x, 3.62f, 5.16f, .088f, .164f, 4.63f, steel, 9);
        if (i == 10)
            continue;
        awning.panel(x + 2.51f, -.15f, .69f, 5.058f, 3.68f, V{.097f, .107f, .119f}, 3);
        for (int k = 0; k < 4; k++)
            awning.box(x + k * 1.268f, .04f, .8f, .071f, 3.46f, .141f, enamel, 9);
        awning.box(x + 2.51f, 2.53f, .85f, 5.072f, .24f, .187f, steel, 9);
        awning.box(x + 2.51f, 3.34f, .85f, 5.072f, .46f, .19f, enamel);
        if (i % 3 == 1)
            awning.inscription(@"PERTH STATION", x + 2.51f, 3.573f, .868f, 3.75f, .232f, ivory);
    }
    for (int i = 0; i < 39; i++) {
        V p = awning.at(3.5f + 1.904f * i, 0, 13.8f - .053f * i);
        if (world.onRoad(p.x, p.z, .59f))
            continue;
        Masonry post{mesh, foot(p.x, p.z), front};
        post.shaft(0, -.19f, 0, 1.14f, .063f, .063f, steel, 10, 9);
        post.shaft(0, .94f, 0, .063f, .064f, .002f, ivory, 10);
    }
}
} // namespace motor
