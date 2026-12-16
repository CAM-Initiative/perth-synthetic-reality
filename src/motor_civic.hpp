#pragma once
#include "motor_heritage.hpp"
#include "motor_riverside.hpp"

namespace motor {
// The pitched verandah and low planting in the South Perth photo guide.
// Set the street wall against the bend in the mapped Civic Heart podium.
// The roof pitch, joinery and terrace depth are estimates from the image.
inline void civicTerrace(std::vector<float> &mesh, const World &world) {
    const V white{.917f, .875f, .784f}, frame{.22f, .208f, .192f}, glass{.162f, .212f, .229f};
    V site{-375.5f, 0, 1491.7f};
    site.y = world.height(site.x, site.z);
    Masonry m{mesh, site, simd_normalize(V{-.77f, 0, .638f})};
    m.box(0, -.42f, 3.22f, 12.65f, .63f, 8.25f, white * .69f);
    m.box(0, .18f, .08f, 11.62f, 3.09f, 5.11f, frame);
    for (int i = -3; i <= 3; i++) {
        float x = 1.64f * i;
        m.panel(x, .38f, .15f, 1.54f, 2.61f, glass, 3);
        m.box(x, 2.48f, .19f, 1.55f, .064f, .128f, white);
        m.box(x, .39f, .2f, .045f, 2.6f, .11f, white);
    }
    V peak = m.at(0, 5.05f, -1.96f);
    for (float side : {-1.f, 1.f}) {
        V a = m.at(side * 6.18f, 3.16f, 3.38f), b = m.at(side * 6.18f, 3.16f, -5.1f);
        m.quad(a, b, peak, a, m.up, white * .88f, 10);
        m.box(side * 6.11f, 2.96f, 3.38f, .153f, .21f, 8.49f, white);
        for (int i = 0; i < 3; ++i) {
            m.column(side * (2.f + 2.f * i), .18f, 3.01f, 2.87f, .097f, white);
            m.column(side * 6.f, .18f, 1.02f - i * 2.86f, 2.87f, .09f, white);
        }
    }
    for (float z : {3.38f, -5.1f}) {
        V a = m.at(6.18f, 3.16f, z), b = m.at(-6.18f, 3.16f, z);
        m.quad(a, b, peak, a, m.up, white, 10);
        m.box(0, 2.95f, z, 12.37f, .23f, .21f, white);
    }
    riverside::Planting garden{{mesh}};
    for (float s : {-1.f, 1.f}) {
        m.box(4.32f * s, .18f, 3.23f, 3.21f, .53f, .68f, frame);
        for (int i = 0; i < 5; i++)
            garden.shrub(m.at((3.12f + .62f * i) * s, .68f, 2.91f), .61f, .69f, {.301f, .38f, .16f}, 30);
    }
}
} // namespace motor
