#pragma once
#include "motor_world.hpp"

namespace motor {
namespace riverside {
// Follow the film's coordinate system. The roadside cross section varies with
// easting x. d is the signed distance towards the water, h above the asphalt.
inline V at(float x, float d, float h) { return {x, drive::surface + h, drive::center(x) + 1.073f * d}; }

inline bool pavedMedian(float x) {
    return x < 391 || (x >= 413 && x < 417) || (x >= 507 && x < 511) || (x >= 567 && x < 571) ||
           (x >= 723 && x < 727) || x >= 847;
}

struct Mesh {
    std::vector<float> &out;
    void vertex(V p, V n, V tint, int m, float param = 0) {
        float d = (p.z - drive::center(p.x)) / 1.073f;
        if (m == 15)
            param = riversideKerb(p.x);
        if (m == 27)
            param = d < 0 ? -13.85f - d : d - riversideKerb(p.x);
        out.insert(out.end(), {p.x, p.y, p.z, float(m), n.x, n.y, n.z, param, d, p.x * 1.073f + .39f * d, 0,
                               0, tint.x, tint.y, tint.z, 0});
    }
    // Surface quads stay in six-vertex groups for World::openJunctions.
    void quad(V a, V b, V c, V d, V tint, int m, float farTone = 1.f) {
        V n = simd_normalize(simd_cross(b - a, d - a));
        if (n.y < 0)
            n = -n;
        vertex(a, n, tint, m);
        vertex(b, n, tint * farTone, m);
        vertex(c, n, tint * farTone, m);
        vertex(c, n, tint * farTone, m);
        vertex(d, n, tint, m);
        vertex(a, n, tint, m);
    }

    // The park access returns into the verge instead of ending on
    // a pair of square exposed cuts. Each radius runs to a dropped kerb.
    void corner(float x, float sign, V stone, V grass, float offset = 3.95f) {
        float radius = 2.55f;
        auto point = [&](int i, float w, float h) -> V {
            float angle = std::min(i, 8) * (.5f * float(M_PI) / 8);
            float u = (radius - w) * sin(angle) * sign;
            float d = radius - (radius - w) * cos(angle);
            if (i == 9) {
                d = 6.6f;
                h *= .2f;
            }
            return at(x + u, offset + d, h);
        };
        for (int i = 0; i < 9; ++i) {
            auto strip = [&](float a, float h, float b, float k, V c, int m) {
                quad(point(i, a, h), point(i, b, k), point(i + 1, b, k), point(i + 1, a, h), c, m);
            };
            strip(0, 0, .057f, .113f, stone * .81f, 16);
            strip(.057f, .113f, .09f, .138f, stone * 1.06f, 16);
            strip(.09f, .138f, .262f, .143f, stone, 16);
            strip(.262f, .143f, radius - .004f, .135f, grass, 27);
        }
    }

    // End the median with the same rolled profile as the straight runs.
    void islandEnd(float x, float sign, V stone, V paving) {
        auto p = [&](int i, float r, float h) {
            float a = (i - 6) * (float(M_PI) / 12);
            return at(x + sign * .932f * r * cos(a), -4.95f + r * sin(a), h);
        };
        for (int i = 0; i < 12; ++i) {
            auto ring = [&](float r, float h, float s, float k, V tint) {
                quad(p(i, r, h), p(i, s, k), p(i + 1, s, k), p(i + 1, r, h), tint, 16);
            };
            ring(1, 0, .943f, .113f, stone * .81f);
            ring(.943f, .113f, .91f, .138f, stone * 1.06f);
            ring(.91f, .138f, .738f, .143f, stone);
            if (i % 2 == 0)
                quad(p(i, 0, .143f), p(i, .738f, .143f), p(i + 1, .738f, .143f), p(i + 2, .738f, .143f),
                     paving, 23);
        }
    }

    // A flush slotted iron grate within a worn concrete surround.
    void drain(float x, float d, float side) {
        Point f = forward(drive::heading(x) * rad), l = left(f) * side;
        V centre = at(x, d, 0);
        auto panel = [&](float a, float b, float w, float depth, float h, V tint, int mat) {
            auto p = [&](float s, float t) {
                Point q = f * (a + w * s) + l * (b + depth * t);
                return centre + V{q.x, h, q.y};
            };
            quad(p(-1, -1), p(1, -1), p(1, 1), p(-1, 1), tint, mat);
        };
        V iron{.312f, .277f, .236f};
        panel(0, .244f, .444f, .235f, .003f, V{.49f, .463f, .402f}, 16);
        panel(0, .245f, .364f, .188f, .004f, V{.087f, .073f, .061f}, 0);
        for (int i = -6; i <= 6; ++i)
            panel(i * .055f, .245f, .013f, .18f, .007f, iron, 9);
        for (float t : {.081f, .245f, .409f})
            panel(0, t, .361f, .014f, .009f, iron, 9);
    }
};
} // namespace riverside

// Only the interactive renderer has the traffic graph and surveyed elevations.
// Keep the original fixed-camera film mesh independent of this section.
inline std::vector<float> riversideStreet(const World &world) {
    using riverside::at;
    std::vector<float> out;
    out.reserve(320 * 32 * 96);
    riverside::Mesh mesh{out};
    const V road{.24f, .25f, .26f}, limestone{.674f, .638f, .565f}, pavers{.63f, .599f, .534f};
    const V turf{.459f, .457f, .287f}, ballast{.518f, .474f, .411f};
    for (float x = 315; x < 920; x += 2) {
        float y = x + 2;
        float lo = riversideKerb(x), hi = riversideKerb(y);
        auto band = [&](float d0, float d1, float a, float b, float h, float k, V color, int material) {
            mesh.quad(at(x, d0 + a, h), at(x, d0 + b, k), at(y, d1 + b, k), at(y, d1 + a, h), color,
                      material);
        };
        auto flat = [&](float a, float b, float h, V c, int m) { band(0, 0, a, b, h, h, c, m); };
        // Turn the last four metres of asphalt into the Barrack Square
        // return. Match the stone shoulder to the shared-street apron.
        if (x == 315) {
            auto fillet = [&](int j, float w, float h) {
                float a = j * 7.5f * rad;
                // Skew the end of the apron along the diagonal granite
                // band so the raised footway stops outside the jetty lane.
                float end = sinf(a) * sinf(a);
                float d = -1.74f + (5.69f + w) * cosf(a) + .91f * w * end * end;
                return at(319 - (4 + w) * sinf(a), d, h);
            };
            for (int j = 0; j < 12; ++j) {
                V a = fillet(j, 0, 0), b = fillet(j + 1, 0, 0);
                mesh.quad(at(b.x, -3.95f, 0), b, a, at(a.x, -3.95f, 0), road, 15);
                auto edge = [&](float u, float h, float v, float k, V color, int mat) {
                    mesh.quad(fillet(j, u, h), fillet(j, v, k), fillet(j + 1, v, k),
                              fillet(j + 1, u, h), color, mat);
                };
                edge(0, 0, .057f, .113f, limestone * .84f, 16);
                edge(.057f, .113f, .09f, .138f, limestone * 1.06f, 16);
                edge(.09f, .138f, .262f, .143f, limestone, 16);
                edge(.262f, .143f, 2.42f, .158f, pavers, 23);
                edge(2.42f, .158f, 2.62f, -.108f, limestone, 16);
            }
            // Oblique far edge between the jetty apron and the hotel's
            // northbound gutter. Avoid projecting a square into the plaza.
            mesh.quad(at(318.2f, -13.85f, 0), at(315, -9.8f, 0), at(319, -9.8f, 0),
                      at(319, -13.85f, 0), road, 15);
            mesh.quad(at(315, -9.8f, 0), at(315, -5.95f, 0), at(319, -5.95f, 0),
                      at(319, -9.8f, 0), road, 15);
        } else if (x >= 319) {
            mesh.quad(at(x, -3.95f, 0), at(x, lo, 0), at(y, hi, 0), at(y, -3.95f, 0), road, 15);
            flat(-13.85f, -5.95f, 0, road, 15);
        }
        // Continue the base through breaks in the island, including the
        // westbound turning pocket at Barrack Square.
        flat(-5.95f, -3.95f, 0, road, 15);
        auto kerb = [&](float a, float b, float s) {
            // Stained toe, sloping face, chamfer and slightly weathered crown.
            V c = limestone * (.963f + .038f * sin(x * .32f) + .023f * cos(x * 1.35f));
            band(a, b, 0, .009f * s, 0, .026f, c * .52f, 16);
            band(a, b, .009f * s, .057f * s, .026f, .113f, c * .84f, 16);
            band(a, b, .057f * s, .09f * s, .113f, .138f, c * 1.06f, 16);
            band(a, b, .09f * s, .262f * s, .138f, .143f, c, 16);
        };
        // Set each nose back from the cross-street swept widths. The
        // approach at x=375 angles across the west end of the island.
        // The pedestrian crossing continues through a level gap in the
        // refuge. Keep the noses on the outside of the two rows of paint.
        bool island = x >= 331 && !(x >= 337 && x < 345) && !(x >= 367 && x < 383) && !(x >= 851 && x < 869);
        if (island) {
            kerb(-3.95f, -3.95f, -1);
            kerb(-5.95f, -5.95f, 1);
            if (riverside::pavedMedian(x))
                flat(-5.688f, -4.212f, .143f, pavers, 23);
            else {
                // Shade the soil under the centre of the plants, leaving
                // brighter, exposed chips on their shoulders.
                float shade = x < 629 ? .37f : .65f;
                for (float d : {-5.688f, -4.212f})
                    mesh.quad(at(x, d, .143f), at(x, -4.95f, .117f), at(y, -4.95f, .117f), at(y, d, .143f),
                              ballast, 26, shade);
            }
            if (x == 331 || x == 345 || x == 383 || x == 869)
                mesh.islandEnd(x, -1, limestone, pavers);
            if (y == 337 || y == 367 || y == 851)
                mesh.islandEnd(y, 1, limestone, pavers);
        }
        // Crossfall fades into the city's ground mesh. Sampling both sides of
        // each join keeps the waterside grass continuous as the bank falls.
        auto verge = [&](float a, float b, float s, float width, bool path) {
            auto edge = [&](float x0, float d) {
                V p = at(x0, d + s * width, 0);
                p.y = world.height(p.x, p.z) - .108f;
                return p;
            };
            float inner = .262f * s;
            if (path) {
                float tile = (width - .20f) * s;
                band(a, b, inner, tile, .143f, .158f, pavers, 23);
                mesh.quad(at(x, a + tile, .158f), edge(x, a), edge(y, b), at(y, b + tile, .158f), limestone,
                          16);
            } else {
                band(a, b, inner, .47f * s, .143f, .132f, turf * V{1.09f, .975f, .962f}, 27);
                band(a, b, .47f * s, 1.86f * s, .132f, .151f, turf, 27);
                mesh.quad(at(x, a + 1.86f * s, .151f), edge(x, a), edge(y, b), at(y, b + 1.86f * s, .151f),
                          turf, 27);
            }
        };
        // Dropped kerbs on both sides of the signalised crossing.
        auto ramp = [&](float d, float side, float width) {
            band(d, d, 0, side * .37f, .01f, .019f, limestone, 16);
            band(d, d, side * .37f, side * 2.36f, .019f, .158f, pavers, 23);
            band(d, d, side * 2.36f, side * (width - .20f), .158f, .158f, pavers, 23);
            band(d, d, side * (width - .20f), side * width, .158f, -.108f, limestone, 16);
            if (x == 335 || x == 339 || x == 341 || x == 345) {
                float end = x == 335 || x == 341 ? x : y;
                auto p = [&](float u, float h) { return at(end, d + side * u, h); };
                mesh.quad(p(0, .01f), p(0, .144f), p(2.38f, .158f), p(.37f, .019f), limestone, 16);
            }
        };
        if (x < 319)
            continue;
        if (x == 325) {
            // The northbound signal island replaces this fragment of
            // straight kerb. Fill the triangle between the two road meshes.
            band(-13.85f, -13.85f, 0, -5.5f, -.008f, -.007f, road, 8);
        } else if (x >= 341 && x < 347)
            ramp(-13.85f, -1, 3.55f);
        else {
            kerb(-13.85f, -13.85f, -1);
            verge(-13.85f, -13.85f, -1, 3.55f, x < 555);
        }
        // Park entrance between the palm rows. The paved apron dips to
        // meet the riverside path beyond the grass.
        if (x >= 335 && x < 341) {
            ramp(lo, 1, 2.62f);
        } else if (x >= 367 && x < 381) {
            // The pocket drops into the cobbled vehicle crossing. Keep
            // both flared corners out of the full-width approach lane.
            if (x == 367)
                mesh.corner(x, 1, limestone, turf, lo);
            if (y == 381)
                mesh.corner(y, -1, limestone, turf, hi);
        } else if (x >= 649 && x < 667) {
            band(lo, hi, 0, 10.5f, 0, .025f, road, 8);
            if (x == 649)
                mesh.corner(x, 1, limestone, turf);
            if (y == 667)
                mesh.corner(y, -1, limestone, turf);
        } else {
            bool paved = (x < 535 && x >= 381) || x < 353;
            kerb(lo, hi, 1);
            verge(lo, hi, 1, paved ? 2.62f : 6.6f, paved);
        }
    }
    return out;
}

namespace riverside {
struct Planting : Mesh {
    unsigned seed = 74952;
    float random() {
        seed = 1664525 * seed + 1013904223;
        return (seed >> 8) / 16777216.f;
    }
    V up{0, 1, 0};

    // Fans of strappy leaves. Each blade has a shaded base and gently
    // bending tip. Outer, older leaves curl over and dry out first.
    void rush(V centre, float size) {
        float phase = 6.283f * random();
        for (int i = 0; i < 48; ++i) {
            float angle = phase + i * 2.39996f;
            V ray{cos(angle), 0, sin(angle)}, side{-ray.z, 0, ray.x};
            float outer = i / 48.f;
            V color = outer > .64f && random() < .35f ? V{.59f, .49f, .304f} : V{.386f, .421f, .217f};
            color *= .74f + .48f * random();
            V base = centre + ray * (.163f * outer * size);
            float reach = (.07f + .32f * outer + .042f * random()) * size;
            float height = (.56f - .23f * outer) * size * (.64f + .48f * random());
            V bend = base + ray * (.32f * reach) + up * (.75f * height);
            V tip = base + ray * reach + up * (height * (1.19f - .66f * outer * outer));
            V w = side * ((.009f + random() * .017f) * size);
            V n = simd_normalize(ray + up * .23f);
            V nt = simd_normalize(ray * (.69f - .8f * outer) + up);
            auto root = [&](float s) { vertex(base + s * w, n, color * .43f, 28); };
            auto knee = [&](float s) { vertex(bend + s * w * .68f, nt, color, 28); };
            root(-1);
            root(1);
            knee(1);
            knee(1);
            knee(-1);
            root(-1);
            knee(-1);
            knee(1);
            vertex(tip, nt, color * 1.22f, 28);
        }
    }

    // A shaded inner mass and sprays of small, porous branches. Spiral
    // sampling breaks the silhouette on the crown as well as the flanks.
    void shrub(V centre, float radius, float height, V tint, int sprays = 78) {
        float phase = 6.283f * random();
        auto ray = [&](float a) -> V { return {cos(a), 0, sin(a)}; };
        V core = centre + up * (height * .38f);
        for (int i = 0; i < 8; ++i) {
            V a = ray(phase + i * .785398f), b = ray(phase + (i + 1) * .785398f);
            auto base = [&](V d) { vertex(centre + d * (.76f * radius), d, tint * .41f, 6, .99f); };
            auto mid = [&](V d) { vertex(core + d * (.8f * radius), d, tint * .59f, 6, .99f); };
            auto rim = [&](V d) {
                vertex(core + d * (.64f * radius) + up * (height * .41f), simd_normalize(d + up), tint * .73f,
                       6, .99f);
            };
            base(a);
            base(b);
            mid(a);
            mid(a);
            base(b);
            mid(b);
            mid(a);
            mid(b);
            rim(a);
            rim(a);
            mid(b);
            rim(b);
            rim(a);
            rim(b);
            vertex(centre + up * (height * .91f), up, tint * .8f, 6, .99f);
        }
        for (int i = 0; i < sprays; ++i) {
            float h = float(i) / sprays, spread = sqrtf(1.f - h * h);
            V d = ray(phase + i * 2.39996f), side{-d.z, 0, d.x};
            V n = simd_normalize(d * spread + up * h);
            V p =
                centre + d * (radius * spread * (.88f + .23f * random())) + up * (height * (.22f + .74f * h));
            V u = side * (radius * (.10f + .19f * random()));
            V v = up * (height * (.10f + .14f * random())) - d * (radius * .18f * h);
            V tint0 = tint * (.6f + .33f * h + .30f * random());
            auto leaf = [&](V q, float light) { vertex(q, n, tint0 * light, 6, .62f); };
            leaf(p - u - v, .52f);
            leaf(p + u - v, .69f);
            leaf(p + v, 1.1f);
            leaf(p - u, .91f);
            leaf(p + u, 1.f);
            leaf(p + n * (radius * .16f) + v * .66f, 1.23f);
        }
    }

    // Scalloped drifts in front of the silvery shrubs, with small groups
    // of blossoms instead of a painted band across the flowerbed.
    void flowers(V centre, V color) {
        for (int i = 0; i < 16; ++i) {
            float a = 6.283f * random();
            V ray{cos(a), 0, sin(a)}, side{-ray.z, 0, ray.x};
            V p = centre + ray * (.28f * random()) + up * (.28f + .11f * random());
            V stem = up * (.055f + .031f * random()), petal = side * (.04f + .027f * random());
            V n = simd_normalize(up + ray);
            V tint = color * (.70f + .33f * random());
            for (V q : {p - petal, p + petal, p + stem, p - petal, p + petal, p - stem})
                vertex(q, n, tint, 28);
        }
    }
};
} // namespace riverside

inline void riversideDetail(std::vector<float> &mesh, const World &world) {
    using riverside::at;
    riverside::Planting garden{{mesh}};
    for (float x : {365.f, 430.f, 484.f, 531.f, 579.f, 622.f, 668.f, 719.f, 765.f, 823.f})
        garden.drain(x, riversideKerb(x), -1);
    for (float x : {478.f, 542.f, 645.f, 708.f, 809.f})
        garden.drain(x, -3.95f, 1);
    // Rows and planting changes follow the 2019 westbound street photographs.
    // Keep the paved crossing pads and intersection approaches unobstructed.
    for (float x = 392; x < 845; x += .475f + .31f * garden.random()) {
        if (riverside::pavedMedian(x - .57f) || riverside::pavedMedian(x + .57f))
            continue;
        V p = at(x, -5.04f + .18f * garden.random(), .095f);
        if (world.onRoad(p.x, p.z, .58f) || world.blocked(p.x, p.z))
            continue;
        if (x < 628) {
            float w = .49f + .12f * garden.random();
            V tint{.31f + .039f * sin(x * .2f), .376f, .181f};
            garden.shrub(p, w, .49f + .096f * garden.random(), tint * (.92f + .14f * garden.random()));
        } else if ((x < 811 || x > 832) && garden.random() > .085f) {
            garden.rush(p, .74f + .40f * garden.random());
        }
    }

    // Waterfront beds sit behind a narrow strip of mown lawn, between the
    // driveway and the start of the parking apron.
    for (float x = 562; x < 648; x += .55f + .28f * garden.random()) {
        float offset = 1.13f + .62f * smooth((635.f - x) / 25.f) + .32f * sin(.18f * x);
        bool flowering = x > 564 && x < 593;
        V p = at(x, riversideKerb(x) + offset + .35f, .092f);
        if (world.onRoad(p.x, p.z, .69f) || world.blocked(p.x, p.z))
            continue;
        if (flowering) {
            garden.shrub(p, .465f, .314f, V{.316f, .418f, .211f});
            garden.flowers(p, (x > 573 && x < 579) ? V{1.f, .953f, .89f} : V{.976f, .235f, .488f});
        } else {
            V tint = x < 609 ? V{.60f, .642f, .495f} : V{.33f, .427f, .19f};
            garden.shrub(p, .65f, .58f + .24f * garden.random(), tint);
        }
        V behind = at(x, riversideKerb(x) + offset + 1.41f, .08f);
        garden.shrub(behind, .86f, .71f + .47f * garden.random(), V{.31f, .399f, .165f});
    }
}
} // namespace motor
