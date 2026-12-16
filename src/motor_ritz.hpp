#pragma once
#include "motor_heritage.hpp"
#include "motor_riverside.hpp"

namespace motor {
namespace quayHotel {
// The hotel has a tall, sloping northern crown. On the two residential
// lobes the taller crown faces the river. The silhouettes are estimated
// from the hotel gallery and the views across Barrack Square.
inline float crown(V p, bool hotel) {
    if (!hotel)
        return .8f - 12.6f * smooth((-p.z - 109.f) / 8.8f);
    // The glazed return at the southern end of this slope has a level head.
    return std::clamp((-p.z - 220.f) * .37f, -4.8f, 4.8f);
}

inline std::vector<V> outline(NSDictionary *source, NSString *id) {
    NSArray *ring = source[id];
    if (ring.count < 4)
        throw std::runtime_error("Missing Elizabeth Quay building outline");
    std::vector<V> points;
    for (NSArray *p in ring)
        points.push_back(V{[p[0] floatValue], 0, [p[1] floatValue]});
    if (simd_distance(points.front(), points.back()) < .001f)
        points.pop_back();
    float area = 0;
    for (size_t i = 0; i < points.size(); ++i)
        area += simd_cross(points[i], points[(i + 1) % points.size()]).y;
    if (area > 0)
        std::reverse(points.begin(), points.end());
    return points;
}

constexpr V up{0, 1, 0}, silver{.69f, .71f, .72f}, bronze{.51f, .299f, .178f}, basalt{.115f, .126f, .134f},
    limestone{.811f, .759f, .669f}, ivory{.94f, .90f, .82f};
inline V facing(V a, V b) { return simd_normalize(simd_cross(up, b - a)); }

// Each panel carries the dimensions of its curtain wall grid in metres.
inline void glass(Masonry &m, float x, float y, float d, float w, float h, V tint, float bay, float level) {
    size_t first = m.out.size();
    m.panel(x, y, d, w, h, tint, 32);
    for (size_t i = first; i < m.out.size(); i += 16) {
        m.out[i + 7] = bay;
        m.out[i + 8] -= x - w / 2;
        m.out[i + 9] -= y;
        m.out[i + 15] = level;
    }
}

// Barrack Street from south to north. At the turn (2:05–2:14) the lower
// floors sit BEHIND the sandstone blades. The street corners, vehicle court
// and deep returns use the same local frame as the surveyed hotel footprint.
constexpr V kimberley{.913f, .771f, .696f}, copper{.818f, .493f, .293f}, brass{.879f, .706f, .478f};
constexpr int sandstone = 36, foldedMetal = 37;

inline void light(Masonry &m, float x, float y, float z, float width, float depth, float power) {
    size_t first = m.out.size();
    m.box(x, y, z, width, .029f, depth, {1, .79f, .55f}, 14);
    for (size_t i = first; i < m.out.size(); i += 16)
        m.out[i + 7] = power;
}

// Deep reveals, with separate soffits and jambs so the frames cast shadows.
inline void surround(Masonry &m, float x, float y, float d, float w, float h, float depth, float rim, V col) {
    for (float s : {-1.f, 1.f}) {
        m.box(x + s * (w - rim) * .5f, y, d, rim, h, depth, col);
        m.box(x, y + (s > 0 ? h - rim : 0), d, w - 2 * rim, rim, depth, col);
    }
}

// Alternating full-height battens and short brass links on the ballroom screens.
inline void screen(Masonry &m, float x, float y, float d, float w, float h) {
    surround(m, x, y, d, w, h, .32f, .156f, copper);
    float dx = (w - .312f) / 8;
    for (int i = 0; i < 8; ++i) {
        float u = x + (i - 4) * dx;
        if (i)
            m.box(u, y + .156f, d - .025f, i % 3 ? .064f : .134f, h - .312f, .21f, i % 3 ? brass : copper);
        for (int j = 0; j < 2; ++j)
            m.box(u + dx * .5f, y + h * (.14f + .085f * ((3 * i + j) % 4) + .45f * j), d - .075f, dx - .052f,
                  .046f, .074f, brass);
    }
}

inline void forecourt(Masonry &m, float span) {
    // The cars sit inside the building line. Both rows of stone piers
    // return to a continuous shopfront in the shade of the porte-cochère.
    float width = span * 6;
    m.box(width * .5f, -.14f, 1.29f, width, .38f, 11.95f, {.418f, .389f, .368f}, 23);
    m.box(width * .5f, 5.88f, .86f, width, .43f, 11.55f, {.522f, .447f, .397f});
    m.box(width + .25f, -.1f, .67f, .55f, 6.26f, 11.25f, kimberley, sandstone);
    for (int i = 0; i < 6; ++i) {
        float x = (i + .5f) * span;
        m.panel(x, .04f, -10.41f, span + .02f, 5.94f, {.135f, .111f, .086f}, 24);
        m.box(x - .5f * span, .06f, -9.82f, .75f, 5.87f, .68f, kimberley, sandstone);
        for (int k = -2; k <= 2; ++k)
            m.box(x + k * span * .17f, .2f, -10.2f, .09f, 5.7f, .225f, bronze);
        m.box(x, 3.47f, -10.24f, span, .11f, .2f, brass, 9);
        for (float d : {-1.4f, -4.65f, -8.35f}) {
            m.box(x, 5.837f, d + .055f, .29f, .061f, .29f, basalt);
            light(m, x, 5.824f, d, .19f, .17f, 3.3f);
        }
        light(m, x, 5.77f, -9.46f, span - .87f, .049f, 1.52f);
    }
    // A revolving glass door and matching bronze drum.
    float door = span * 1.5f;
    m.shaft(door, 3.27f, -9.49f, .38f, 1.52f, 1.52f, bronze, 32, 9);
    for (int i = 0; i <= 12; ++i) {
        float a = i * float(M_PI) / 12;
        m.shaft(door + 1.39f * cosf(a), .19f, -9.49f + 1.39f * sinf(a), 3.11f, .022f, .022f, brass);
    }
    for (int i = 0; i < 3; ++i) {
        V p = m.at(i == 0 ? 3.61f : i == 1 ? 11.3f : 21.7f, .235f, i == 1 ? -4.11f : -5.76f);
        std::vector<float> car;
        driveCar(car, p.x, p.y, p.z, atan2f(m.right.x, -m.right.z) / rad + (i == 0 ? 6 : 0),
                 i == 1 ? V{.178f, .198f, .24f} : V{.867f, .864f, .828f}, i != 1);
        auto parked = parkedCarMesh(car);
        for (size_t j = 0; j < parked.size(); j += 16)
            if (parked[j + 3] == 14)
                parked[j + 7] = 0;
        m.out.insert(m.out.end(), parked.begin(), parked.end());
    }
    for (int k = 0; k < 3; ++k)
        m.box(3.55f, .012f, 2.37f - .36f * k, 5.87f, .14f + k * .044f, .37f, limestone, sandstone);

    // Low street sign mounted independently of the building. Keep a clear
    // pedestrian passage in front of the planted edge.
    float plaque = span + 1.36f;
    m.box(plaque, .02f, 2.47f, 2.92f, 1.26f, .22f, basalt);
    m.box(plaque, .27f, 2.48f, 2.94f, 1.04f, .235f, limestone, sandstone);
    m.inscription(@"THE RITZ-CARLTON", plaque, .67f, 2.493f, 2.61f, .183f, basalt);
    m.inscription(@"PERTH", plaque, .438f, 2.493f, .58f, .092f, basalt);
    for (int i = 0; i < 5; ++i)
        m.box(plaque + (i - 2) * .061f, .926f, 2.498f, .047f, i % 2 ? .082f : .155f, .024f, bronze);
    riverside::Planting garden{{m.out}};
    for (int i = 1; i < 6; ++i) {
        float x = (i + .5f) * span;
        m.box(x, -.19f, 2.12f, span - .02f, .68f, 2.06f, {.481f, .397f, .326f}, sandstone);
        m.box(x, .49f, 2.032f, span - .14f, .043f, 1.88f, {.181f, .14f, .115f});
        for (int j = 0; j < 9; ++j) {
            V p = m.at(x + (j - 4) * span / 9, .52f, 1.39f + .23f * garden.random());
            garden.shrub(p, .69f, .66f + .48f * garden.random(), {.281f, .429f, .161f}, 38);
            if (j == 2 || j == 6)
                garden.shrub(p - m.front * .48f, .89f, .97f + .66f * garden.random(), {.143f, .323f, .132f}, 54);
            if (j % 2)
                garden.rush(p - .67f * m.front, 1.87f + garden.random());
        }
    }
}

inline void streetFacade(Masonry m, float width) {
    m.origin -= m.right * (width * .5f);
    constexpr int bays = 9;
    float span = width / bays;
    forecourt(m, span);
    for (int i = 0; i <= bays; ++i) {
        float x = i * span;
        // Stepped fins cantilever beyond the inner supports at pavement level.
        bool end = i == 0 || i >= 6;
        float edge = end ? .86f : -1.35f;
        float h = i == 0 || i == 4 ? 19.04f : 16.8f;
        m.box(x, -.23f, edge, .83f, 3.54f, end ? 2.38f : 1.45f, kimberley, sandstone);
        m.box(x, 3.31f, 1.34f, .84f, h - 3.31f, 4.18f, kimberley, sandstone);
        // Recessed horizontal joints wrap the three exposed sides of each pier.
        for (float y = 3.31f; y < h; y += 1.96f)
            m.box(x, y, 1.345f, .852f, .031f, 3.18f, kimberley * .51f);
        if (i == bays)
            break;
        x += span * .5f;
        bool penthouse = i == 0 || i == 3;
        V trim = i == 0 ? silver * 1.23f : copper;
        float w = span - .835f;
        // Drop-off, acoustic relief and service access seen in succession.
        if (i >= 6) {
            if (i == 6) {
                m.box(x, -.25f, .745f, w + .018f, 10.94f, 1.3f, ivory, foldedMetal);
            } else {
                m.box(x, -.23f, -.61f, w + .02f, 6.52f, .56f, kimberley, sandstone);
                m.panel(x, .12f, -.566f, w - .47f, 4.42f, basalt);
                for (int j = 0; j < 31; ++j)
                    m.panel(x, .2f + .138f * j, -.524f, w - .6f, .074f, bronze * .69f);
            }
        }
        if (i != 6) {
            m.box(x, 5.93f, .39f, w + .03f, .32f, 2.13f, bronze);
            glass(m, x, 6.24f, i < 2 ? -.57f : .19f, w + .03f, 4.31f, V{.39f, .378f, .362f}, w / 4, 4.31f);
            if (i < 2)
                screen(m, x, 6.25f, .26f, w, 4.26f);
            else
                for (int j = -1; j <= 1; ++j)
                    m.box(x + j * w / 4, 6.22f, .29f, .063f, 4.27f, .112f, silver, 9);
        }
        m.box(x, 10.42f, -.41f, w + .026f, 5.15f, .49f, basalt);
        // Close the reveal above the deep windows below the balustrade.
        m.box(x, 15.44f, 1.28f, w, .125f, 2.09f, bronze);
        if (i < 2 || i > 5) {
            for (int j = 0; j < 33; ++j)
                m.panel(x, 10.78f + .136f * j, -.36f, w - .11f, .052f, basalt * 1.52f);
            surround(m, x, 10.45f, 1.63f, w, 5.12f, 2.1f, .215f, trim);
            for (float k : {-1.f, 1.f})
                m.box(x + k * w / 6, 10.63f, 1.62f, .136f, 4.74f, 2.08f, trim);
        } else {
            glass(m, x, 10.49f, -.29f, w, 5.05f, V{.235f, .187f, .14f}, w / 3, 5.05f);
            screen(m, x, 10.45f, 1.63f, w, 5.12f);
            for (float side : {-1.f, 1.f})
                m.box(x + side * (w - .22f) * .5f, 10.46f, 1.27f, .21f, 5.1f, 1.76f, bronze);
        }
        if (penthouse) {
            surround(m, x, 15.55f, 1.63f, w, 3.92f, 2.27f, .255f, trim);
            glass(m, x, 15.62f, -.49f, w, 3.72f, V{.376f, .411f, .442f}, w / 3, 3.72f);
            m.panel(x, 15.87f, 1.153f, w - .37f, 1.1f, {.54f, .587f, .629f}, 33);
            m.box(x, 16.93f, 1.18f, w - .34f, .051f, .078f, silver, 9);
        } else {
            m.panel(x, 15.53f, .5f, w + .02f, 1.24f, {.52f, .524f, .497f}, 33);
            m.box(x, 16.765f, .54f, w, .069f, .11f, silver, 9);
        }
    }
}

// The return facing the pedestrian mall has mostly solid pink sandstone,
// interrupted by the opening into the court and narrow horizontal windows.
inline void southFacade(Masonry m, float width, const World &world) {
    m.origin += m.right * (width * .5f);
    m.box(-.83f, -.32f, .42f, 2.02f, 17.18f, 1.94f, kimberley, sandstone);
    m.box(-6.29f, 5.81f, .413f, 9.21f, 6.95f, 1.47f, kimberley, sandstone);
    m.box(-6.29f, 14.79f, .413f, 9.21f, 2.07f, 1.47f, kimberley, sandstone);
    m.panel(-6.29f, 12.71f, -.62f, 9.18f, 2.11f, basalt);
    light(m, -6.11f, 5.785f, .46f, 7.19f, .077f, 1.65f);
    for (int i = 0; i < 3; ++i)
        m.panel(-5.48f, 5.84f + i * 5.31f, .43f, 11.46f, .056f, basalt);
    float span = (width - 10.73f) / 4;
    for (int j = 0; j < 4; ++j) {
        float x = -10.73f - span * (j + .5f);
        m.box(x, -.26f, .34f, span, 17.06f, .66f, kimberley, sandstone);
        float h = j == 1 ? 7.13f : 4.47f;
        surround(m, x, 6.85f, .97f, span - .9f, h, .647f, .373f, kimberley);
        glass(m, x, 6.87f, .376f, span - 1.f, h - .05f, V{.238f, .251f, .26f}, (span - 1.f) / 4, h - .05f);
        m.panel(x, .05f, .39f, span - .94f, 5.39f, basalt, 24);
        for (int k = -3; k <= 3; ++k)
            m.box(x + k * span * .103f, .13f, .57f, .073f, 5.27f, .221f, bronze);
    }
    // The pedestrian opening between the two podiums stays clear through
    // the middle. Align the bollards and light masts to the south return.
    for (int i = 0; i < 8; ++i) {
        float d = 2.6f + i * 1.79f;
        V p = m.at(-2.37f, 0, d);
        if (world.onRoad(p.x, p.z, .52f))
            continue;
        m.shaft(-2.37f, -.15f, d, 1.16f, .086f, .083f, silver, 12, 9);
        m.shaft(-2.37f, .91f, d, .046f, .089f, .089f, basalt, 12);
        m.shaft(-2.37f, 1.01f, d, .046f, .087f, .002f, silver, 12);
    }
    riverside::Planting bed{{m.out}};
    for (float x : {-6.f, -19.5f, -32.f}) {
        m.box(x, -.09f, 4.61f, .197f, 7.03f, .197f, ivory);
        m.box(x, 6.78f, 7.57f, .197f, .16f, 3.087f, ivory);
        light(m, x, 6.757f, 7.49f, .147f, 1.24f, 1.35f);
        m.box(x - 3, -.1f, 6.77f, 1.71f, .93f, 1.72f, bronze, 9);
        V root = m.at(x - 3, .79f, 5.91f);
        bed.shrub(root, .88f, .61f, {.34f, .451f, .254f}, 32);
        m.shaft(x - 3, .61f, 5.91f, 1.88f, .106f, .046f, bronze, 9, 29);
        bed.shrub(root + up * 1.3f, 1.16f, 1.83f, {.48f, .504f, .261f}, 82);
    }
    // Directory on the edge of the plaza, opposite the silver screen.
    Masonry marker{m.out, m.at(-5.3f, 0, 15.16f), m.right};
    if (!world.onRoad(marker.origin.x, marker.origin.z, 1.45f)) {
        marker.box(0, -.14f, .18f, 1.38f, 4.59f, .37f, basalt);
        marker.panel(0, 1.57f, .19f, 1.36f, 2.83f, {.056f, .259f, .6f});
        marker.panel(0, 1.14f, .19f, 1.36f, .43f, {.73f, .178f, .258f});
        marker.panel(0, .21f, .19f, 1.19f, .88f, {.401f, .688f, .7f}, 33);
        marker.inscription(@"ELIZABETH", 0, 3.76f, .21f, 1.16f, .186f, ivory);
        marker.inscription(@"QUAY", 0, 3.41f, .21f, 1.11f, .263f, ivory);
        marker.inscription(@"i", 0, 2.34f, .21f, .72f, .91f, ivory);
    }
}

inline void podium(std::vector<float> &mesh, const World &world, const std::vector<V> &p, bool hotel) {
    float height = hotel ? 15.2f : 14.5f;
    for (size_t side = 0; side < p.size(); ++side) {
        V a = p[side], b = p[(side + 1) % p.size()];
        float width = simd_distance(a, b);
        V n = facing(a, b);
        Masonry m{mesh, (a + b) * .5f + up * 2.4f, n};
        if (hotel && n.x > .87f && width > 50) {
            streetFacade(m, width);
            continue;
        }
        if (hotel && n.z > .84f && width > 38) {
            southFacade(m, width, world);
            continue;
        }
        if (width < 4.f) {
            m.panel(0, -.42f, .47f, width + .1f, height + .48f, basalt);
            continue;
        }
        // Follow the baked column pitch on each straight podium section.
        int count = std::max(1, int(roundf(width / 7.4f)));
        float span = width / count;
        bool barrack = n.x > .87f;
        bool mosaic = !hotel && barrack;
        bool solid = hotel && (n.z < -.8f || n.z > .84f);
        for (int j = 0; j < count; ++j) {
            float x = (j + .5f) * span - width / 2;
            V rock = limestone * (.92f + .025f * ((j * 7 + side) % 5));
            V metal = (j + side) % 5 ? bronze : silver;
            m.panel(x, -.42f, .441f, span + .02f, 5.08f, basalt);
            m.panel(x, .01f, .453f, span - .44f, 3.98f, basalt, 24);
            for (float dx : {-1.f, 0.f, 1.f})
                m.box(x + dx * span * .24f, -.16f, .54f, .062f, 4.1f, .16f, bronze, 9);
            m.box(x, 3.85f, .637f, span, .32f, .47f, metal);
            m.box(x, 4.17f, .57f, span, .66f, .45f, basalt);
            if (mosaic) {
                // A folded field of reflective metal tiles faces the Bell Tower.
                // A low-frequency wave in the panel normals breaks up the skyline.
                int cols = int(roundf(span / .51f));
                float w = span / cols, h = (height - 4.85f) / 19;
                for (int k = 0; k < cols; ++k) {
                    float u = x - span * .5f + w * (k + .5f);
                    for (int r = 0; r < 19; ++r) {
                        float v = 4.84f + h * r;
                        float tilt = .56f * sin(.31f * u + .37f * v) + .38f * cos(.73f * u - .91f * v);
                        V tint = ivory * (.889f + .17f * tilt);
                        V start = m.at(u - w * .49f, v, .51f + .035f * tilt);
                        V run = m.right * (.98f * w) + m.front * (tilt * .045f);
                        V rise = up * (.97f * h) + m.front * (.046f * tilt);
                        m.quad(start, start + run, start + run + rise, start + rise, n, tint, foldedMetal);
                    }
                }
            } else if (solid && j % 3 != 1) {
                m.box(x, 4.8f, .59f, span, height - 4.8f, .52f, rock);
                for (float y : {8.04f, 11.46f, 14.51f})
                    m.panel(x, y, .6f, span, .038f, rock * .43f);
                if (j % 2) {
                    m.box(x, 6.4f, .76f, span * .62f, 6.48f, .22f, bronze);
                    glass(m, x, 6.63f, .786f, span * .54f, 6.02f, V{.30f, .31f, .32f}, span * .27f, 3.01f);
                }
            } else {
                int floors = hotel ? 1 : 3;
                float pitch = (height - 4.82f) / floors;
                glass(m, x, 4.82f, .466f, span - .22f, pitch * floors, V{.30f, .32f, .33f}, (span - .22f) / 5,
                      pitch * .5f);
                if (hotel) {
                    for (int k = -2; k <= 2; ++k)
                        m.box(x + k * span * .175f, 4.81f, .835f, .121f, pitch, .48f, bronze);
                    for (float t : {.19f, .81f})
                        m.box(x, 4.82f + pitch * t, .78f, span, .18f, .33f, metal);
                } else {
                    for (int k = 0; k < floors; ++k) {
                        float y = 4.82f + k * pitch;
                        m.box(x, y, 1.05f, span, .24f, .68f, metal);
                        m.panel(x, y + .24f, 1.f, span - .28f, .86f, {.38f, .48f, .51f}, 3);
                        m.box(x, y + 1.09f, 1.08f, span, .058f, .09f, silver, 9);
                    }
                }
            }
            m.box(x - span * .5f, -.3f, .846f, .49f, height + .48f, .95f, rock);
            m.box(x, height - .48f, .85f, span, .58f, .99f, metal);
            if (!solid && !mosaic && j % 3 == 1) {
                for (float s : {-1.f, 1.f})
                    m.box(x + s * (span - .35f) * .5f, height, .47f, .35f, 2.91f, .47f, metal);
                m.box(x, height + 2.91f, .47f, span, .24f, .47f, metal);
            }
        }
        m.box(width * .5f, -.3f, .816f, .45f, height + .46f, .94f, limestone);
        if (mosaic && width > 40.f) {
            // Open copper pergola above the north end of The Towers.
            float x = width * .5f - 1.5f * span;
            surround(m, x, height - .96f, 1.13f, span - .92f, 4.5f, 2.36f, .32f, copper);
            for (int i = 0; i < 6; ++i)
                m.box(x, height + 3.11f, .78f - .69f * i, span - 1.37f, .13f, .22f, bronze);
            m.panel(x, height - .6f, 1.08f, span - 1.39f, 1.42f, silver, 33);
        }
    }
}

// Round the outer shoulders of the surveyed lobes. The inner valley stays
// tight. Offset the outer glass enough to leave room for recessed sashes
// between it and the original, more angular tower shell.
inline std::vector<V> curtain(const std::vector<V> &ring) {
    std::vector<V> edge;
    size_t n = ring.size();
    for (size_t i = 0; i < n; ++i) {
        V a = ring[i], b = ring[(i + 1) % n], front = facing(a, b);
        V na = simd_normalize(facing(ring[(i + n - 1) % n], a) + front);
        V nb = simd_normalize(front + facing(b, ring[(i + 2) % n]));
        float bow = std::clamp(simd_dot(nb - na, b - a) * .194f, 0.f, .45f);
        a += na * (.86f / simd_dot(na, front));
        b += nb * (.86f / simd_dot(nb, front));
        int bays = std::max(1, int(roundf(simd_distance(a, b) / 1.56f)));
        for (int j = 0; j < bays; ++j) {
            float t = float(j) / bays;
            edge.push_back(a + (b - a) * t + 4 * t * (1 - t) * bow * front);
        }
    }
    return edge;
}

inline void rooftopSign(std::vector<float> &mesh, const std::vector<V> &edge, bool east) {
    // Project each letter onto the curved façade, following the falling
    // roofline on both the Barrack Street and the inlet sides.
    V target = east ? V{307, 0, -221} : V{283, 0, -221};
    int n = int(edge.size()), middle = 0;
    for (int i = 1; i < n; ++i)
        if (simd_distance(edge[i], target) < simd_distance(edge[middle], target))
            middle = i;
    auto at = [&](V p) {
        int i = middle, sign = p.x > 0 ? -1 : 1;
        float distance = fabsf(p.x);
        for (;;) {
            int j = (i + n + sign) % n;
            V a = edge[i], b = edge[j];
            float w = simd_distance(a, b);
            if (distance <= w) {
                V q = a + (b - a) * (distance / w);
                V normal = facing(a, b) * float(sign);
                return q + up * (101.1f + crown(q, true) + p.y) + normal * .27f;
            }
            i = j;
            distance -= w;
        }
    };
    V nrm = east ? V{1, 0, 0} : V{-1, 0, 0};
    Masonry m{mesh, target, nrm};
    size_t start = mesh.size();
    drive::lettering(@"THE RITZ-CARLTON", 0, 0, 20.5f, 1.36f, [&](V a, V b, V c, V d) {
        if (simd_all(a == b)) {
            a = d;
            d = b;
        }
        if (simd_all(c == d))
            d = a;
        m.quad(at(a), at(b), at(c), at(d), nrm, ivory, 14);
    });
    for (size_t i = start; i < mesh.size(); i += 16)
        mesh[i + 7] = 1.12f;
}

// The operable bays have a glazed balustrade and a dark space above it.
// Build reveals into the curtain wall so their shadows change with the view.
inline void openBay(Masonry &m, float width, float y, float pitch, bool hotel, bool full) {
    constexpr V recess{.084f, .072f, .065f}, liner{.49f, .264f, .139f};
    float sill = full ? .17f : 1.47f, ceiling = pitch - .16f;
    float depth = .44f;
    V a = m.at(-width * .5f, y + sill, 0), b = a + width * m.right;
    V rise = (ceiling - sill) * up, back = -depth * m.front;
    m.quad(a, b, b + back, a + back, up, liner);
    m.quad(a + rise, b + rise, b + rise + back, a + rise + back, -up, liner * .64f);
    m.quad(a, a + back, a + back + rise, a + rise, m.right, liner);
    m.quad(b, b + back, b + back + rise, b + rise, -m.right, liner);
    m.panel(0, y + sill, -depth, width, ceiling - sill, recess);
    m.panel(0, y, 0, width, .17f, basalt);
    m.panel(0, y + ceiling, 0, width, pitch - ceiling, basalt);
    m.panel(0, y + .17f, full ? -.105f : 0, width, full ? .94f : 1.30f, {.59f, .63f, .655f}, 33);
    m.panel(0, y + (full ? 1.09f : 1.43f), .034f, width, .092f, hotel ? bronze : silver);
}

inline void tower(std::vector<float> &mesh, const std::vector<V> &ring, bool hotel) {
    auto edge = curtain(ring);
    float bottom = hotel ? 17.6f : 16.9f;
    float pitch = hotel ? 3.42f : 3.54f;
    float top = hotel ? 105.4f : 98.4f;
    constexpr V aluminium{.953f, .948f, .909f}, steel{.184f, .184f, .179f};
    V metal = hotel ? steel : aluminium;
    // The re-entrant corners mark a step between the two hotel roofs.
    // A glazed return closes the tall wing above the lower river-facing one.
    auto riverWing = [](V p) { return -p.z + .17f * (p.x - 300.f) < 202.5f; };
    constexpr float lowRoof = 89.f;
    const V northRoof{294, top + crown(V{294, 0, -218}, true), -218}, southRoof{295, lowRoof, -191};
    V west{}, east{};
    for (size_t i = 0; i < edge.size(); ++i) {
        V a = edge[i], b = edge[(i + 1) % edge.size()], normal = facing(a, b);
        Masonry m{mesh, (a + b) * .5f, normal};
        bool river = hotel && riverWing(m.origin);
        float width = simd_distance(a, b), ta = river ? lowRoof : top + crown(a, hotel),
              tb = river ? lowRoof : top + crown(b, hotel);
        float cap = std::min(ta, tb);
        if (hotel) {
            V centre = river ? southRoof : northRoof;
            m.quad(centre, a + ta * up, b + tb * up, centre, up, basalt);
            V previous = edge[(i + edge.size() - 1) % edge.size()];
            if (riverWing((previous + a) * .5f) != river)
                (river ? east : west) = a;
        }
        // The two lobes have different transfer levels. From Riverside the
        // pale hotel glazing rises well above the adjoining apartment grid.
        int suites = hotel ? (river ? 15 : 9) : 0;
        bool spine = river && normal.z > .86f;
        // Keep adjacent pairs of operable windows together, with independent
        // curtain positions and illumination inside the Metal shader.
        uint32_t seed = uint32_t(i / 2) * 2654435761u + (hotel ? 92144u : 33971u);
        seed ^= seed >> 16;
        auto random = [&]() {
            seed = 1664525u * seed + 1013904223u;
            return float(seed >> 8) / 16777216.f;
        };
        for (int j = 0;; ++j) {
            float y = bottom + j * pitch;
            bool last = y + pitch + .56f >= cap, suite = !spine && j < suites;
            float shade = random(), open = random(), detail = random();
            V tint = suite ? V{.70f, .795f, .738f} * (.82f + .22f * shade)
                           : (hotel ? V{.34f, .355f, .415f} : V{.398f, .415f, .478f}) * (.70f + .68f * shade);
            // A mix of drawn and half-height blinds breaks up the dark
            // apartment floors. Keep the paired panes on the same blind.
            if (!suite && shade > .78f)
                tint = V{.707f, .647f, .609f} * (.81f + .23f * detail);
            if (spine)
                tint *= .67f;
            bool slot = river && j == suites && fabsf(normal.x) > .94f;
            bool opening = open < (hotel ? .062f : .102f) && (i % 2 == 0 || detail < .56f);
            if (!last && !suite && y < cap - 5.5f && (slot || opening)) {
                openBay(m, width, y, pitch, hotel, !slot && detail < .29f);
            } else {
                float ha = last ? ta : y + pitch, hb = last ? tb : y + pitch;
                size_t start = mesh.size();
                m.quad(a + y * up, b + y * up, b + hb * up, a + ha * up, normal, tint, 32);
                for (size_t k = start; k < mesh.size(); k += 16) {
                    mesh[k + 7] = width;
                    mesh[k + 8] += width * (.5f + float(i));
                    mesh[k + 9] -= bottom;
                    mesh[k + 15] = pitch;
                }
                if (!last && !suite && detail > .42f) {
                    float rail = detail > .70f ? 1.19f : 2.13f;
                    if (shade < .25f)
                        m.panel(0, y + rail, .032f, width, pitch - rail, {.573f, .551f, .524f}, 33);
                    m.panel(0, y + rail, .045f, width, .155f, hotel ? steel : silver);
                }
                if (suite && shade < .076f)
                    m.panel(0, y + 1.91f, .036f, width, .97f, {.205f, .224f, .233f}, 33);
            }
            // The residences have silver slab fascias and projecting sills.
            // The hotel has thinner, dark pressure plates at the glass joints.
            if (hotel) {
                m.panel(0, y, .051f, width, suite ? .13f : .101f, steel);
            } else {
                float h = .294f;
                V lo = a + y * up, hi = b + y * up, lip = normal * .133f;
                m.quad(lo, hi, hi + lip, lo + lip, -up, silver);
                m.quad(lo + lip, hi + lip, hi + lip + h * up, lo + lip + h * up, normal, aluminium);
            }
            if (last)
                break;
        }

        bool pier = i % 4 == 0;
        float rib = hotel ? (pier ? .151f : .089f) : (pier ? .248f : .102f);
        m.box(width * .5f, bottom, pier ? .152f : .086f, rib, ta - bottom, .19f, metal);
        // A silver roof screen follows the high round end of The Towers.
        float trim = !hotel && a.z > -110 && normal.z > -.13f ? 1.67f : .3f;
        V apex = a + ta * up + normal * .165f, end = b + tb * up + normal * .165f;
        m.quad(apex, end, end - up * trim, apex - up * trim, normal, metal);
        V fold = normal * (hotel ? .165f : 1.26f);
        m.quad(apex, end, end - fold, apex - fold, up, metal);
    }
    if (hotel) {
        if (west.x == 0 || west.x >= east.x)
            throw std::runtime_error("Missing Ritz-Carlton roof junction");
        float w = simd_distance(west, east), h = top + crown(west, true);
        int count = std::max(1, int(roundf(w / 1.56f)));
        Masonry m{mesh, (west + east) * .5f, facing(east, west)};
        m.quad(northRoof, west + h * up, east + h * up, northRoof, up, basalt);
        m.quad(southRoof, east + lowRoof * up, west + lowRoof * up, southRoof, up, basalt);
        glass(m, 0, lowRoof, 0, w, h - lowRoof, V{.33f, .36f, .405f}, w / count, pitch);
        for (int i = 0; i < count; ++i)
            m.panel(i * w / count - w * .5f, lowRoof, .055f, .111f, h - lowRoof, steel);
        rooftopSign(mesh, edge, true);
        rooftopSign(mesh, edge, false);
    }
}
} // namespace quayHotel

// Restrict the correction to the upper parts of these two existing assets.
// No triangle indices depend on which version of the city was installed.
inline void ritzRoofline(float *v, size_t bytes) {
    for (size_t i = 0; i < bytes / sizeof(float); i += 48) {
        float *p = v + i;
        bool hotel = p[0] > 270 && p[0] < 317 && p[2] > -236 && p[2] < -174;
        bool residential = p[0] > 226 && p[0] < 275 && p[2] > -148 && p[2] < -82;
        if ((!hotel && !residential) || std::max({p[1], p[17], p[33]}) < 62)
            continue;
        auto at = [&](int k) -> V { return {p[k], p[k + 1], p[k + 2]}; };
        for (int k : {0, 16, 32}) {
            float t = std::clamp((p[k + 1] - 62.f) / (hotel ? 41.3f : 34.3f), 0.f, 1.f);
            // The new paired hotel roofs replace the old single roof.
            // Keep the original shell below both to avoid exposed diagonals.
            p[k + 1] += t * (hotel ? -21.2f : quayHotel::crown(at(k), false));
        }
        V normal = simd_cross(at(16) - at(0), at(32) - at(0));
        if (simd_length_squared(normal) < 1.e-16f)
            continue;
        if (simd_dot(normal, V{p[4], p[5], p[6]}) < 0)
            normal = -normal;
        normal = simd_normalize(normal);
        for (int k : {0, 16, 32})
            for (int j = 0; j < 3; ++j)
                p[k + 4 + j] = normal[j];
    }
}

inline void ritzQuay(std::vector<float> &mesh, const World &world) {
    @autoreleasepool {
        NSData *data = [NSData dataWithContentsOfFile:@"landmarks/footprints.json"];
        if (!data)
            throw std::runtime_error("Missing landmarks/footprints.json");
        NSDictionary *sites = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
        for (bool hotel : {true, false}) {
            auto base = quayHotel::outline(sites, hotel ? @"843411863" : @"1122262507");
            auto upper = quayHotel::outline(sites, hotel ? @"744236674" : @"744236673");
            quayHotel::podium(mesh, world, base, hotel);
            quayHotel::tower(mesh, upper, hotel);
        }
    }
}
} // namespace motor
