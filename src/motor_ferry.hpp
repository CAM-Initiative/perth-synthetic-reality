#pragma once
#include "motor_heritage.hpp"

namespace motor {
// The reserve ferry in the gallery photograph sits on the west face of
// the Mends St pier (8067081). Draw the twin hulls in metres using the
// builder's 21.7 m overall length, 5.5 m beam and 0.8 m loaded draught.
// The wheelhouse, posts and wharf fittings are estimates from the photo.
inline void jettyFerry(std::vector<float> &mesh) {
    const V ink{.034f, .047f, .075f}, hull{.929f, .948f, .941f}, teal{.02f, .536f, .406f};
    const V aluminium{.648f, .691f, .687f}, glass{.055f, .106f, .183f}, yellow{.964f, .677f, .109f};
    float yaw = 16.2f * rad;
    Masonry pier{mesh, {-110.8f, 0, 1205.5f}, {-sinf(yaw), 0, cosf(yaw)}};
    Masonry m{mesh, pier.at(-7.31f, 0, -1.53f), pier.front};

    // Aluminium pontoons taper to the water. A dark well separates them
    // below the white rubbing strake. The positive Z end faces the shore.
    for (float s : {-1.f, 1.f}) {
        m.box(s * 1.979f, -.80f, 9.84f, 1.15f, 1.326f, 19.68f, aluminium);
        m.box(s * 1.979f, .213f, 10.725f, 1.341f, .327f, 21.45f, ink);
        for (float z : {-1.f, 1.f}) {
            V a = m.at(s * 1.41f, -.53f, z * 9.84f);
            V b = m.at(s * 2.56f, -.53f, z * 9.84f);
            V c = m.at(s * 2.651f, .224f, z * 10.726f);
            V d = m.at(s * 1.308f, .224f, z * 10.726f);
            m.quad(a, b, c, d, m.front * z, ink);
        }
    }
    m.box(0, .26f, 10.69f, 5.28f, .324f, 21.38f, ink);
    m.box(0, .561f, 10.85f, 5.5f, .092f, 21.7f, hull);
    m.box(0, .654f, 10.61f, 5.26f, .806f, 21.22f, hull);
    m.box(0, 2.59f, 10.412f, 4.90f, .167f, 20.824f, hull);
    m.box(0, 2.756f, 10.372f, 4.78f, .057f, 20.744f, aluminium);

    // Inclined glazing has a continuous dark band at eye height. Split
    // the broad panes with anodised dividers and white door reveals.
    for (float s : {-1.f, 1.f}) {
        auto panel = [&](bool end, float a, float b, float lift, float h, float gap, V c, int mat = 0) {
            auto at = [&](float k, float y) {
                float slope = (y - 1.45f) / 1.15f;
                float x = 2.63f - .204f * slope;
                float z = 10.61f - .23f * slope;
                return end ? m.at(k * x, y, s * (z + gap)) : m.at(s * (x + gap), y, k * z);
            };
            m.quad(at(a, lift), at(b, lift), at(b, h), at(a, h), s * (end ? m.front : m.right), c, mat);
        };
        for (bool end : {false, true}) {
            panel(end, -1, 1, 1.45f, 2.596f, 0, hull);
            float edge = end ? .941f : .966f;
            panel(end, -edge, edge, 1.512f, 2.461f, .012f, ink);
            int panes = end ? 7 : 18;
            for (int i = 0; i < panes; ++i) {
                float left = -edge + 2 * edge * i / panes;
                float gap = end ? .013f : .003f;
                panel(end, left + gap, left + 2 * edge / panes - gap, 1.535f, 2.435f, .021f,
                      glass * (.71f + .067f * (i % 5)), 35);
            }
        }
        Masonry side{mesh, m.origin, m.right * s};
        side.panel(0, .713f, 2.642f, 20.47f, .656f, teal);
        side.box(0, .055f, 2.578f, 19.75f, .064f, .06f, ink);
        for (float z : {-6.94f, 6.94f}) {
            side.box(z, .699f, 2.668f, 1.054f, .751f, .039f, hull);
            panel(false, z / 10.6f - .05f, z / 10.6f + .05f, 1.455f, 2.587f, .036f, hull);
            panel(false, z / 10.6f - .03f, z / 10.6f + .03f, 1.501f, 2.442f, .042f, glass, 35);
            side.panel(z, .749f, 2.68f, .092f, .593f, ink);
        }
        // Fore and aft terminal rail. The dark exhaust grilles and
        // docking fenders pick up the shadow below the cabin sill.
        for (float z : {-8.83f, 8.83f}) {
            side.box(z, .383f, 2.715f, .16f, .338f, .21f, ink);
            side.box(z, .42f, 2.724f, .129f, .211f, .06f, aluminium);
        }
        m.shaft(s * 1.922f, 2.814f, -4.675f, .414f, .065f, .061f, aluminium);
        m.shaft(s * 1.922f, 3.223f, -4.675f, .113f, .071f, .063f, s < 0 ? V{.944f, .156f, .076f} : teal);
        m.box(s * 1.922f, 3.339f, 2.693f, .059f, .07f, 7.994f, aluminium);
        for (float z : {-5.24f, -3.26f, -1.27f, .70f, 2.65f})
            m.shaft(s * 1.922f, 2.808f, z, .534f, .033f, .033f, aluminium, 5);
    }
    m.inscription(@"SHELLEY TAYLOR-SMITH", 0, 1.061f, 10.623f, 3.26f, .178f, ink);
    Masonry west{mesh, m.origin, -m.right};
    west.inscription(@"FERRY", 0, 1.043f, 2.664f, 2.34f, .289f, hull);
    m.box(0, 2.817f, 2.038f, 2.238f, .596f, 3.873f, ink);
    m.panel(0, 2.902f, 2.051f, 1.986f, .381f, teal);
    m.inscription(@"TO PERTH", 0, 3.08f, 2.059f, 1.61f, .152f, hull);
    // The hipped wheelhouse cap and an outboard lifebuoy.
    m.box(0, 3.417f, 2.194f, 2.667f, .089f, 4.269f, hull);
    m.box(0, 3.961f, 1.789f, 1.611f, .043f, 3.572f, hull);
    for (float s : {-1.f, 1.f}) {
        m.quad(m.at(s * 1.334f, 3.505f, 2.194f), m.at(s * 1.334f, 3.505f, -2.075f),
               m.at(s * .803f, 3.961f, -1.783f), m.at(s * .803f, 3.961f, 1.789f), m.up, hull);
        m.quad(m.at(1.332f, 3.505f, s * 2.134f + .06f), m.at(-1.332f, 3.505f, s * 2.134f + .06f),
               m.at(-.803f, 3.961f, s * 1.786f + .003f), m.at(.803f, 3.961f, s * 1.786f + .003f), m.up, hull);
    }
    auto ring = [&](int k, float r) {
        float a = k * (2 * M_PI / 24);
        return west.at(-5.861f + r * cosf(a), 1.093f + r * sinf(a), 2.691f);
    };
    for (int k = 0; k < 24; ++k)
        west.quad(ring(k, .281f), ring(k + 1, .281f), ring(k + 1, .161f), ring(k, .161f), west.front,
                  k % 6 == 0 ? hull : V{.966f, .174f, .056f});
    m.shaft(0, 4.005f, .143f, .583f, .047f, .031f, aluminium);
    m.box(0, 4.325f, .251f, 1.126f, .071f, .13f, hull);

    // Painted rails, lamp posts, access gate and red fire cabinet on
    // the shoreward part of the existing wharf.
    for (float z : {-12.f, -3.f, 6.f, 15.3f, 21.6f}) {
        pier.shaft(-3.655f, 2.10f, z, 5.019f, .049f, .037f, aluminium);
        pier.box(-3.765f, 7.118f, z + .086f, .347f, .094f, .184f, hull);
        pier.box(-3.83f, 7.101f, z + .073f, .161f, .047f, .128f, ink);
    }
    for (float start : {-13.64f, -2.96f, 5.04f, 15.3f}) {
        for (int i = 0; i <= 4; ++i)
            pier.shaft(-3.681f, 2.1f, start + i * 1.45f, 1.023f, .036f, .035f, yellow, 6);
        for (float y : {2.56f, 3.106f})
            pier.box(-3.681f, y, start + 5.84f, .054f, .058f, 5.912f, yellow);
    }
    pier.box(-3.442f, 2.10f, 10.102f, .684f, .824f, .651f, yellow);
    pier.box(-3.442f, 2.928f, 10.102f, .681f, .798f, .651f, {.817f, .092f, .075f});
    pier.panel(-3.442f, 3.38f, 10.121f, .183f, .122f, hull);
    // Timber piles, chafing strips and the short outboard boarding apron.
    for (float z : {-10.51f, -5.42f, 1.21f, 6.78f, 9.62f, 15.63f, 18.94f}) {
        pier.shaft(-4.107f, -.35f, z, 3.18f, .141f, .132f, aluminium * .62f);
        pier.shaft(-4.107f, 2.814f, z, .125f, .143f, .143f, hull);
        pier.box(-4.254f, .116f, z + .186f, .168f, 1.682f, .372f, ink);
    }
    pier.box(-4.172f, .652f, 6.599f, .692f, .153f, 2.367f, aluminium);
    pier.box(-2.132f, 2.096f, 9.399f, 1.375f, 1.021f, .167f, aluminium);
    pier.panel(-2.132f, 2.354f, 9.49f, 1.21f, .65f, hull);
    pier.panel(-2.132f, 2.892f, 9.50f, 1.21f, .121f, teal);
    for (int j = 0; j < 4; ++j)
        pier.panel(-2.356f, 2.427f + j * .103f, 9.498f, .557f, .031f, ink);
    // The end pontoon projects beyond the narrow end of the T-head.
    pier.box(-3.468f, .039f, -32.114f, 5.392f, .467f, 3.26f, ink);
    pier.box(-3.468f, .504f, -32.112f, 5.399f, .087f, 3.26f, aluminium * .71f);
    for (float x : {-5.61f, -1.94f}) {
        pier.shaft(x, -.212f, -32.402f, 2.179f, .164f, .137f, ink);
        pier.shaft(x, 1.963f, -32.402f, .119f, .142f, .142f, aluminium);
    }
}
} // namespace motor
