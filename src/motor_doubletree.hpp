#pragma once
#include "motor_heritage.hpp"

namespace motor {
// DoubleTree by Hilton Perth Waterfront. Local axes follow the two building
// parts of OSM way 147710586. The western 17.8 metres rise above the lower
// waterfront wing. Facade rhythm and materials follow the SKS and Unios photos.
inline void doubleTree(std::vector<float> &mesh, const World &world) {
    const V east = simd_normalize(V{59.88f, 0, 23.43f}), south{-east.z, 0, east.x};
    const V nw{373.f, world.height(373, -94.18f), -94.18f};
    constexpr float width = 17.82f, depth = 32.25f, length = 64.28f, wing = length - width;
    constexpr float lobby = 6.46f, pitch = 3.38f, bar = lobby + 16 * pitch, deck = 15.34f;
    const V pearl{.89f, .889f, .848f}, nickel{.63f, .66f, .67f}, seam{.147f, .16f, .169f};
    const V bronze{.435f, .329f, .214f}, black{.075f, .084f, .092f}, pale{.55f, .725f, .76f};
    const V glass{.32f, .41f, .484f}, warm{1.f, .792f, .524f}, timber{.61f, .408f, .231f};
    Masonry west{mesh, nw, -east}, north{mesh, nw + width * east, -south},
        river{mesh, nw + depth * south, south};
    Masonry back{mesh, nw + width * east + depth * south, east}, city{mesh, nw + length * east, -south};
    Masonry end{mesh, nw + length * east + depth * south, east};

    // M32 reads pane dimensions and offsets in metres. Use the same local
    // origin at each floor join so lights and curtains belong to one room.
    auto windows = [&](Masonry &wall, float x, float y, float z, float span, float height, int bays,
                       float step, V c) {
        size_t start = mesh.size();
        wall.panel(x + .5f * span, y, z, span, height, c, 32);
        for (size_t i = start; i < mesh.size(); i += 16) {
            mesh[i + 7] = span / bays;
            mesh[i + 8] -= x;
            mesh[i + 9] -= y;
            mesh[i + 15] = step;
        }
    };
    auto light = [&](size_t start, float strength) {
        for (size_t i = start; i < mesh.size(); i += 16) {
            mesh[i + 3] = 14;
            mesh[i + 7] = strength;
        }
    };
    auto strip = [&](Masonry &wall, float x, float y, float z, float w, float h, float strength) {
        size_t start = mesh.size();
        wall.panel(x, y, z, w, h, warm);
        light(start, strength);
    };
    auto sign = [&](Masonry &wall, float x, float y, float z, float w, float h) {
        size_t start = mesh.size();
        wall.inscription(@"DOUBLETREE", x - w * .11f, y, z, w * .74f, h, pearl);
        wall.inscription(@"by Hilton", x + w * .39f, y - h * .17f, z, w * .21f, h * .41f, pearl);
        light(start, 1.32f);
    };
    auto railing = [&](Masonry &wall, float x, float y, float z, float span) {
        wall.panel(x + .5f * span, y, z, span, 1.32f, pale, 33);
        wall.box(x + .5f * span, y + 1.32f, z + .039f, span, .052f, .087f, nickel, 9);
        int count = std::max(1, int(roundf(span / 1.55f)));
        for (int j = 0; j <= count; j++)
            wall.box(x + span * j / count, y, z + .018f, .024f, 1.32f, .047f, seam);
    };

    // Paired triangular facets fold out from the spandrels. Alternate the
    // ridge height so that the two halves of a diamond catch different light.
    auto fins = [&](Masonry &wall, float x, float bottom, float half, float extent, V tint) {
        for (int i = 0; i < 16; ++i) {
            float y = lobby + pitch * i;
            if (y < bottom)
                continue;
            float tipY = y + ((i & 1) ? pitch : 0.f), baseY = y + ((i & 1) ? 0.f : pitch);
            V apex = wall.at(x, tipY, .13f), ridge = wall.at(x, baseY, extent);
            for (float side : {-1.f, 1.f}) {
                V foot = wall.at(x + half * side, baseY, .13f);
                V tail = wall.at(x + half * side * .17f, tipY, .13f);
                wall.quad(apex, ridge, foot, tail, wall.front, tint * (side < 0 ? .97f : 1.03f));
            }
        }
    };
    auto tower = [&](Masonry &wall, float span, int panes, bool longSide, bool overPodium) {
        float floor = overPodium ? deck : lobby;
        windows(wall, 0, floor, 0, span, bar - floor, panes, pitch, glass);
        float dx = span / panes;
        for (int i = 0; i <= panes; i++) {
            float x = dx * i;
            wall.box(x, floor, .107f, .077f, bar - floor, .115f, seam, 9);
            if (!longSide && !(i % 2)) {
                wall.box(x, floor, .255f, .146f, bar - floor, .26f, black);
                wall.panel(x, floor, .26f, .044f, bar - floor, nickel, 9);
                if (i > 0 && i < panes)
                    fins(wall, x, floor, .369f, .52f, nickel);
            }
        }
        for (int j = 1; j <= 16; j++) {
            float h = lobby + pitch * j;
            if (h > floor)
                wall.panel(span * .5f, h - .079f, .026f, span, .076f, seam);
        }
        if (longSide) {
            for (int i = 0; i < panes; ++i) {
                bool open = i == 2 || i == 5 || i == 8 || i == 9 || i == 12 || i == 15;
                if (open)
                    continue;
                float x = dx * (i + .5f);
                if (overPodium && i > 3 && i < 14) {
                    // The circulation core facing the pool is dark-clad.
                    wall.box(x, deck, .17f, dx - .026f, bar - deck, .21f, seam);
                    wall.panel(x + .43f * dx, deck, .18f, .054f, bar - deck, nickel);
                } else
                    fins(wall, x, floor, dx * .49f, .72f, pearl);
            }
        }
        // Level 18, with a setback cocktail lounge behind the roof terrace.
        railing(wall, 0, bar, .02f, span);
        windows(wall, 1.37f, bar, -1.37f, span - 2.74f, 3.65f, panes, 3.65f, pale);
        int n = longSide ? 8 : 4;
        for (int i = 0; i <= n; i++)
            wall.box(1.37f + (span - 2.74f) * i / n, bar, -1.21f, .16f, 3.68f, .21f, pearl);
        strip(wall, span * .5f, bar + 3.41f, -1.15f, span - 2.54f, .075f, 3.5f);
    };
    tower(west, depth, 18, true, false);
    tower(north, width, 8, false, false);
    tower(river, width, 8, false, false);
    tower(back, depth, 18, true, true);
    river.box(width * .5f, bar - .16f, 0, width, .16f, depth, seam);
    river.box(width * .5f, bar + 3.63f, .4f, width + .8f, .225f, depth + .8f, pearl);
    river.box(width * .5f, bar + 3.855f, -.127f, width - .254f, .11f, depth - .254f, nickel);
    for (float x : {1.f, width - 1})
        river.shaft(x, bar + 3.96f, -2.f, 1.1f, .038f, .012f, nickel);
    for (auto wall : {north, river}) {
        wall.box(width * .5f, bar - 1.44f, .61f, width - .6f, 1.35f, .51f, black);
        sign(wall, width * .5f, bar - .78f, .64f, width - 1.1f, .94f);
    }

    // Offices and restaurant along Riverside Drive. Split the south elevation
    // at the 3 m recess on the original footprint rather than spanning the bay.
    auto podium = [&](Masonry &wall, float x, float z, float span, int bays) {
        constexpr float low = 4.26f, high = 13.98f, level = (high - low) / 3;
        wall.box(x + span * .5f, -.39f, z - .12f, span, deck + .39f, .29f, black);
        windows(wall, x, 0, z, span, low, bays * 2, low, seam);
        windows(wall, x, low, z, span, high - low, bays * 2, level, glass);
        for (int i = 0; i <= bays; i++) {
            float u = x + span * i / bays;
            wall.box(u, low, z + .26f, .23f, high - low, .29f, pearl);
            wall.box(u, -.21f, z + .13f, .32f, low + .21f, .17f, black);
        }
        for (int j = 0; j <= 3; ++j)
            wall.box(x + span * .5f, low + j * level - .12f, z + .25f, span, .184f, .27f, nickel);
        wall.box(x + span * .5f, high, z + .29f, span, deck - high + .1f, .485f, bronze);
        wall.box(x + span * .5f, low - .47f, z + .78f, span, .225f, 1.04f, seam);
        for (int j = 0; j < 4; j++)
            wall.panel(x + span * .5f, high + j * .34f, z + .31f, span, .027f, seam);
        strip(wall, x + span * .5f, low - .51f, z + .71f, span, .032f, 1.45f);
        railing(wall, x, deck + .11f, z, span);
    };
    podium(city, 0, 0, wing, 13);
    podium(end, 0, 0, depth, 9);
    podium(river, width, -3.f, 28.28f, 8);
    podium(river, 46.1f, 0, length - 46.1f, 5);
    Masonry recess{mesh, river.at(46.1f, 0, -3.f), -east};
    podium(recess, 0, 0, 3, 1);
    back.panel(1.5f, -.35f, 0, 3, deck + .35f, seam);
    city.box(wing * .5f, deck - .19f, 0, wing, .19f, depth - 3.f, seam);
    city.box(9.09f, deck - .19f, -depth + 3.f, 18.18f, .19f, 3.f, seam);
    sign(city, wing * .72f, 14.72f, .34f, 10.7f, .63f);

    // Pool and sun terrace atop the low wing. The shaded pavilion is inset
    // behind the parapet, leaving the pool edge open to the river.
    city.box(wing * .5f, deck, -3.4f, wing - 1.f, .125f, 25.3f, nickel);
    city.box(21.f, deck + .12f, -19.f, 21.5f, .16f, 7.9f, pearl);
    city.box(21.f, deck + .27f, -19.38f, 20.75f, .09f, 7.14f, V{.18f, .66f, .745f}, 9);
    city.box(19.4f, deck + .12f, -4.1f, 34.8f, 3.37f, 7.f, seam);
    city.box(19.4f, deck + 3.49f, -3.67f, 35.67f, .25f, 8.f, pearl);
    windows(city, 2.f, deck + .25f, -4.06f, 34.8f, 3.05f, 18, 3.05f, glass);
    for (int i = 0; i < 10; i++) {
        float x = 12.f + 2.f * i;
        city.box(x, deck + .12f, -15.2f, .84f, .32f, 2.15f, timber);
        city.box(x, deck + .44f, -15.2f, .82f, .099f, 2.11f, pearl);
        city.box(x, deck + .54f, -15.21f, .77f, .122f, .41f, pearl);
    }

    // The deep canopy shelters the west forecourt on Barrack Square. Glazing
    // is set behind the piers, with a second visible room behind the entrance.
    auto foyer = [&](Masonry &wall, float span, int bays, bool doors) {
        float dx = span / bays;
        wall.box(span * .5f, -.27f, -.32f, span, .32f, 4.05f, seam);
        for (int i = 0; i < bays; i++) {
            float x = (i + .5f) * dx;
            if (doors && (i == 3 || i == 4))
                continue;
            windows(wall, x - dx * .5f, -.22f, -.29f, dx, lobby + .22f, 3, lobby, glass);
            for (int k = -1; k <= 1; k += 2)
                wall.box(x + k * dx / 6.f, -.18f, -.187f, .056f, lobby + .18f, .114f, seam, 9);
            wall.box(x, 3.01f, -.17f, dx, .12f, .137f, black);
            strip(wall, x, 5.84f, -.154f, dx - .64f, .043f, 1.6f);
        }
        for (int i = 0; i <= bays; ++i) {
            if (doors && i == 4)
                continue;
            wall.box(i * dx, -.217f, .138f, .36f, lobby + .217f, .51f, black);
            wall.panel(i * dx - .11f, 0, .142f, .033f, lobby, nickel, 9);
        }
    };
    foyer(west, depth, 8, true);
    foyer(north, width, 4, false);
    foyer(river, width, 4, false);
    west.box(depth * .5f, lobby - .34f, 4.18f, depth + 1.2f, .34f, width + 4.64f, seam);
    west.box(depth * .5f, lobby - .08f, 4.26f, depth + 1.32f, .124f, 4.32f, nickel, 9);
    west.box(depth * .5f, lobby - .49f, 4.12f, depth + 1.06f, .15f, 4.7f, timber);
    for (int i = 0; i < 17; i++) {
        float x = .125f + 2.f * i;
        west.box(x, lobby - .54f, 4.14f, .095f, .1f, 4.72f, black);
        size_t first = mesh.size();
        west.box(x, lobby - .56f, 3.55f, .132f, .038f, .13f, warm);
        light(first, 4.25f);
    }
    strip(west, depth * .5f, lobby - .28f, 4.2f, depth + 1, .048f, 1.85f);

    // Lit timber-lined lobby, glazed sliding doors, and the transom above.
    const float mid = depth * .5f, door = depth * .25f;
    west.box(mid, .027f, -3.68f, door, lobby - .36f, .1f, timber);
    for (int i = 0; i < 52; i++)
        west.box(mid - door * .5f + (i + .5f) * door / 52, .04f, -3.61f, .062f, 5.98f, .08f, bronze);
    // Indirect light on the fluted timber wall and a short row of pendants
    // behind the transom give the lobby depth when seen obliquely.
    strip(west, mid, 5.69f, -3.57f, door - .38f, .078f, 3.1f);
    for (int i = 0; i < 7; ++i) {
        float x = mid + (i - 3) * .79f, y = 4.19f + .27f * cos(i * 1.74f);
        west.shaft(x, y + .16f, -1.73f, lobby - y - .52f, .016f, .016f, bronze, 5);
        auto start = mesh.size();
        west.shaft(x, y, -1.73f, .12f, .021f, .138f, warm);
        west.shaft(x, y + .12f, -1.73f, .12f, .138f, .044f, warm);
        light(start, 3.24f);
    }
    for (float side : {-1.f, 1.f}) {
        west.box(mid + side * (door * .5f - .08f), 0, -.25f, .185f, lobby - .42f, 3.53f, bronze);
        west.box(mid + side * 2.55f, .055f, -2.44f, 1.81f, .92f, .74f, nickel);
        west.box(mid + side * 2.55f, .974f, -2.39f, 1.9f, .079f, .804f, pearl);
        strip(west, mid + side * 2.55f, .873f, -2.423f, 1.74f, .061f, 2.83f);
        west.box(mid + side * .083f, .87f, .167f, .044f, .82f, .274f, nickel, 9);
        strip(west, mid + side * 1.1f, 2.84f, 1.05f, 1.99f, .042f, 3.9f);
    }
    west.box(mid, 2.89f, 1.13f, door + .475f, .702f, 1.62f, black);
    sign(west, mid, 3.23f, 1.16f, 4.75f, .335f);
    for (int i = 0; i < 7; i++) {
        float x = mid + door * (i / 6.f - .5f);
        west.box(x, .022f, .04f, .058f, lobby - .39f, .103f, seam, 9);
        if (i == 6)
            continue;
        west.panel(x + door / 12, .044f, -.077f, door / 6 - .06f, lobby - .45f, pale, 33);
        west.panel(x + door / 12, 1.12f, -.043f, door / 6 - .08f, .043f, pearl);
    }
    west.box(mid, -.22f, 2.65f, depth, .278f, 6.47f, nickel, 23);
    west.box(mid, .058f, 2.64f, 4.62f, .018f, 2.4f, black);
    for (float side : {-1.f, 1.f}) {
        float x = mid + side * 5.25f;
        west.box(x, .055f, 2.58f, 1.74f, .52f, .9f, seam);
        strip(west, x, .113f, 2.596f, 1.56f, .048f, 2.3f);
        for (int i = 0; i < 30; i++) {
            float t = 6.2831853f * i / 30.f;
            V p = west.at(x + .68f * cos(3.f * t), .546f, 2.12f + .32f * sin(5.f * t));
            V v = west.right * (.11f * cos(t)) + west.front * (.16f * sin(t));
            V tip = p + v * 1.36f + west.up * (.37f + .19f * sin(7.f * t));
            V leaf = simd_cross(west.up, v) * .6f;
            west.quad(p - leaf, p + leaf, tip, p - leaf, west.up, V{.22f, .363f, .112f}, 28);
        }
        for (int j = 0; j < 2; j++) {
            float b = mid + side * (2.77f + j * 1.05f);
            west.shaft(b, .058f, 2.17f, .912f, .079f, .069f, nickel, 12, 9);
            west.shaft(b, .795f, 2.17f, .088f, .08f, .08f, black);
            west.box(b, .97f, 2.244f, .134f, .029f, .142f, nickel);
        }
    }
}
} // namespace motor
