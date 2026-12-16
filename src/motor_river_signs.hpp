#pragma once
#include "motor_heritage.hpp"

namespace motor {
// The westbound signal heads and poles are already in drive::furniture.
// Add the pale-edged target boards, hoods and no-left-turn plates visible
// at 2:05, only at the lights beyond the Barrack Square turn.
inline void barrackSignal(Masonry pole) {
    V ink{.055f, .06f, .059f}, white{.94f, .935f, .91f}, red{.79f, .065f, .067f};
    pole.origin.y = drive::surface + .15f;
    pole.box(0, 2.96f, .089f, .77f, 1.39f, .084f, white);
    pole.panel(0, 2.99f, .095f, .71f, 1.33f, ink);
    for (float y : {3.29f, 3.655f, 4.02f}) {
        auto rim = [&](int i) {
            float t = i * 22.5f * rad;
            return pole.at(.174f * sin(t), y + .174f * cos(t), .31f);
        };
        V hood = pole.front * .214f;
        for (int i = -4; i < 4; ++i)
            pole.quad(rim(i), rim(i + 1), rim(i + 1) + hood, rim(i) + hood, pole.up, ink);
    }
    pole.box(0, 2.19f, .12f, .57f, .57f, .046f, white);
    pole.panel(.064f, 2.284f, .125f, .057f, .23f, ink);
    pole.panel(-.005f, 2.496f, .125f, .195f, .058f, ink);
    V a = pole.at(-.082f, 2.429f, .125f);
    pole.quad(a, pole.at(-.197f, 2.525f, .125f), pole.at(-.082f, 2.62f, .125f), a, pole.front, ink);
    auto ring = [&](int i, float r) {
        float t = i * 15.f * rad;
        return pole.at(r * sin(t), 2.475f + r * cos(t), .13f);
    };
    for (int i = 0; i < 24; ++i)
        pole.quad(ring(i, .211f), ring(i, .267f), ring(i + 1, .267f), ring(i + 1, .211f), pole.front, red);
    pole.quad(ring(-3, .236f), ring(-4, .236f), ring(9, .236f), ring(8, .236f), pole.front, red);
}

// The banners hang from single cantilever lamps. Keep the purple textile
// and aqua stripe, with neutral city lettering in place of a dated advert.
inline void quayLamp(Masonry mast, float side, std::vector<F4> &lights, bool banner = true) {
    V silver{.795f, .81f, .82f}, charcoal{.172f, .185f, .19f};
    mast.shaft(0, -.31f, 0, 10.15f, .105f, .069f, silver, 12, 9);
    mast.shaft(0, -.1f, 0, .29f, .15f, .118f, charcoal, 12, 9);
    mast.box(1.59f * side, 9.18f, .045f, 3.18f, .085f, .09f, silver, 9);
    mast.box(3.23f * side, 9.1f, .18f, .62f, .138f, .36f, charcoal, 9);
    size_t begin = mast.out.size();
    mast.box(3.23f * side, 9.082f, .133f, .52f, .022f, .266f, {1, .82f, .61f}, 14);
    for (size_t i = begin; i < mast.out.size(); i += 16)
        mast.out[i + 7] = 3.6f;
    V p = mast.at(3.23f * side, 9.08f, 0);
    lights.push_back(F4{p.x, p.y, p.z, 1.f});
    if (!banner)
        return;
    mast.box(.69f * side, 7.92f, .027f, 1.38f, .054f, .054f, silver, 9);
    // Leave the top sleeve taut. The horizontal strips below it curl
    // and recede progressively towards the free hem.
    float fold = .15f + .08f * sin(mast.origin.x * .23f);
    auto cloth = [&](int j, float u) {
        float t = std::max(0.f, (j - 3) / 17.f);
        return mast.at(side * (.12f + u * 1.22f - .24f * u * t * t), 7.92f - j * .179f + .14f * t * t * u,
                       u * fold * (sin(t * 6.f) - t) - .155f * t * t);
    };
    V plum{.261f, .119f, .28f}, rose{.75f, .124f, .391f};
    for (int j = 0; j < 20; ++j) {
        float tone = sin(j * .15708f);
        V color = j == 16 ? V{.119f, .701f, .764f} : plum + tone * (rose - plum);
        mast.quad(cloth(j, 0), cloth(j, 1), cloth(j + 1, 1), cloth(j + 1, 0), mast.front, color);
    }
    mast.inscription(@"PERTH", side * .73f, 7.61f, .006f, .929f, .194f, {.95f, .93f, .86f});
}

inline void signalWarning(Masonry sign, NSString *label) {
    // Yellow diamond with the traffic-light symbol and street-name blade.
    V white{.89f, .90f, .87f}, steel{.65f, .67f, .68f}, amber{.97f, .69f, .085f}, ink{.09f, .09f, .085f};
    sign.shaft(0, -.12f, 0, 3.15f, .042f, .039f, amber);
    for (float y : {2.15f, 2.7f, 2.98f})
        sign.box(0, y, .073f, .21f, .068f, .062f, steel, 9);
    sign.box(0, 2.09f, .09f, 1.08f, .18f, .034f, white, 12);
    sign.inscription(label, 0, 2.18f, .098f, .93f, .098f, ink);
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
}

// At 2:06–2:11, short guide dashes carry both lanes around the corner
// into the first mapped northbound dash. The hotel edge is a solid line.
// Measure the bend from the crosswalk, then use the Barrack Street survey.
inline void barrackTurn(std::vector<float> &mesh, const World &world, Masonry stop, V paint,
                        std::vector<F4> &lights) {
    const Point entry{320.3f, -158.5f};
    const Point forward = simd_normalize(Point{350.5f, -236.7f} - entry), side = left(forward);
    auto at = [&](float s, float u, float h) -> V {
        Point p = entry + forward * s + side * u;
        return {p.x, world.height(p.x, p.y) + h, p.y};
    };
    auto deck = [&](V p) {
        p.y = world.height(p.x, p.z) + .013f;
        return p;
    };
    // Round the 90-degree corner tangent to both approaches. Ease the
    // divider away from the car as its two lanes narrow after the refuge.
    constexpr float start = 7.84f, lead = 8.05f, radius = 13.34f;
    auto guide = [&](float s, float offset) {
        if (s < lead)
            return stop.at(.68f * smooth(s / lead) - offset, start + s, 0);
        float a = (s - lead) / radius;
        float r = radius + offset;
        return stop.at(.68f + radius - r * cosf(a), start + lead + r * sinf(a), 0);
    };
    constexpr float arc = lead + radius * .5f * float(M_PI);
    for (int i = 0; i <= 18; ++i) {
        float s = arc * i / 18.f;
        stop.quad(deck(guide(s, -.057f)), deck(guide(s, .057f)), deck(guide(s + .64f, .057f)),
                  deck(guide(s + .64f, -.057f)), stop.front, paint * (.81f + .033f * (i % 5)), 31);
    }
    // The first two northbound map segments carry a dash each. Fill
    // the unusually long interval between them, preserving the originals.
    stop.quad(at(14.5f, -.06f, .017f), at(14.5f, .06f, .017f), at(17.5f, .06f, .017f),
              at(17.5f, -.06f, .017f), stop.front, paint * .89f, 31);
    // The white edge sweeps across the shared-street exit then widens
    // into the green bike lane just beyond the hotel.
    auto shoulder = [&](float s, float u) -> V {
        // The cycle lane starts 93.28 m past the turn, 4.08 m to the
        // left of the two-lane centre. The new third lane opens at 84 m.
        float v = 2.74f + 1.34f * smooth((s - 83.1f) / 10.18f);
        float a = std::max(0.f, -s * .094f);
        return at(s, v + u - 6.25f * (1.f - cosf(a)), .015f);
    };
    for (float s = -6.f; s < 93.28f; s += .5f) {
        float t = std::min(s + .5f, 93.28f);
        stop.quad(shoulder(s, -.05f), shoulder(s, .05f), shoulder(t, .05f), shoulder(t, -.05f),
                  stop.front, paint * .87f, 31);
    }
    // Give-way line across the end of Barrack Square. Leave both swept
    // lanes clear, joining the short approach to the outside edge line.
    V join = shoulder(-6, .05f);
    V along = simd_normalize(V{-.86f, 0, -.51f});
    V across = simd_cross(along, stop.front) * .123f;
    for (int i = 0; i < 5; ++i) {
        V a = join + along * (i * 1.03f), b = a + along * .738f;
        stop.quad(deck(a), deck(b), deck(b + across), deck(a + across), stop.front, paint * .91f, 31);
    }

    // A pale divider grows from the rounded signal island into the
    // narrow median. Keep at least three metres of each inside lane.
    const V stone{.654f, .608f, .552f}, lip{.762f, .729f, .665f};
    auto island = [&](float s, float sign, int row) {
        float cap = .142f - .028f * smooth((s - 10.f) / 6.f);
        float nose = 1.f - smooth((s - 4.5f) / 5.5f);
        float w = .28f + .75f * nose;
        constexpr float x[] = {0, .052f, .086f};
        float h[] = {-.036f, cap - .021f, cap};
        float centre = -3.58f - .57f * nose + .28f * smooth((s - 17.f) / 61.f);
        return at(s, centre + sign * (w - x[row]), h[row]);
    };
    auto curb = [&](auto a, auto b) {
        for (int j = 0; j < 2; ++j)
            stop.quad(a(j), b(j), b(j + 1), a(j + 1), stop.front, j ? lip : stone * .81f, 16);
    };
    auto end = [&](float centre, float sign, float w, float h, float u) {
        auto cap = [&](int i, int row) {
            float angle = i * 15.f * rad;
            constexpr float rim[] = {0, .052f, .086f};
            float y[] = {-.036f, h - .021f, h}, r = w - rim[row];
            return at(centre + sign * r * sinf(angle), u + r * cosf(angle), y[row]);
        };
        for (int i = 0; i < 12; ++i) {
            curb([&](int j) { return cap(i, j); }, [&](int j) { return cap(i + 1, j); });
            V c = at(centre, u, h);
            stop.quad(c, cap(i, 2), cap(i + 1, 2), c, stop.front, stone, 16);
        }
    };
    for (float s = 4.5f; s < 79.5f; s += 1.f) {
        for (float side : {-1.f, 1.f})
            curb([&](int j) { return island(s, side, j); }, [&](int j) { return island(s + 1, side, j); });
        stop.quad(island(s, -1, 2), island(s, 1, 2), island(s + 1, 1, 2), island(s + 1, -1, 2), stop.front,
                  stone * (1.f - .025f * (int(s) % 3)), 16);
    }
    end(4.5f, -1, 1.03f, .142f, -4.15f);
    end(79.5f, 1, .28f, .114f, -3.30f);

    // At the hotel one signal faces the turn, the other the far side of
    // the crossing. White-rimmed black heads have individual sun hoods.
    const V amber{.99f, .689f, .071f}, ink{.041f, .044f, .043f}, white{.91f, .908f, .883f};
    auto signal = [&](V base, V direction, bool arrow, bool tall = false) {
        Masonry face{mesh, base, direction};
        face.shaft(0, -.14f, 0, tall ? 4.85f : 3.98f, .069f, .054f, tall ? white : amber, 12);
        face.shaft(0, 0, 0, .41f, .09f, .07f, stone, 12, 9);
        face.box(0, 2.88f, .208f, .73f, 1.135f, .288f, ink);
        face.box(0, 2.84f, .225f, .813f, 1.215f, .03f, white);
        face.panel(0, 2.875f, .232f, .756f, 1.145f, ink);
        for (int i = 0; i < 3; ++i) {
            float y = 3.08f + .366f * i;
            auto rim = [&](int j, float r, float z) {
                return face.at(sinf(j * 22.5f * rad) * r, y + cosf(j * 22.5f * rad) * r, z);
            };
            V centre = face.at(0, y, .236f);
            V color = i == 2 ? V{.356f, .061f, .058f} : i ? V{.336f, .211f, .042f} : V{.051f, .146f, .132f};
            for (int j = -4; j < 12; ++j) {
                bool red = !arrow && i == 2;
                size_t lens = mesh.size();
                face.quad(centre, rim(j, .141f, .236f), rim(j + 1, .141f, .236f), centre, face.front,
                          red ? V{.97f, .042f, .019f} : color, red ? 14 : 0);
                if (red)
                    for (size_t k = lens; k < mesh.size(); k += 16)
                        mesh[k + 7] = 5.4f;
                if (j < 4)
                    face.quad(rim(j, .163f, .235f), rim(j + 1, .163f, .235f), rim(j + 1, .163f, .422f),
                              rim(j, .163f, .422f), face.up, ink);
            }
        }
        if (arrow) {
            V green{.053f, .943f, .586f};
            auto start = mesh.size();
            face.panel(-.028f, 3.055f, .241f, .211f, .05f, green, 14);
            for (float side : {-1.f, 1.f}) {
                V a = face.at(.128f, 3.08f, .241f), b = face.at(.011f, 3.08f + .109f * side, .241f);
                face.quad(a, b, b - .066f * face.right, a - .066f * face.right, face.front, green, 14);
            }
            for (size_t j = start; j < mesh.size(); j += 16)
                mesh[j + 7] = 7.6f;
        }
    };
    V facing{-forward.x, 0, -forward.y};
    signal(at(5.f, -4.16f, .14f), facing, true);
    signal(at(6.f, 4.16f, .15f), V{-side.x, 0, -side.y}, false);
    signal(at(-.8f, 6.04f, .05f), -stop.up, false, true);
    for (float s : {9.f, 42.f, 72.f})
        quayLamp({mesh, at(s, 4.19f, .15f), facing}, 1, lights, s < 10);

    // A pair of kerb inlets and a metal access cover at 2:12–2:14.
    for (float s : {26.f, 28.15f, 51.f, 67.f}) {
        Masonry grate{mesh, at(s, 3.144f, .009f), stop.front, -facing};
        grate.panel(0, -.48f, 0, .571f, .96f, {.401f, .379f, .349f}, 16);
        grate.panel(0, -.419f, .002f, .484f, .838f, ink, 9);
        for (int i = -6; i <= 6; ++i)
            grate.panel(0, i * .061f - .012f, .005f, .494f, .024f, {.32f, .308f, .299f}, 9);
        grate.panel(0, -.428f, .006f, .034f, .856f, ink, 9);
    }
    for (float s : {31.f, 55.f}) {
        Masonry cover{mesh, at(s, -.077f, .007f), stop.front, -facing};
        cover.panel(0, -.414f, 0, .828f, .828f, ink);
        cover.panel(0, -.387f, .003f, .774f, .774f, {.331f, .318f, .312f}, 9);
        for (int i = -4; i <= 4; ++i)
            cover.panel(i * .077f, -.311f, .006f, .021f, .622f, {.226f, .222f, .214f}, 9);
    }
}

// KartaView 1463770, frames 392, 408, 412, 415 and 419, supplemented by
// the westbound dashcam (44W-iCisZ60, 1:49–2:06). Distances are estimates
// relative to the mapped kerb returns. All lettering is local geometry.
inline void riversideSigns(std::vector<float> &mesh, const World &world, std::vector<F4> &lights) {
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
    auto turnArrow = [&](float x, float d, float side) {
        auto arrow = road(x, d);
        arrow.right *= side;
        arrow.panel(-.53f, -2.35f, 0, .30f, 3.30f, paint);
        auto bend = [&](int i, float radius) {
            float a = i * 15.f * rad;
            return arrow.at(-.08f - radius * cos(a), .95f + radius * sin(a), 0);
        };
        for (int i = 0; i < 6; ++i)
            arrow.quad(bend(i, .30f), bend(i, .60f), bend(i + 1, .60f), bend(i + 1, .30f), arrow.front,
                       paint);
        arrow.panel(.21f, 1.25f, 0, .58f, .30f, paint);
        V tail = arrow.at(.50f, .47f, 0);
        arrow.quad(tail, arrow.at(1.14f, 1.4f, 0), arrow.at(.50f, 2.33f, 0), tail, arrow.front, paint);
    };
    // Two left arrows in the short third lane. Its solid boundary forks
    // around a white chevron immediately before the stone-paved apron.
    for (float x : {400.f, 384.f})
        turnArrow(x, 5.54f, -1);
    auto pocket = road(378, 3.98f);
    pocket.panel(0, -17.12f, 0, .117f, 17.12f, paint);
    pocket.panel(-1.08f, 0, 0, 2.28f, .124f, paint);
    auto arc = [&](int i, float r) {
        float a = i * 7.5f * rad;
        return pocket.at(-4 + r * cos(a), -3.46f + r * sin(a), 0);
    };
    for (int i = 0; i < 8; ++i)
        pocket.quad(arc(i, 3.94f), arc(i, 4.06f), arc(i + 1, 4.06f), arc(i + 1, 3.94f), pocket.front, paint);
    for (float side : {-1.f, 1.f}) {
        V tail = pocket.at(-.60f, -1.065f, 0);
        V tip = pocket.at(-.60f + side * .486f, -.291f, 0);
        pocket.quad(tail, tip, tip - .258f * side * pocket.right, tail + .49f * pocket.up, pocket.front,
                    paint);
    }
    // Both remaining lanes turn right after KEEP CLEAR. Align the two
    // arrows in the same cross section despite the oblique easting axis.
    for (float d : {-1.84f, 1.84f})
        turnArrow(354.f - .35f * d, d, 1);
    auto stop = road(344, 0);
    // panel() extends forwards from its lower edge. End the solid
    // centreline at the stop bar, keeping the entire crossing clear.
    stop.panel(0, -27.665f, 0, .124f, 27.5f, paint);
    stop.panel(0, -.165f, 0, 7.79f, .33f, paint);
    for (float y : {2.05f, 7.23f})
        for (float centre : {0.f, 9.94f})
            for (int i = 0; i < 7; ++i)
                stop.panel(centre + (i - 3) * 1.136f, y, 0, .843f, .143f, paint);
    for (size_t i = start; i < mesh.size(); i += 16) {
        mesh[i + 3] = 31;
        mesh[i + 8] = drive::lateral(mesh[i], mesh[i + 2]);
        mesh[i + 9] = mesh[i] * 1.073f + .39f * mesh[i + 8];
    }

    barrackTurn(mesh, world, stop, paint, lights);
    // Two tactile fields set into the ramps at the pedestrian crossing.
    for (float sign : {-1.f, 1.f}) {
        auto pad = [&](float u, float s, float h) {
            float edge = sign < 0 ? -3.97f : 13.92f;
            return stop.at(edge + sign * u, s, .02f + .07f * (u - .37f) + h);
        };
        stop.quad(pad(.42f, 2.8f, 0), pad(1.f, 2.8f, 0), pad(1.f, 6.52f, 0), pad(.42f, 6.52f, 0),
                  stop.front, {.453f, .361f, .293f}, 16);
        for (int i = 0; i < 57; ++i)
            for (int j = 0; j < 9; ++j) {
                float u = .45f + j * .065f, t = 2.84f + .065f * i;
                stop.quad(pad(u - .016f, t, .005f), pad(u, t - .016f, .006f), pad(u + .016f, t, .005f),
                          pad(u, t + .016f, .004f), stop.front, {.932f, .715f, .459f});
            }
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
    // Two green posts just past the last parked car, ahead of the broad
    // group of date palms at the eastern end of the DoubleTree.
    auto jetty = frame(456, riversideKerb(456) + 1.34f, -.14f);
    for (float x : {-.63f, .63f})
        jetty.shaft(x, -.21f, 0, 3.22f, .047f, .041f, {.125f, .465f, .312f}, 10);
    for (float y : {2.47f, 2.95f})
        jetty.box(.06f, y, .064f, 1.46f, .05f, .053f, steel, 9);
    blade(jetty, 2.73f, 1.74f, .73f, -.30f, .09f, white);
    blade(jetty, 2.73f, 1.67f, .66f, -.27f, .096f, V{.53f, .257f, .185f});
    jetty.inscription(@"BARRACK ST", .14f, 2.85f, .104f, 1.22f, .13f, white);
    jetty.inscription(@"JETTY", .14f, 2.61f, .104f, .77f, .13f, white);
    V apex = jetty.at(-1.028f, 2.73f, .104f);
    for (float side : {-1.f, 1.f})
        jetty.quad(apex, jetty.at(-.82f, 2.73f + side * .27f, .104f),
                   jetty.at(-.67f, 2.73f + side * .27f, .104f), apex + jetty.right * .15f, jetty.front,
                   white);

    signalWarning(frame(414, -4.65f, .08f), @"BARRACK ST");
    barrackSignal(frame(345, -4.95f));
    barrackSignal(frame(341, 4.5f));
    // Low reflective island marker beyond the crossing. The white back
    // and yellow upright are visible from the westbound approach.
    auto marker = frame(336.6f, -4.95f, -1.53f);
    marker.shaft(0, -.04f, 0, 1.19f, .052f, .047f, amber, 10);
    marker.box(0, .383f, .04f, .64f, .736f, .066f, white);
    marker.box(0, .4f, -.027f, .625f, .703f, .018f, steel, 9);
    marker.box(0, .373f, -.05f, .074f, .763f, .096f, amber, 9);
    for (float x : {363.f, 347.f, 332.f})
        quayLamp(frame(x, 4.7f), 1, lights);
    for (float x : {364.f, 348.f})
        quayLamp(frame(x, -16.73f), -1, lights);
    quayLamp(frame(386, -4.95f), -1, lights, false);
    auto cabinet = frame(350, 6.6f);
    cabinet.box(0, -.162f, .32f, .79f, 1.47f, .64f, {.54f, .598f, .419f});
    cabinet.box(0, 1.308f, .345f, .84f, .04f, .69f, {.414f, .478f, .335f});
    for (int i = 0; i < 5; ++i)
        cabinet.panel(0, .972f + .039f * i, .323f, .55f, .02f, ink);
    // The pair of 40 AREA signs flank the approach to the first parked
    // car at 1:49. The verge post is set back from the widening apron.
    for (float d : {-4.63f, riversideKerb(520) + .72f}) {
        auto limit = frame(520, d, d > 0 ? -.11f : .08f);
        limit.shaft(0, -.21f, 0, 3.01f, .041f, .036f, amber);
        limit.box(0, 1.94f, .075f, .64f, .96f, .047f, white, 12);
        auto edge = [&](int i, float r) {
            float a = i * 15.f * rad;
            return limit.at(r * cos(a), 2.568f + r * sin(a), .081f);
        };
        for (int i = 0; i < 24; ++i)
            limit.quad(edge(i, .238f), edge(i, .297f), edge(i + 1, .297f), edge(i + 1, .238f), limit.front,
                       {.77f, .066f, .061f});
        limit.inscription(@"40", 0, 2.568f, .082f, .372f, .245f, ink);
        limit.inscription(@"AREA", 0, 2.108f, .082f, .498f, .144f, ink);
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
