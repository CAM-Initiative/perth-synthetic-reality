#pragma once
#include "motor_heritage.hpp"

namespace motor {
// Westbound landmarks estimated from KartaView 1463770, frames 392, 408,
// 412, 415 and 419. Build the outlines once, including the backs of signs
// visible from the other carriageway and in the rear-view mirror.
inline void riversideSigns(std::vector<float> &mesh, const World &world) {
    auto frame = [&](float x, float d, float turn = 0.f) -> Masonry {
        float a = drive::heading(x) * rad + turn, z = drive::center(x) + 1.073f * d;
        return {mesh, {x, world.height(x, z) + .14f, z}, {-sin(a), 0, cos(a)}};
    };
    // Turn the inscription plane face up. Use a stencil slightly above
    // the asphalt so that it receives the same tree and vehicle shadows.
    auto road = [&](float x, float d) -> Masonry {
        auto f = frame(x, d);
        f.origin.y = drive::surface + .004f;
        return {mesh, f.origin, {0, 1, 0}, -f.front};
    };
    V white{.89f, .90f, .87f}, faded{.38f, .385f, .38f}, paint{.83f, .835f, .80f};
    V steel{.65f, .67f, .68f}, amber{.97f, .69f, .085f}, ink{.09f, .09f, .085f};
    auto start = mesh.size();
    // Dark traces of the former destination legends, one set per lane.
    road(785, 1.92f).inscription(@"FWYS", 0, 0, 0, 3.28f, 2.48f, faded);
    road(789, 1.92f).inscription(@"FREO", 0, 0, 0, 3.28f, 2.48f, faded);
    road(787, -1.92f).inscription(@"CITY", 0, 0, 0, 3.15f, 2.48f, faded);
    auto bay = road(515, 5.02f);
    bay.inscription(@"NO", 0, .31f, 0, .55f, .34f, paint);
    bay.inscription(@"STOPPING", 0, -.31f, 0, 1.72f, .34f, paint);
    auto gap = road(378, 0);
    gap.inscription(@"KEEP", 0, 1.55f, 0, 3.24f, 2.18f, paint);
    gap.inscription(@"CLEAR", 0, -1.55f, 0, 4.14f, 2.18f, paint);
    auto arrow = road(355, -1.84f);
    arrow.panel(-.53f, -2.35f, 0, .30f, 3.30f, paint);
    auto bend = [&](int i, float radius) {
        float a = i * 15.f * rad;
        return arrow.at(-.08f - radius * cos(a), .95f + radius * sin(a), 0);
    };
    for (int i = 0; i < 6; ++i)
        arrow.quad(bend(i, .30f), bend(i, .60f), bend(i + 1, .60f), bend(i + 1, .30f), arrow.front, paint);
    arrow.panel(.21f, 1.25f, 0, .58f, .30f, paint);
    V tail = arrow.at(.50f, .47f, 0);
    arrow.quad(tail, arrow.at(1.14f, 1.4f, 0), arrow.at(.50f, 2.33f, 0), tail, arrow.front, paint);
    auto crossing = road(339, 0);
    for (int i = 0; i < 8; ++i)
        crossing.panel((i - 3.5f) * .93f, 0, 0, .70f, .12f, paint);
    for (size_t i = start; i < mesh.size(); i += 16) {
        mesh[i + 3] = 31;
        mesh[i + 8] = drive::lateral(mesh[i], mesh[i + 2]);
        mesh[i + 9] = mesh[i] * 1.073f + .39f * mesh[i + 8];
    }

    // Folded metal blades. A positive point extends towards the right.
    auto blade = [&](Masonry &s, float y, float w, float h, float point, float depth, V tint) {
        float u = .5f * w, v = .5f * h;
        s.box(0, y - v, depth, w, h, .034f, tint, 12);
        float x = copysignf(u, point);
        V a = s.at(x, y - v, depth), b = s.at(x + point, y, depth), c = s.at(x, y + v, depth);
        V back = .034f * s.front;
        s.quad(a, b, c, a, s.front, tint, 12);
        s.quad(a - back, b - back, c - back, a - back, -s.front, steel, 9);
        for (V p : {a, c})
            s.quad(p, b, b - back, p - back, p + b - s.at(0, y, depth) * 2, steel, 9);
    };
    auto jetty = frame(478, riversideKerb(478) + 1.15f, -.17f);
    jetty.shaft(.66f, -.12f, 0, 3.11f, .05f, .043f, steel, 10, 9);
    for (float y : {2.47f, 2.95f})
        jetty.box(.06f, y, .064f, 1.46f, .05f, .053f, steel, 9);
    blade(jetty, 2.73f, 1.74f, .73f, -.30f, .09f, white);
    blade(jetty, 2.73f, 1.67f, .66f, -.27f, .096f, V{.38f, .20f, .153f});
    jetty.inscription(@"BARRACK ST", .14f, 2.85f, .104f, 1.22f, .13f, white);
    jetty.inscription(@"JETTY", .14f, 2.61f, .104f, .77f, .13f, white);
    V apex = jetty.at(-1.028f, 2.73f, .104f);
    for (float side : {-1.f, 1.f})
        jetty.quad(apex, jetty.at(-.82f, 2.73f + side * .27f, .104f),
                   jetty.at(-.67f, 2.73f + side * .27f, .104f), apex + jetty.right * .15f, jetty.front,
                   white);

    // Yellow diamond with the traffic-light symbol and street-name blade.
    auto sign = frame(426, -4.65f, .08f);
    sign.shaft(0, -.12f, 0, 3.15f, .042f, .039f, amber);
    for (float y : {2.15f, 2.7f, 2.98f})
        sign.box(0, y, .073f, .21f, .068f, .062f, steel, 9);
    blade(sign, 2.18f, 1.f, .18f, .11f, .09f, white);
    sign.inscription(@"BARRACK ST", 0, 2.18f, .098f, .93f, .098f, ink);
    auto diamond = sign;
    diamond.origin = sign.at(0, 2.97f, .10f);
    diamond.up = simd_normalize(sign.up + sign.right);
    diamond.right = simd_cross(diamond.up, sign.front);
    diamond.box(0, -.45f, 0, .9f, .9f, .036f, steel, 9);
    diamond.panel(0, -.445f, .003f, .89f, .89f, amber, 12);
    diamond.panel(0, -.426f, .006f, .852f, .852f, ink, 12);
    diamond.panel(0, -.41f, .009f, .82f, .82f, amber, 12);
    sign.panel(0, 2.65f, .114f, .23f, .64f, ink);
    for (float y : {2.76f, 2.97f, 3.18f}) {
        for (float side : {-1.f, 1.f})
            sign.panel(.176f * side, y, .114f, .122f, .08f, ink);
        V centre = sign.at(0, y, .118f);
        auto rim = [&](int i) {
            return centre + .061f * (sign.right * cos(i * 30 * rad) + sign.up * sin(i * 30 * rad));
        };
        for (int i = 0; i < 12; ++i)
            sign.quad(centre, rim(i), rim(i + 1), centre, sign.front, amber);
    }
    // Silver ticket machine, recessed screen, return slot and blue locator.
    V blue{.084f, .245f, .51f};
    auto meter = frame(508, riversideKerb(508) + .75f, -.32f);
    meter.box(0, -.1f, .22f, .48f, .25f, .44f, ink);
    meter.box(0, .09f, .20f, .44f, 1.71f, .40f, steel);
    meter.box(0, 1.76f, .23f, .47f, .067f, .46f, steel, 9);
    meter.panel(0, 1.62f, .204f, .38f, .104f, amber);
    meter.panel(0, 1.39f, .204f, .18f, .18f, blue);
    meter.inscription(@"P", 0, 1.48f, .21f, .13f, .14f, white);
    meter.panel(0, 1.01f, .204f, .32f, .30f, ink);
    meter.panel(0, 1.15f, .211f, .25f, .12f, {.32f, .57f, .61f}, 3);
    meter.panel(0, .85f, .204f, .27f, .055f, ink);
    meter.shaft(.31f, -.12f, -.05f, 3.05f, .039f, .034f, steel, 8, 9);
    meter.box(0, 2.75f, .043f, .70f, .205f, .06f, white);
    meter.panel(0, 2.764f, .046f, .67f, .177f, blue, 12);
    meter.inscription(@"TICKETS", 0, 2.85f, .052f, .60f, .101f, white);
    auto parking = frame(515, riversideKerb(515) + .61f, -.99f);
    parking.shaft(0, -.12f, 0, 2.94f, .036f, .032f, steel, 8, 9);
    parking.box(0, 2.34f, .05f, .071f, .49f, .032f, steel, 9);
    parking.box(0, 2.24f, .067f, .40f, .68f, .03f, white, 12);
    parking.panel(0, 2.55f, .071f, .34f, .32f, blue, 12);
    parking.inscription(@"P", 0, 2.71f, .077f, .25f, .25f, white);
    parking.inscription(@"TICKET", 0, 2.40f, .077f, .33f, .075f, ink);
}
} // namespace motor
