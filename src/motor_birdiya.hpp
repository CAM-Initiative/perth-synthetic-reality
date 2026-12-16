#pragma once
#include "motor_heritage.hpp"
#include "motor_pines.hpp"
#include "motor_river_signs.hpp"
#include <array>

namespace motor {
namespace mounts {
// Local station zero is the bend at the foot of William Street. Positive
// offsets are on the river side. Centres follow the westbound OSM ways
// in portable/drive.gz. Heights always use the ground deck at the Narrows.
struct Station {
    float s, x, z;
};
inline Point axis(float s) {
    static constexpr Station route[] = {{0.0f, -24.5f, -164.4f},
                                        {5.5f, -29.9f, -163.2f},
                                        {22.9f, -47.3f, -163.0f},
                                        {37.4f, -61.8f, -163.6f},
                                        {104.5f, -128.8f, -165.3f},
                                        {141.4f, -165.7f, -163.4f},
                                        {163.3f, -187.5f, -162.1f},
                                        {188.2f, -212.4f, -160.2f},
                                        {220.3f, -244.2f, -155.8f},
                                        {246.7f, -270.2f, -151.4f},
                                        {270.4f, -292.6f, -143.8f},
                                        {288.8f, -310.4f, -138.9f},
                                        {327.8f, -346.5f, -124.2f},
                                        {355.8f, -371.3f, -111.1f},
                                        {385.7f, -395.6f, -93.8f},
                                        {422.3f, -423.0f, -69.5f},
                                        {442.8f, -436.6f, -54.2f},
                                        {479.5f, -458.6f, -24.8f},
                                        {524.2f, -481.4f, 13.7f},
                                        {593.0f, -516.8f, 72.7f},
                                        {669.8f, -554.2f, 139.7f},
                                        {689.3f, -564.8f, 156.1f},
                                        {725.7f, -583.4f, 187.4f},
                                        {749.4f, -599.2f, 205.0f},
                                        {763.4f, -609.1f, 214.9f},
                                        {777.5f, -620.3f, 223.6f},
                                        {819.0f, -656.4f, 243.9f},
                                        {839.6f, -676.2f, 249.9f},
                                        {854.0f, -690.4f, 252.2f},
                                        {867.5f, -703.9f, 252.3f},
                                        {936.7f, -772.3f, 241.8f},
                                        {955.8f, -790.6f, 236.3f},
                                        {974.0f, -808.4f, 232.7f},
                                        {977.3f, -811.6f, 233.4f},
                                        {980.5f, -814.8f, 233.6f},
                                        {1054.9f, -886.6f, 253.1f},
                                        {1075.2f, -906.0f, 259.0f},
                                        {1105.5f, -935.0f, 267.9f},
                                        {1195.9f, -1021.0f, 295.8f},
                                        {1313.0f, -1132.8f, 330.6f},
                                        {1353.6f, -1169.9f, 347.0f},
                                        {1377.7f, -1190.4f, 359.8f},
                                        {1399.8f, -1207.6f, 373.6f},
                                        {1422.6f, -1224.3f, 389.1f},
                                        {1440.8f, -1236.5f, 402.7f},
                                        {1485.3f, -1262.4f, 438.8f},
                                        {1505.9f, -1276.5f, 453.9f},
                                        {1519.0f, -1286.0f, 462.9f},
                                        {1544.1f, -1304.8f, 479.5f},
                                        {1610.9f, -1358.1f, 519.8f},
                                        {1631.0f, -1373.6f, 532.6f},
                                        {1646.5f, -1384.4f, 543.7f},
                                        {1673.0f, -1400.3f, 564.9f},
                                        {1697.0f, -1412.3f, 585.7f},
                                        {1738.7f, -1429.2f, 623.8f},
                                        {1757.4f, -1436.2f, 641.1f},
                                        {1809.2f, -1454.3f, 689.7f},
                                        {1887.9f, -1490.3f, 759.6f},
                                        {1922.0f, -1507.6f, 789.0f},
                                        {1933.4f, -1513.4f, 798.8f},
                                        {2021.3f, -1562.5f, 871.8f},
                                        {2042.5f, -1575.1f, 888.8f},
                                        {2124.9f, -1628.5f, 951.6f},
                                        {2204.9f, -1684.8f, 1008.4f},
                                        {2239.7f, -1711.9f, 1030.2f},
                                        {2274.8f, -1741.0f, 1049.8f},
                                        {2295.1f, -1758.8f, 1059.7f},
                                        {2315.5f, -1776.9f, 1069.0f},
                                        {2356.2f, -1814.8f, 1084.0f},
                                        {2450.9f, -1904.3f, 1114.8f},
                                        {2467.4f, -1919.2f, 1121.8f},
                                        {2489.1f, -1938.2f, 1132.3f},
                                        {2515.3f, -1958.7f, 1148.7f},
                                        {2534.6f, -1971.3f, 1163.3f},
                                        // Scenery beyond the drive grid follows the next bend of OSM
                                        // 4849539, 971062669 and 971062670. The map cut stays at 2534.6 m.
                                        {2550.6f, -1980.4f, 1176.5f},
                                        {2566.2f, -1987.9f, 1190.2f},
                                        {2593.7f, -2000.1f, 1214.8f},
                                        {2614.1f, -2009.2f, 1233.1f},
                                        {2633.1f, -2020.1f, 1248.6f},
                                        {2661.1f, -2039, 1269.2f},
                                        {2689.1f, -2060.6f, 1287.1f},
                                        {2711.9f, -2080.6f, 1297.9f}};
    auto end = std::end(route);
    auto b = std::lower_bound(std::begin(route) + 1, end - 1, s, [](Station q, float d) { return q.s < d; });
    auto a = b - 1;
    return Point{a->x, a->z} + Point{b->x - a->x, b->z - a->z} * ((s - a->s) / (b->s - a->s));
}

inline Point direction(float s) { return simd_normalize(axis(s + 3) - axis(s - 3)); }

// Brewery frontage and enclosed link to the uphill car park. The aerial
// mesh already has the perimeter and roof. Anchor the facing to OSM
// 4990183 and the suspended truss to footway 150811233 (05:21–05:31).
inline void brewery(std::vector<float> &mesh) {
    const V brick{.504f, .293f, .221f}, limestone{.875f, .801f, .663f}, iron{.322f, .14f, .102f};
    const V glass{.204f, .282f, .328f}, up{0, 1, 0};
    auto facade = [&](Point p, Point q, int bays, bool letters = false) {
        float span = simd_length(q - p), pitch = span / bays;
        Point n = left((q - p) / span);
        Masonry m{mesh, {p.x, 0, p.y}, {-n.x, 0, -n.y}};
        // Right axis points along this wall, looking outward to the road.
        float middle = span * .5f;
        m.panel(middle, 1.2f, .063f, span, 16.22f, brick, 25);
        for (float h : {2.1f, 3.8f, 6.65f, 8.91f, 10.85f, 13.99f})
            m.box(middle, h, .176f, span, .206f, .148f, limestone);
        m.box(middle, 15.59f, .222f, span, 1.54f, .26f, limestone);
        m.box(middle, 17.12f, .434f, span, .42f, .56f, brick * .78f);
        if (letters)
            m.inscription(@"THE SWAN BREWERY COMPANY LIMITED", middle, 16.32f, .246f, span * .93f, .917f,
                          iron * .54f);
        for (int j = 0; j < bays; j++) {
            float x = pitch * (j + .5f), w = pitch * .331f;
            m.box(j * pitch, 2.2f, .286f, .22f, 13.4f, .271f, brick * 1.03f, 25);
            for (float y : {4.03f, 9.18f}) {
                float h = y < 6 ? 2.6f : 3.62f;
                m.panel(x, y, .107f, 2 * w, h, glass, 3);
                if (y > 6)
                    m.arch(x, y + h, .197f, w, .15f, .109f, limestone);
                m.box(x, y - .08f, .285f, 2 * w + .28f, .15f, .24f, limestone);
                for (int k = -2; k <= 2; k++)
                    m.panel(x + w * k * .5f, y, .158f, k % 2 ? .043f : .105f, h, limestone);
                for (int k = 1; k <= 2; k++)
                    m.panel(x, y + h * k / 3, .159f, 2 * w, .06f, limestone);
            }
        }
    };
    facade(Point{-1292.9f, 522.5f}, Point{-1310.1f, 498.f}, 6);
    facade(Point{-1310.1f, 498.f}, Point{-1340.6f, 519.4f}, 7);
    facade(Point{-1346.f, 523.8f}, Point{-1354.7f, 529.7f}, 2);
    facade(Point{-1353.8f, 531.4f}, Point{-1372.f, 545.f}, 5, true);
    facade(Point{-1372.f, 545.f}, Point{-1385.f, 564.3f}, 5);
    facade(Point{-1376.3f, 582.4f}, Point{-1396.3f, 593.1f}, 5);
    facade(Point{-1393.4f, 604.1f}, Point{-1404.8f, 609.9f}, 3);

    V east{-1396.8f, 9.51f, 594.7f}, west{-1440.8f, 9.51f, 583.5f};
    V along = simd_normalize(west - east);
    float width = simd_length(east - west);
    Masonry b{mesh, east, simd_cross(along, up)};
    for (float y : {0.f, 3.3f})
        b.box(width / 2, y, 1.66f, width, .25f, 3.32f, iron);
    auto beam = [&](V a, V c, float w) {
        V edge = simd_normalize(simd_cross(c - a, b.front)) * w;
        for (float sign : {-1.f, 1.f}) {
            V k = b.front * w * sign;
            b.quad(a - edge + k, c - edge + k, c + edge + k, a + edge + k, k, iron);
            b.quad(a - k + edge * sign, c - k + edge * sign, c + k + edge * sign, a + k + edge * sign,
                   edge * sign, iron);
        }
    };
    for (float z : {-1.53f, 1.53f}) {
        for (int i = 0; i < 24; ++i) {
            float x = width * i / 24.f;
            b.box(x, .21f, z + .071f, .116f, 3.1f, .142f, iron);
            if (i % 2 == 0) {
                float x2 = x + width / 12;
                beam(b.at(x, i < 8 ? .24f : 3.31f, z), b.at(x2, i < 8 ? 3.31f : .24f, z), .086f);
            }
        }
        b.box(11.85f, -8.13f, z + .19f, .34f, 21.25f, .38f, iron);
        for (float h : {11.2f, 12.67f}) {
            beam(b.at(11.85f, h, z), b.at(.2f, 3.54f, z), .036f);
            beam(b.at(11.85f, h, z), b.at(28.f, 3.54f, z), .036f);
        }
    }
    b.box(width - .25f, -8.f, 2.f, 1.53f, 12.41f, 4, brick, 25);
}
} // namespace mounts

// Tall Norfolk pines beyond the Brewery and the distinctive grove facing
// the river (05:34 and 05:54). City IDs and locations, estimated heights.
inline constexpr QuayPine mountsGrove[] = {
    {6903, -1419.79f, 642.03f, 27, 4.6f, 6},  {6905, -1414.13f, 647.24f, 21, 4, 5},
    {6904, -1421.68f, 651.35f, 25, 4.2f, 7},  {6896, -1606.62f, 955.52f, 23, 3.8f, 5},
    {6895, -1612.29f, 958.96f, 22, 3.6f, 6},  {8783, -1610.02f, 961.73f, 24, 4.3f, 5},
    {27516, -1621.70f, 961.70f, 24, 4.5f, 5}, {6898, -1617.39f, 970.71f, 22, 4, 6},
    {6894, -1622.69f, 969.27f, 25, 4.4f, 5},  {6893, -1625.52f, 975.81f, 22, 4.3f, 6}};
inline bool mountsPine(unsigned id) {
    for (auto &p : mountsGrove)
        if (p.id == id)
            return true;
    return false;
}

inline void birdiya(std::vector<float> &mesh, const World &world, std::vector<F4> &lights,
                    std::array<std::vector<float>, 2> &riverPalms,
                    std::array<std::vector<float>, 5> *trees = nullptr) {
    using namespace mounts;
    const V up{0, 1, 0}, chalk{.877f, .865f, .802f}, silver{.674f, .695f, .703f};
    const V paving{.61f, .585f, .54f}, path{.424f, .253f, .226f}, lawn{.462f, .462f, .294f};
    const V green{.058f, .383f, .23f}, blue{.103f, .294f, .561f}, ink{.082f, .097f, .093f};
    const V yellow{1, .733f, .094f};
    auto at = [&](float s, float offset, float y = 0.f) -> V {
        Point p = axis(s) + left(direction(s)) * offset;
        return {p.x, world.roadHeight(p.x, p.y, false) + y, p.y};
    };
    auto frame = [&](float s, float d) {
        Point f = direction(s);
        return Masonry{mesh, at(s, d), {-f.x, 0, -f.y}};
    };
    auto clear = [&](V p, float dist) { return !world.onRoad(p.x, p.z, dist) && !world.blocked(p.x, p.z); };
    // Staggered flagpoles, the red shoulder on the single-lane section
    // and the separate riverside shared path from 03:43 through 06:22.
    auto strip = [&](float s, float t, float d0, float d1, float k0, float k1, float h, float v, V tint,
                     int material, float dh = 0.f, float dv = 0.f) {
        V a = at(s, d0, h), b = at(s, d1, v), c = at(t, k1, v), d = at(t, k0, h);
        c.y += dv;
        d.y += dh;
        V n = simd_normalize(simd_cross(b - a, d - a));
        if (n.y < 0)
            n = -n;
        auto put = [&](V p, float u, float q) {
            mesh.insert(mesh.end(), {p.x, p.y, p.z, float(material), n.x, n.y, n.z, 20, u, q, 0, 0, tint.x,
                                     tint.y, tint.z, 0});
        };
        put(a, d0, s);
        put(b, d1, s);
        put(c, k1, t);
        put(c, k1, t);
        put(d, k0, t);
        put(a, d0, s);
    };
    auto band = [&](float s, float t, float d0, float d1, float h, float v, V tint, int material) {
        strip(s, t, d0, d1, d0, d1, h, v, tint, material);
    };
    for (float s = 108; s < 866; s += 2) {
        float a = 1.75f + 1.75f * smooth((s - 651) / 19), b = 1.75f + 1.75f * smooth((s + 2 - 651) / 19);
        auto verge = [&](float u, float w, float h, float v, V tint, int mat) {
            strip(s, s + 2, a + u, a + w, b + u, b + w, h, v, tint, mat);
        };
        verge(-.04f, 1.95f, .008f, .011f, path, 38);
        verge(-.04f, .075f, .019f, .019f, chalk, 31);
        verge(1.95f, 2.01f, -.01f, .125f, paving, 16);
        verge(2.01f, 2.23f, .125f, .125f, paving, 16);
        // Cover the stepped, classified pavement pixels behind the
        // shoulder. Taper the grass before the two red paths converge.
        auto width = [](float s) { return 2.62f + 5.96f * smooth((651 - s) / 103); };
        strip(s, s + 2, a + 2.23f, a + width(s), b + 2.23f, b + width(s + 2),
              .125f, .096f, lawn, 27);
        strip(s, s + 2, a + width(s), a + width(s) + .33f, b + width(s + 2),
              b + width(s + 2) + .33f, .096f, -.09f, lawn, 27);
    }
    // The median is grass beneath the line of Washingtonias. Cover the
    // classified aerial pixels up to the edge of the opposite footway.
    for (float s = 272; s < 658; s += 2) {
        band(s, s + 2, -1.79f, -1.92f, -.032f, .136f, paving, 16);
        band(s, s + 2, -1.92f, -2.11f, .136f, .136f, paving, 16);
        band(s, s + 2, -2.11f, -3.2f, .135f, .15f, lawn, 27);
        band(s, s + 2, -3.2f, -6.39f, .15f, .143f, lawn, 27);
        band(s, s + 2, -6.39f, -6.72f, .143f, -.09f, lawn, 27);
    }
    // A flush edge line on either side of the chevrons. The station axis
    // follows the uphill carriageway here. The cruise stays on 54/2358
    // until the lanes merge again near the flagpoles.
    // The painted islands are flush asphalt between the two graph edges.
    const V asphalt{.242f, .249f, .258f};
    for (float s = 876; s < 928; s += 2) {
        float l = (s - 867.5f) * .122f;
        strip(s, s + 2, l + 1.69f, l + 1.79f, l + 1.934f, l + 2.034f, .013f, .013f, chalk, 31);
        if (s < 901)
            continue;
        strip(s, s + 2, l - 1.79f, l - 1.69f, l - 1.546f, l - 1.446f, .013f, .013f, chalk, 31);
        strip(s, s + 2, 1.35f, l - 1.45f, 1.35f, l - 1.206f, -.008f, -.008f, asphalt, 8);
        if (int(s) % 4 == 0)
            strip(s, s + 1.5f, 1.46f, 1.83f, l - 1.83f, l - 1.46f, .018f, .018f, chalk, 31);
    }
    // Centre offsets sampled from OSM cycleways 4728561 and 24377736.
    // Beside the brewery the red walk follows the foot of the facade.
    struct Verge {
        float s, d;
    };
    constexpr Verge bank[] = {
        {5, 18},       {30, 9.2f},     {70, 12.5f},    {111, 16},    {192, 19.7f},  {275, 28.35f},
        {408, 35.4f},  {537, 20.8f},   {577, 12.8f},   {657, 10.4f}, {735, 8.1f},   {773, 7.7f},
        {851, 7.4f},   {892, 9.4f},    {932, 12.5f},   {970, 25.1f}, {1021, 20.5f}, {1101, 12.34f},
        {1182, 10.9f}, {1221, 9.3f},   {1261, 7.4f},   {1301, 7.2f}, {1342, 6.7f},  {1383, 6.7f},
        {1424, 7.4f},  {1465, 8.1f},   {1519, 8.1f},   {1540, 6.7f}, {1675, 6.7f},
        {1690, 9.1f},  {1702, 9.1f},   {1782, 12.8f},
        {1821, 8.f},   {1901, 7.f},    {1980, 7.3f},   {2020, 8.2f}, {2098, 19.3f}, {2137, 21.5f},
        {2177, 21.7f}, {2214, 19.6f},  {2252, 14.88f}, {2291, 9.2f}, {2330, 7.7f},  {2370, 7.4f},
        {2410, 8.1f},  {2450, 10.03f}, {2493, 9.f},    {2534.35f, 7.2f}, {2711.35f, 7.2f}};
    for (size_t i = 1; i < std::size(bank); ++i) {
        auto a = bank[i - 1], b = bank[i];
        for (float s = a.s; s < b.s; s += 3.f) {
            float t = std::min(s + 3.f, b.s), slope = (b.d - a.d) / (b.s - a.s);
            float u = a.d + (s - a.s) * slope, v = a.d + (t - a.s) * slope;
            // The lane and the path run under the elevated bridge.
            if ((s < 866 || (s > 946 && s < 2534)) &&
                (!clear(at(s, u), 1.64f) || !clear(at(t, v), 1.64f)))
                continue;
            // The green strip at the footbridge replaces the generic
            // raised pavement. Carry the red surface up to its lip.
            auto approach = [](float x) { return smooth((x - 1635) / 12) * smooth((1778 - x) / 16); };
            float level = .037f + .134f * approach(s), rise = .134f * (approach(t) - approach(s));
            if ((s > 1197 && s < 1437) || s > 1646) {
                // Run out the third lane smoothly. The old abrupt 1.75 m
                // step left a hole in the kerb and clipped the red path.
                auto kerb = [](float x) { return 3.55f + 1.75f * smooth((1313 - x) / 26); };
                float k = kerb(s), l = kerb(t);
                strip(s, t, k, k + .072f, l, l + .072f, -.06f, .123f, paving, 16);
                float lip = .128f + .039f * approach(s), slope = .039f * (approach(t) - approach(s));
                strip(s, t, k + .072f, k + .252f, l + .072f, l + .252f, .123f, lip, paving, 16, 0, slope);
                strip(s, t, k + .252f, u - 1.52f, l + .252f, v - 1.52f,
                      lip, level, lawn, 27, slope, rise);
                strip(s, t, u + 1.52f, u + 2.98f, v + 1.52f, v + 2.98f, level, -.095f, lawn, 27, rise);
            }
            if (s > 825 && s < 1160) {
                for (float sign : {-1.f, 1.f})
                    strip(s, t, u + sign * 1.51f, u + sign * 2.54f, v + sign * 1.51f, v + sign * 2.54f, .035f,
                          -.014f, paving * .85f, 23);
            }
            strip(s, t, u - 1.52f, u + 1.52f, v - 1.52f, v + 1.52f, level, level, path, 38, rise, rise);
            if (s > 565 && s < 1180)
                strip(s, t, u - .038f, u + .038f, v - .038f, v + .038f, .046f, .046f, chalk, 31);
        }
    }
    // Keep the end of the playable road from cutting off mid-frame.
    // The opposing road (OSM 35062571) reaches the cut a few metres
    // earlier. Continue both carriageways, with a narrow raised median.
    for (float s = 2528.35f; s < 2709; s += 3) {
        for (float mid : {-9.1f, 0.f}) {
            if (mid == 0 && s < 2534)
                continue;
            size_t begin = mesh.size();
            band(s, s + 3, mid - 3.5f, mid + 3.5f, .003f, .003f, asphalt, 17);
            for (size_t k = begin; k < mesh.size(); k += 16) {
                mesh[k + 7] = 3.5f;
                mesh[k + 8] -= mid;
                mesh[k + 15] = 3.5f;
            }
            if (int(s) % 12 == 2)
                band(s, s + 3, mid - .052f, mid + .052f, .012f, .012f, chalk, 31);
        }
        band(s, s + 3, -5.6f, -5.45f, .002f, .13f, paving, 16);
        band(s, s + 3, -5.45f, -3.65f, .13f, .13f, paving, 23);
        band(s, s + 3, -3.65f, -3.5f, .13f, .002f, paving, 16);
    }
    // Dark safety fence along the scarp, visible above the opposite lane
    // behind the trees in the final stretch of Mounts Bay Road (05:48–06:22).
    for (float s = 2000; s < 2530; s += 3) {
        float d = -15.6f;
        if (!clear(at(s, d), .5f) || !clear(at(s + 3, d), .5f))
            continue;
        auto post = frame(s, d);
        post.shaft(0, -.26f, 0, 2.1f, .044f, .037f, ink, 6);
        for (float h : {.33f, 1.77f})
            band(s, s + 3, d, d + .04f, h, h + .045f, ink, 9);
    }
    // Railing on the water's edge, precast median at the brewery and
    // white chevron islands marking the merge west of the bridges.
    for (float s = 1280; s < 1416; s += 2) {
        auto post = frame(s, 5.43f);
        if (!clear(post.origin, .1f))
            continue;
        post.shaft(0, -.18f, 0, 1.29f, .041f, .032f, ink, 6, 9);
        for (float h : {.48f, 1.04f})
            band(s, s + 2, 5.4f, 5.46f, h, h + .05f, silver, 9);
    }
    for (float s = 1524; s < 2028; s += 3) {
        band(s, s + 3, -3.44f, -3.33f, .018f, .018f, chalk, 31);
        if (!clear(at(s, -4.2f), .35f) || !clear(at(s + 3, -4.2f), .35f))
            continue;
        for (float side : {-1.f, 1.f})
            band(s, s + 3, -4.2f + .32f * side, -4.2f + .15f * side, -.13f, .82f, paving, 16);
        band(s, s + 3, -4.35f, -4.05f, .82f, .82f, chalk, 16);
    }
    // The merge separates westbound traffic coming from the city and
    // the left-hand lane under the bridge. The axis here follows the
    // city carriageway. Keep all the hatching inside its painted island.
    for (float s = 1015; s < 1068; s += 4) {
        float outer = 9.42f - (s - 1015) * .094f, next = outer - .376f;
        strip(s, s + 4, 3.27f, outer + .18f, 3.27f, next + .18f, -.008f, -.008f, asphalt, 8);
        strip(s, s + 4, outer, outer + .11f, next, next + .11f, .02f, .02f, chalk, 31);
        band(s, s + 4, 3.41f, 3.52f, .026f, .026f, chalk, 31);
        strip(s, s + 1.8f, 3.42f, 3.87f, outer - .58f, outer - .13f, .031f, .031f, chalk, 31);
    }
    // The approach sign at 03:37 and the second, narrower fork board
    // just before the Narrows at 04:31.
    auto board = [&](float s, float d, float w, float h, V face) {
        auto m = frame(s, d);
        for (float x : {-w * .32f, w * .32f})
            m.shaft(x, -.37f, 0, h + 1.79f, .084f, .074f, face, 8, 9);
        m.box(0, 1.52f, .16f, w, h, .105f, chalk);
        m.panel(0, 1.552f, .166f, w - .064f, h - .064f, face, 12);
        return m;
    };
    auto title = [&](Masonry &m, NSString *text, float x, float y, float w) {
        m.panel(x, y - .146f, .174f, w, .292f, chalk);
        m.inscription(text, x, y, .183f, w - .10f, .205f, green);
    };
    auto arrow = [&](Masonry &m, float x, float side, float start, float rise) {
        m.panel(x, 1.71f, .19f, .081f, start - 1.71f, chalk);
        V a = m.at(x, start, .19f), b = m.at(x + .52f * side, start + rise, .19f);
        V normal = simd_normalize(simd_cross(m.front, b - a));
        V u = .041f * normal;
        m.quad(a - u, a + u, b + u, b - u, m.front, chalk);
        m.quad(b - normal * .14f, b + normal * .14f, b + simd_normalize(b - a) * .197f, b - normal * .14f,
               m.front, chalk);
    };
    auto fork = board(61, 7.1f, 5.29f, 2.45f, green);
    title(fork, @"BIRDIYA DR", -1.72f, 2.96f, 1.57f);
    fork.inscription(@"Fremantle", -1.72f, 2.55f, .185f, 1.53f, .233f, chalk);
    fork.panel(-1.72f, 1.78f, .175f, 1.69f, .587f, blue);
    fork.inscription(@"CONVENTION", -1.72f, 2.205f, .187f, 1.51f, .177f, chalk);
    fork.inscription(@"CENTRE", -1.72f, 1.946f, .187f, 1.06f, .179f, chalk);
    title(fork, @"KWINANA FWY", 1.68f, 2.96f, 1.72f);
    fork.inscription(@"Rockingham", 1.68f, 2.53f, .185f, 1.68f, .236f, chalk);
    arrow(fork, -.176f, -1, 3.03f, .49f);
    arrow(fork, .18f, 1, 3.03f, .49f);
    auto turn = board(808, -7.37f, 3.83f, 3.31f, green);
    title(turn, @"MOUNTS BAY RD", .16f, 4.43f, 2.63f);
    title(turn, @"MOUNTS BAY RD", .61f, 3.22f, 2.33f);
    turn.inscription(@"Fremantle", .15f, 4.06f, .19f, 1.91f, .237f, chalk);
    turn.inscription(@"City Centre", .66f, 2.83f, .19f, 1.81f, .237f, chalk);
    turn.panel(.66f, 1.89f, .174f, 2.13f, .655f, blue);
    turn.inscription(@"CONVENTION", .66f, 2.39f, .192f, 1.9f, .19f, chalk);
    turn.inscription(@"CENTRE", .66f, 2.082f, .192f, 1.03f, .191f, chalk);
    turn.panel(-1.48f, 1.66f, .182f, .083f, 2.08f, chalk);
    V tip = turn.at(-1.48f, 4.02f, .182f);
    turn.quad(tip, tip + turn.right * .146f - .284f * up, tip - turn.right * .146f - .284f * up, tip,
              turn.front, chalk);
    arrow(turn, -1.032f, 1, 2.54f, .22f);
    auto merging = frame(1023, 6.34f);
    merging.shaft(0, -.16f, 0, 2.68f, .046f, .04f, silver, 7, 9);
    V join = merging.at(0, 2.42f, .051f);
    merging.quad(join + .79f * up, join + .79f * merging.right, join - .79f * up, join - .79f * merging.right,
                 merging.front, yellow);
    merging.panel(.04f, 2.01f, .067f, .103f, .72f, ink);
    auto tipAt = [&](float x, float y) { return merging.at(x, y, .071f); };
    merging.quad(tipAt(0, 2.92f), tipAt(-.17f, 2.63f), tipAt(.17f, 2.63f), tipAt(0, 2.92f), merging.front,
                 ink);
    merging.quad(tipAt(-.37f, 2.23f), tipAt(-.28f, 2.16f), tipAt(.093f, 2.51f), tipAt(.02f, 2.58f),
                 merging.front, ink);
    auto warn = board(1094, 9.41f, 3.37f, .952f, chalk);
    warn.inscription(@"SPEED CAMERAS", 0, 2.186f, .20f, 2.62f, .234f, ink);
    warn.inscription(@"USED IN THIS AREA", 0, 1.818f, .20f, 2.96f, .226f, ink);
    auto limit = frame(1268, 6.29f);
    limit.shaft(0, -.3f, 0, 2.8f, .048f, .041f, silver, 7, 9);
    limit.box(0, 1.7f, .113f, .965f, 1.12f, .052f, chalk);
    auto circle = [&](int i, float r) {
        return limit.at(r * cos(i * 15 * rad), 2.26f + r * sin(i * 15 * rad), .121f);
    };
    for (int i = 0; i < 24; ++i)
        limit.quad(circle(i, .359f), circle(i, .443f), circle(i + 1, .443f), circle(i + 1, .359f),
                   limit.front, V{.81f, .117f, .07f});
    limit.inscription(@"60", 0, 2.247f, .14f, .537f, .329f, ink);

    // Westbound single arms turn into double arms near the underpass.
    for (float s = 48; s < 2530; s += 38) {
        if ((s > 842 && s < 976) || fabsf(s - 1094) < 7)
            continue;
        float d = s < 800 ? 4.87f : s < 842 ? -5.06f : 5.14f;
        // Leave the painted splitter between the two merging lanes free.
        if (s > 972 && s < 1074)
            d = 19.2f - .093f * (s - 972);
        auto post = frame(s, d);
        if (!clear(post.origin, .5f))
            continue;
        quayLamp(post, d > 0 ? 1 : -1, lights, false);
        if (s > 620 && s < 850) {
            float side = d > 0 ? -1 : 1;
            post.box(side * 1.59f, 9.18f, .045f, 3.18f, .085f, .09f, silver, 9);
            post.box(side * 3.23f, 9.1f, .18f, .62f, .138f, .36f, ink, 9);
        }
    }
    // The white civic pennants line the median above the stone cutting.
    for (float s = 1018; s < 1264; s += 23) {
        auto mast = frame(s, -7.3f);
        if (!clear(mast.origin, .65f))
            continue;
        mast.shaft(0, -.22f, 0, 11.7f, .079f, .035f, silver, 8, 9);
        for (int j = 0; j < 8; j++) {
            auto flag = [&](int k, float h) {
                return mast.at(k * .281f, 11.21f - h + .1f * sin(k * .7f + s), .21f * sin(k * .51f + s));
            };
            mast.quad(flag(j, 0), flag(j + 1, 0), flag(j + 1, 1.35f), flag(j, 1.35f), mast.front,
                      j < 2 ? blue : chalk);
        }
    }
    // Additional supports behind the shared path match the regular pier
    // rhythm visible from underneath both spans (04:38). Clear the live lane.
    // Across the two road decks and rail deck at z=261 m. Their centres
    // are x=-725.4, -744.8 and -762.4 respectively (geo/bridges.py).
    // A road query would count the elevated decks as well as the lower
    // street. The pier row is on the water side of the path, at least
    // seven metres clear of the path taken by a westbound car.
    for (float x : {-718.f, -731.f, -742.f, -747.f, -756.f, -769.f}) {
        float z = 261.f;
        Masonry pier{mesh, {x, -.25f, z}, {.988f, 0, .154f}};
        float t = (z - 189.f) / 359.f;
        float h = 3.8f + 18.4f * t * (1.f - t) - pier.origin.y;
        pier.box(0, 0, .586f, 1.32f, h - .71f, 1.172f, paving);
        pier.box(0, h - .74f, .91f, 2.16f, .658f, 1.82f, paving);
    }
    // Yellow signal uprights beyond the freeway turn at 03:48.
    for (float s = 225; s < 242; s += 11) {
        auto signal = frame(s, -4.46f);
        if (!clear(signal.origin, .56f))
            continue;
        signal.shaft(0, -.19f, 0, 4.f, .087f, .06f, yellow, 8);
        signal.box(0, 2.92f, .079f, .73f, 1.37f, .164f, chalk);
        signal.panel(0, 2.96f, .099f, .65f, 1.29f, ink);
        for (int j = 0; j < 3; ++j) {
            V centre = signal.at(0, 3.19f + .4f * j, .134f);
            V bulb = j == 0 ? V{.12f, .65f, .295f} : j == 1 ? V{.392f, .286f, .123f} : V{.312f, .119f, .09f};
            auto rim = [&](int k) {
                return centre + .143f * (signal.right * cos(k * 30.f * rad) + up * sin(k * 30.f * rad));
            };
            for (int k = 0; k < 12; ++k)
                signal.quad(centre, rim(k), rim(k + 1), centre, signal.front, bulb, 9);
        }
    }
    // The dark teal vertical pennant at the Brewery entrance (05:28).
    auto pennant = frame(1668, 4.86f);
    pennant.shaft(0, -.19f, 0, 5.94f, .063f, .047f, ink, 9, 9);
    pennant.box(0, 5.54f, .127f, .29f, .163f, .232f, ink, 9);
    pennant.box(-.433f, 2.12f, .03f, .84f, 3.21f, .037f, {.043f, .229f, .273f}, 12);
    Masonry lettering{mesh, pennant.at(-.44f, 3.73f, .044f), pennant.front, -pennant.right};
    lettering.inscription(@"Tattarang", 0, 0, .009f, 2.55f, .383f, chalk);
    // The sculptural fan palms use the existing surveyed stems. Fill
    // a pair of gaps where the kerb adjustment displaced two trees.
    for (float s : {466.2f, 478.9f}) {
        V loc = at(s, -3.84f, -.21f);
        auto &fans = riverPalms[0];
        bool present = false;
        for (size_t i = 0; i < fans.size(); i += 8) {
            Point v{fans[i] - loc.x, fans[i + 2] - loc.z};
            if (simd_length_squared(v) < 16)
                present = true;
        }
        if (!present && clear(loc, .57f))
            fans.insert(fans.end(), {loc.x, loc.y, loc.z, 1.26f, s * .14f, .94f, .97f, .91f});
    }
    // The survey's five Hill's figs (6879–6874) fall partly on the
    // rasterised cycleway. At 06:05–06:21 the pale trunks are on the
    // *grass* between road and path. Match existing instances before
    // adding a missed stem. Estimate crown sizes from the dashcam.
    if (trees) {
        struct Stem {
            float s, d, height;
            int model;
        };
        constexpr Stem grove[] = {{2179, 6.2f, 14.4f, 0}, {2188, 6.9f, 15.2f, 0},
                                  {2335, 5.03f, 15.7f, 0}, {2405, 5.37f, 14.6f, 0},
                                  {2420, 5.72f, 13.7f, 0}, {2479, 6.14f, 14.8f, 2},
                                  {2493, 6.67f, 15.3f, 2}, {2512, 5.66f, 11.8f, 2}};
        for (auto stem : grove) {
            V p = at(stem.s, stem.d, -.27f);
            if (!clear(p, .5f))
                continue;
            bool found = false;
            for (int model = 0; model < 4; ++model) {
                auto &group = (*trees)[model];
                for (size_t i = 0; i < group.size(); i += 8) {
                    Point delta{group[i] - p.x, group[i + 2] - p.z};
                    if (simd_length_squared(delta) > 16.f)
                        continue;
                    constexpr float heights[] = {11.59f, 9.61f, 14.05f, 9.24f};
                    group[i] = p.x;
                    group[i + 1] = p.y;
                    group[i + 2] = p.z;
                    group[i + 3] = std::max(group[i + 3], stem.height / heights[model]);
                    found = true;
                    break;
                }
                if (found)
                    break;
            }
            if (!found) {
                auto &v = (*trees)[stem.model];
                float scale = stem.height / (stem.model ? 14.05f : 11.59f);
                v.insert(v.end(), {p.x, p.y, p.z, scale, stem.s * .18f, 1.02f, .99f, .91f});
            }
        }
    }
    brewery(mesh);
    grovePines(mesh, world, mountsGrove);
}
} // namespace motor
