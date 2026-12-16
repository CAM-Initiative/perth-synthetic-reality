#pragma once
#include "motor_furniture.hpp"
#include "motor_pines.hpp"
#include "motor_river_signs.hpp"
#include "motor_riverside.hpp"
#include <array>

namespace motor {
namespace langley {
// Riverside Drive westbound, OSM ways 9230730, 1429764436 and 795130258.
// Match the varying width between the two separate carriageways.
inline float centre(float x) {
    if (x < 941)
        return 102.6f + .461f * (x - 941.f);
    if (x < 947.5f)
        return 102.6f + .4462f * (x - 941);
    if (x < 1676.6f)
        return 105.5f + (x - 947.5f) * (283.f / 729.1f);
    return 388.5f + .474f * (x - 1676.6f);
}
inline float opposite(float x) {
    if (x < 931.6f)
        return 88.5f + .526f * (x - 931.6f);
    return 88.5f + (x - 931.6f) * (288.f / 741.3f);
}
inline float median(float x) { return .5f * (centre(x) + opposite(x)); }
inline bool managed(float x, float z) {
    if (x <= 920 || x > 1710)
        return false;
    float d = z - centre(x);
    return d > -8 && d < 21;
}
} // namespace langley
inline bool eastReserve(float x, float z) { return langley::managed(x, z); }
inline bool eastTree(float x, float z, NSString *name) {
    return eastReserve(x, z) &&
           ([name hasPrefix:@"Washingtonia"] || [name hasPrefix:@"Phoenix"] || [name hasPrefix:@"Araucaria"]);
}

inline void eastRiverside(std::vector<float> &mesh, const World &world, std::vector<F4> &lights,
                          std::array<std::vector<float>, 2> &riverPalms) {
    using namespace langley;
    const V along = simd_normalize(V{1, 0, .388f}), across{-along.z, 0, along.x};
    const V silver{.63f, .655f, .678f}, green{.044f, .367f, .228f}, blue{.045f, .309f, .63f};
    const V white{.95f, .96f, .926f}, ink{.092f, .087f, .083f}, amber{.98f, .73f, .17f};
    auto at = [&](float x, float z, float h = 0.f) -> V { return {x, world.height(x, z) + h, z}; };
    riverside::Planting garden{{mesh}};
    // From the City of Perth tree survey. Heights were not recorded, so
    // vary them according to the whorls and sightlines at 0:20–1:16.
    constexpr QuayPine pines[] = {
        {2341, 943.46f, 121.96f, 16, 3.18f, 2.80f},  {2342, 950.45f, 117.63f, 17, 3.18f, 2.80f},
        {2307, 1026.01f, 149.66f, 18, 3.18f, 2.80f}, {2294, 1106.09f, 176.85f, 23, 4.60f, 2.80f},
        {2293, 1117.44f, 188.27f, 22, 4.60f, 2.80f}, {2292, 1126.89f, 184.83f, 21, 4.60f, 2.80f},
        {2268, 1165.63f, 201.36f, 15, 3.18f, 2.80f}, {2267, 1169.32f, 207.01f, 23, 3.18f, 2.80f},
        {2263, 1237.36f, 229.63f, 19, 3.18f, 2.80f}, {2262, 1242.65f, 230.74f, 18, 3.18f, 2.80f},
        {5304, 1405.19f, 291.62f, 18, 4.60f, 2.80f}, {5305, 1410.01f, 299.16f, 19, 4.60f, 2.80f},
        {5306, 1418.89f, 303.04f, 20, 4.60f, 2.80f}, {2210, 1427.58f, 299.71f, 20, 3.72f, 4.80f},
        {2192, 1514.15f, 336.86f, 20, 3.18f, 2.80f}, {2193, 1516.98f, 345.18f, 21, 3.18f, 2.80f},
        {2191, 1518.96f, 340.19f, 19, 3.18f, 2.80f}, {2174, 1536.44f, 347.96f, 8, 1.94f, 1.10f},
        {2175, 1540.51f, 352.72f, 8, 1.94f, 1.10f},  {2177, 1577.37f, 365.92f, 23, 3.18f, 2.80f},
        {2178, 1582.56f, 363.03f, 15, 3.18f, 2.80f},
    };
    grovePines(mesh, world, pines);

    // Median palms retain surveyed eastings. Fit each stem between
    // the rendered kerbs, which differ from the survey by up to 2 m.
    constexpr float fanX[] = {
        928.15f,  938.07f,  946.77f,  955.65f,  975.50f,  986.55f,  995.53f,  1005.73f, 1015.00f, 1019.91f,
        1024.17f, 1034.09f, 1042.49f, 1061.87f, 1070.66f, 1081.14f, 1091.07f, 1100.61f, 1110.16f, 1119.89f,
        1129.44f, 1138.79f, 1148.71f, 1157.41f, 1167.14f, 1175.64f, 1185.57f, 1194.73f, 1205.22f, 1214.87f,
        1224.22f, 1233.95f, 1242.55f, 1247.09f, 1253.89f, 1261.07f, 1281.20f, 1289.24f, 1301.66f, 1312.35f,
        1320.05f, 1327.32f, 1336.39f, 1346.22f, 1355.38f, 1360.68f, 1366.07f, 1393.07f, 1398.57f, 1402.09f,
        1412.37f, 1422.39f, 1432.31f, 1441.01f, 1450.07f, 1459.43f, 1468.88f, 1476.44f, 1487.31f, 1496.57f,
        1506.59f, 1515.09f, 1524.83f, 1542.77f, 1548.30f, 1554.35f, 1561.02f, 1567.45f, 1573.40f, 1580.14f,
        1588.70f, 1597.12f, 1602.35f, 1608.17f, 1617.65f, 1626.90f, 1655.30f, 1664.39f, 1673.65f, 1682.35f,
        1691.74f, 1701.86f};
    struct Palm {
        float x, z;
        bool date;
    };
    constexpr Palm waterside[] = {
        {1005.24f, 137.10f, true},  {1219.03f, 220.09f, true},  {1263.81f, 241.14f, false},
        {1386.10f, 284.64f, true},  {1614.31f, 372.12f, true},  {1631.23f, 389.42f, false},
        {1636.52f, 382.89f, false}, {1647.11f, 396.30f, false}, {1685.57f, 407.17f, true},
    };
    // Riverside Drive PSP, way 4728567. The red path winds around
    // the waterside pines independently of the main road.
    constexpr Point path[] = {
        {908.33f, 104.79f},  {942.94f, 117.42f},  {966.37f, 128.07f},  {988.66f, 131.52f},
        {1006.59f, 139.64f}, {1018.14f, 141.25f}, {1029.38f, 145.69f}, {1072.73f, 168.53f},
        {1087.51f, 174.50f}, {1114.84f, 180.37f}, {1125.80f, 184.99f}, {1142.35f, 195.11f},
        {1153.74f, 199.38f}, {1169.49f, 202.73f}, {1183.95f, 210.54f}, {1197.60f, 211.54f},
        {1202.06f, 212.73f}, {1225.97f, 227.03f}, {1238.21f, 232.07f}, {1249.76f, 235.13f},
        {1274.97f, 247.38f}, {1291.92f, 252.30f}, {1324.34f, 265.86f}, {1347.71f, 272.61f},
        {1364.29f, 280.52f}, {1432.17f, 303.47f}, {1447.80f, 306.68f}, {1458.28f, 313.31f},
        {1490.66f, 327.44f}, {1514.66f, 333.09f}, {1528.65f, 338.39f}, {1535.61f, 342.08f},
        {1545.63f, 349.49f}, {1568.93f, 360.35f}, {1596.33f, 367.46f}, {1652.43f, 391.32f},
        {1683.28f, 402.31f}, {1719.40f, 420.65f}, {1728.68f, 422.70f},
    };
    auto palm = [&](float x, float z, bool date) {
        if (world.onRoad(x, z, .4f))
            return;
        float r = garden.random();
        auto &data = riverPalms[int(date)];
        data.insert(data.end(), {x, world.height(x, z) - .1f, z, date ? .89f + .28f * r : 1.08f + .57f * r,
                                 6.283f * garden.random(), .88f + .2f * r, .90f + .18f * r, .87f + .2f * r});
    };
    for (float x : fanX)
        palm(x, median(x), false);
    for (auto p : waterside)
        palm(p.x, p.z, p.date);

    // Replace the coarsely rasterised red path and pavement with metre
    // sections that conform to the same height surface as the driving graph.
    auto trailCentre = [&](float x) {
        size_t k = 1;
        while (k + 1 < std::size(path) && path[k].x < x)
            ++k;
        Point a = path[k - 1], b = path[k];
        return a.y + (x - a.x) * (b.y - a.y) / (b.x - a.x);
    };
    auto profile = [&](float x) {
        // Ease the bends between the mapped samples over a bicycle's turning
        // radius. Keep the narrow approach to the bridge inside the bank.
        float trail = (trailCentre(x - 4) + 2 * trailCentre(x - 2) + 3 * trailCentre(x) +
                       2 * trailCentre(x + 2) + trailCentre(x + 4)) /
                      9;
        // Two straight lengths of revetment, sampled from geo/river.wkb.
        float shore = 194.5f + (x - 1120.f) * (x < 1120.f ? .38775f : .38505f);
        // The survey places trunks on the landward edge of the OSM line.
        // Wrap the path around them, keeping the recorded trees in place.
        // The negative offset passes between the two casuarinas near Plain St.
        constexpr Point offsets[] = {
            {959, .47f},   {978, 1.18f},  {1005, .68f},  {1064, .68f},  {1090, 1.68f}, {1106, .96f},
            {1127, 1.77f}, {1148, 2.39f}, {1166, 1.97f}, {1187, .83f},  {1237, .54f},  {1264, 1.76f},
            {1309, 2.03f}, {1428, .48f},  {1467, 1.21f}, {1492, 1.06f}, {1583, 1.51f}, {1622, -.94f},
            {1630, 1.66f}, {1637, .74f},  {1652, 2.13f}, {1680, 1.33f}};
        for (Point bend : offsets) {
            float u = (x - bend.x) / (bend.x > 1619 && bend.x < 1640 ? 8.f : 12.f);
            if (fabsf(u) < 1.f)
                trail += bend.y * (.5f + .5f * cosf(u * float(M_PI)));
        }
        trail = std::min(trail, shore - 2.34f);
        float z = centre(x), north = opposite(x);
        float half = x < 941 ? 5.82f : 3.78f;
        float farEdge = north + (x >= 1673 ? 5.8f : 3.78f);
        return std::array<V, 22>{
            V{x, 1.29f, shore + .98f},      at(x, trail + 2.05f, -.008f),   at(x, trail + 1.61f, -.011f),
            at(x, trail + 1.55f, -.008f),   at(x, trail, -.004f),           at(x, trail - 1.55f, -.008f),
            at(x, trail - 1.61f, -.011f),   at(x, z + half + .53f, .096f),  at(x, z + half + .215f, .129f),
            at(x, z + half + .056f, .132f), at(x, z + half, -.062f),        at(x, z - half, -.052f),
            at(x, z - half - .056f, .132f), at(x, z - half - .215f, .127f), at(x, median(x), .107f),
            at(x, farEdge + .215f, .127f),  at(x, farEdge + .056f, .132f),  at(x, farEdge, -.052f),
            at(x, north - 3.78f, .128f),    V{x, 1.29f, shore + .98f},      V{x, 1.32f, shore + 1.54f},
            V{x, -.28f, shore + 1.64f}};
    };
    V turf{.472f, .489f, .296f}, red{.533f, .266f, .201f}, stone{.636f, .596f, .531f};
    auto a = profile(920);
    riverside::Planting border{{mesh}, 89391};
    for (int x = 922; x <= 1712; x += 2) {
        auto b = profile(x);
        auto strip = [&](int j, V c, int mat) { garden.quad(a[j], a[j + 1], b[j + 1], b[j], c, mat); };
        strip(0, turf, 27);
        strip(1, turf, 27);
        strip(2, stone, 16);
        strip(3, red, 38);
        strip(4, red, 38);
        strip(5, stone, 16);
        strip(6, turf, 27);
        strip(7, turf, 27);
        strip(8, stone, 16);
        strip(9, stone * .78f, 16);
        strip(19, stone * .9f, 16);
        strip(20, stone * .66f, 26);
        // Short tufts break up the painted-looking line where turf meets the
        // path. Keep the random sequence independent of the surveyed median.
        for (int j : {2, 6}) {
            float side = j == 2 ? 1.f : -1.f;
            for (int i = 0; i < 7; i++) {
                float t = border.random();
                V p = a[j] + t * (b[j] - a[j]) + V{0, -.013f, side * (.018f + .13f * border.random())};
                V c = turf * (.67f + .44f * border.random());
                for (int k = 0; k < 3; k++) {
                    V d{.045f * border.random(), .039f + .07f * border.random(),
                        side * (border.random() - .56f) * .094f};
                    V u{.009f + .022f * border.random(), 0, .005f};
                    border.quad(p - u, p + u, p + d + .08f * u, p + d - .08f * u, c, 28, .71f);
                    p.x += .046f;
                }
            }
        }
        if (x >= 943 && x <= 1672) {
            strip(11, stone * .78f, 16);
            strip(12, stone, 16);
            strip(13, stone * .55f, 26);
            strip(14, stone * .55f, 26);
            strip(15, stone, 16);
            strip(16, stone * .78f, 16);
            // Opposite grass verge on Langley Park.
            garden.quad(a[18], b[18], at(x, opposite(x) - 4.03f, .121f),
                        at(x - 2, opposite(x - 2) - 4.03f, .121f), stone, 16);
            garden.quad(a[18], b[18], b[18] - V{0, .2f, 0}, a[18] - V{0, .2f, 0}, stone * .71f, 16);
            garden.quad(at(x, opposite(x) - 4.03f, .121f), at(x - 2, opposite(x - 2) - 4.03f, .121f),
                        at(x - 2, opposite(x - 2) - 9, -.125f), at(x, opposite(x) - 9, -.125f), turf, 27);
        }
        a = b;
    }
    // At 00:12–00:24 clipped hedging gives way to rushes and then
    // silver ground cover. The hedge resumes towards Victoria Avenue.
    for (float x = 944; x < 1701; x += .93f + garden.random() * .18f) {
        float z = median(x);
        if (world.onRoad(x, z, .89f))
            continue;
        V p = at(x, z, .072f);
        if (x > 1588 && x < 1648) {
            garden.rush(p, 1.24f + garden.random() * .55f);
        } else {
            bool clipped = x < 1150 || x >= 1648;
            V base = clipped ? V{.322f, .382f, .161f} : V{.546f, .583f, .477f};
            // Reduce individual leaf sprays on the long continuous hedge.
            garden.shrub(p, .66f, clipped ? .72f : .46f + garden.random() * .16f,
                         base * (.86f + .26f * garden.random()), 22);
        }
    }
    // Pair the curved arms in the gaps between palm crowns.
    for (float x : {966.f, 1010.f, 1052.f, 1096.f, 1144.f, 1190.f, 1229.f, 1273.f, 1316.f, 1358.f, 1396.f,
                    1436.f, 1482.f, 1534.f, 1576.f, 1622.f, 1660.f}) {
        float z = median(x);
        if (world.onRoad(x, z, .38f))
            continue;
        Masonry lamp{mesh, at(x, z), along};
        lamp.shaft(0, -.18f, 0, 9.28f, .106f, .058f, silver, 9, 9);
        lamp.shaft(0, 0, 0, .41f, .16f, .14f, silver * .67f, 9, 9);
        for (float side : {-1.f, 1.f}) {
            for (int i = 0; i < 9; i++) {
                auto curve = [&](int j, float h, float d) {
                    float t = j * 10.f * rad;
                    return lamp.at(side * (1.5f - (1.5f + h) * cos(t)), 9.02f + (1.5f + h) * sin(t), d);
                };
                lamp.quad(curve(i, -.042f, 0), curve(i, .042f, 0), curve(i + 1, .042f, 0),
                          curve(i + 1, -.042f, 0), along, silver, 9);
                lamp.quad(curve(i, 0, -.042f), curve(i, 0, .042f), curve(i + 1, 0, .042f),
                          curve(i + 1, 0, -.042f), -lamp.up, silver, 9);
            }
            lamp.box(2.28f * side, 10.481f, .039f, 1.62f, .078f, .078f, silver, 9);
            lamp.box(3.23f * side, 10.382f, .15f, .63f, .17f, .30f, silver * .54f, 9);
            size_t start = mesh.size();
            lamp.box(3.23f * side, 10.362f, .13f, .55f, .02f, .26f, {1.f, .86f, .61f}, 7);
            for (size_t i = start; i < mesh.size(); i += 16)
                mesh[i + 7] = 4.8f;
            V light = lamp.at(3.23f * side, 10.34f, 0);
            lights.push_back(F4{light.x, light.y, light.z, 1.13f});
        }
    }

    // Plain Street and Victoria Avenue both carry a green Freeway blade.
    // The two blades differ by a kilometre. The small blue shield returns
    // on a freestanding yellow post just beyond the 60 sign at 00:20.
    auto shield = [&](Masonry m, float x, float y, float d, float w) {
        auto point = [&](int i, float r) {
            float angle = i * 15.f * rad;
            return m.at(x + w * r * sin(angle), y + w * r * std::min(.77f, cos(angle)), d);
        };
        for (int i = 0; i < 24; i++) {
            m.quad(point(i, .49f), point(i + 1, .49f), point(i + 1, .45f), point(i, .45f), m.front, white);
            m.quad(m.at(x, y, d), point(i, .45f), point(i + 1, .45f), m.at(x, y, d), m.front, blue);
        }
        m.inscription(@"5", x, y, d + .005f, .32f * w, .49f * w, white);
    };
    for (bool plain : {true, false}) {
        float x = plain ? 1731.f : 860.f, z = plain ? 423.65f : drive::center(x) + 7.35f;
        Masonry m{mesh, at(x, z), -across};
        for (float s : {-.99f, .99f})
            m.shaft(s, -.21f, 0, 3.23f, .061f, .058f, green, 9);
        m.box(0, 1.76f, .08f, 3.4f, 1.43f, .056f, white, 12);
        m.panel(0, 1.79f, .085f, 3.34f, 1.37f, green, 12);
        for (float sign : {-1.f, 1.f}) {
            auto edge = [&](float y, float dx, float dz) {
                return m.at(1.68f + (1 - y) * .64f + dx, 2.475f + sign * y * .705f, dz);
            };
            V apex = edge(0, 0, .08f);
            m.quad(apex, edge(1, 0, .08f), edge(0, -.64f, .08f), apex, m.front, green);
            V q = edge(0, -.41f, .092f);
            m.quad(q, edge(1, -.41f, .092f), edge(1, -.02f, .092f), edge(0, -.02f, .092f), m.front, white);
        }
        m.box(0, 3.19f, .069f, 1.98f, .278f, .043f, white);
        m.inscription(@"RIVERSIDE DR", 0, 3.33f, .074f, 1.8f, .154f, ink);
        m.inscription(@"Freeway", -.55f, 2.91f, .094f, 1.72f, .236f, white);
        m.inscription(plain ? @"ENTRIES 3 km" : @"ENTRIES 2 km", -.52f, 2.47f, .094f, 2.04f, .186f, white);
        m.inscription(@"Fremantle", -.52f, 2.04f, .094f, 1.93f, .231f, white);
        shield(m, .932f, 2.49f, .097f, .69f);
    }
    auto verge = [&](float x) { return Masonry{mesh, at(x, centre(x) + 5.78f, .085f), along}; };
    auto limit = verge(1627.f);
    limit.shaft(0, -.18f, 0, 3.07f, .043f, .04f, amber);
    limit.box(0, 2.07f, .067f, .672f, .88f, .035f, white, 12);
    auto circle = [&](int j, float r) {
        float t = j * 15.f * rad;
        return limit.at(r * cos(t), 2.51f + r * sin(t), .075f);
    };
    for (int i = 0; i < 24; ++i)
        limit.quad(circle(i, .297f), circle(i, .23f), circle(i + 1, .23f), circle(i + 1, .297f), along,
                   {.863f, .082f, .059f});
    limit.inscription(@"60", 0, 2.507f, .082f, .377f, .251f, ink);
    auto route = verge(1618.f);
    route.shaft(0, -.21f, 0, 2.67f, .034f, .031f, amber);
    shield(route, 0, 2.54f, .054f, .51f);
    signalWarning(verge(947.f), @"VICTORIA AV");
    signalWarning(Masonry{mesh, at(951, median(951), .11f), along}, @"VICTORIA AV");

    // The opening view looks across the water between the two signals
    // controlling the right turn from Plain Street.
    furniture(mesh, 1, at(1734.72f, 391.14f, .032f), -across);
    furniture(mesh, 1, at(1742.38f, 393.91f, .032f), -across);

    // The left head and its control cabinet are beside the crossing at
    // Victoria Avenue. The street layer supplies the opposite head.
    furniture(mesh, 1, at(869, drive::center(869) + 6.46f, .117f), along);
    furniture(mesh, 1, at(850, drive::center(850) + 6.46f, .117f), along);
    Masonry box{mesh, at(873, drive::center(873) + 8.3f), along};
    box.box(0, 0, .27f, .67f, 1.36f, .54f, {.847f, .83f, .764f});
    box.box(0, 1.36f, .3f, .725f, .045f, .6f, silver);
    for (Point p : {Point{1723.2f, 424.5f}, Point{1271.2f, 250.8f}, Point{1115.5f, 186.6f}}) {
        furniture(mesh, 6, at(p.x, p.y, -.09f), across);
        furniture(mesh, 7, at(p.x + 1.59f, p.y + .6f, -.09f), across);
    }
}
} // namespace motor
