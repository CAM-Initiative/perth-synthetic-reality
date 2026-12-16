#pragma once
#include "motor_heritage.hpp"
#include "motor_riverside.hpp"

namespace motor::barrack {
// Shared street. Use the exact path used by the driving graph, with a
// continuous station in metres so stone courses meet around both bends.
inline Point crossSection(size_t i) {
    auto side = [](size_t j) { return left(simd_normalize(path[j + 1] - path[j])); };
    if (i == 0 || i == count - 1)
        return side(i ? i - 1 : 0);
    Point a = side(i - 1), b = side(i);
    return (a + b) / (1.f + simd_dot(a, b));
}

inline void streets(std::vector<float> &mesh, const World &world, std::vector<F4> &lights) {
    const V basalt{.333f, .326f, .323f}, seam{.181f, .177f, .169f}, granite{.674f, .631f, .574f};
    const V steel{.315f, .324f, .328f}, ash{.71f, .532f, .357f}, bronze{.314f, .238f, .171f};
    const V white{.865f, .846f, .794f}, up{0, 1, 0};
    auto surface = [&](Point p, float dy = .008f) -> V { return {p.x, world.height(p.x, p.y) + dy, p.y}; };
    auto course = [&](V a, V b, V c, V d, float u, float v, float s, float t, V color, int mat) {
        auto vertex = [&](V p, float x, float y) {
            mesh.insert(mesh.end(),
                        {p.x, p.y, p.z, float(mat), 0, 1, 0, 0, x, y, 0, 0, color.x, color.y, color.z, 0});
        };
        vertex(a, u, s);
        vertex(b, v, s);
        vertex(c, v, t);
        vertex(c, v, t);
        vertex(d, u, t);
        vertex(a, u, s);
    };
    // The westbound KEEP CLEAR spans the through lanes. Follow its
    // outside edge, then curve the cobbled apron across the cycle path.
    auto inner = [&](float x) -> Point {
        return {x, drive::center(x) + (riversideKerb(x) - .045f) * 1.073f};
    };
    float station = simd_length(path[1] - path[0]);
    for (int j = 0; j < 14; j++) {
        auto point = [&](int k, float t) -> V {
            float w = k / 14.f;
            Point a = inner(367.f + k), b = path[1] + crossSection(1) * ((2 * w - 1) * halfWidth);
            return surface(a + t * (b - a), .002f + .006f * t);
        };
        for (int i = 0; i < 8; i++) {
            float s = i * .125f, t = s + .125f;
            course(point(j, s), point(j + 1, s), point(j + 1, t), point(j, t), j * .53f, (j + 1) * .53f,
                   s * 9, t * 9, i == 7 ? granite : V{.49f, .45f, .397f}, 34);
        }
    }

    // Narrow granite edge bands and a recessed dark slot delineate the
    // drivable surface from the adjacent flush pedestrian paving.
    for (size_t i = 1; i + 1 < count; ++i) {
        float len = simd_distance(path[i], path[i + 1]);
        int steps = int(ceilf(len / 2));
        Point a = crossSection(i), b = crossSection(i + 1);
        for (int j = 0; j < steps; ++j) {
            float s = float(j) / steps, t = float(j + 1) / steps;
            auto at = [&](float q, float u, float h) {
                Point p = path[i] + (path[i + 1] - path[i]) * q + (a + (b - a) * q) * u;
                float end = i + 2 == count ? smooth((q - .56f) / .44f) : 0;
                return surface(p, h - end * .046f);
            };
            auto band = [&](float u, float v, V color, int mat = 34, float h = .008f) {
                course(at(s, u, h), at(s, v, h), at(t, v, h), at(t, u, h), u, v, station + s * len,
                       station + t * len, color, mat);
            };
            band(-3.43f, 3.43f, basalt);
            for (float side : {-1.f, 1.f}) {
                band(side * 3.43f, side * 3.52f, seam);
                band(side * 3.52f, side * halfWidth, granite);
                if (i + 2 < count)
                    band(side * halfWidth, side * (halfWidth + 1.08f), granite * .91f, 23);
            }
        }
        station += len;
    }
    riverside::Planting garden{{mesh}};
    // The two hotel-side beds visible at 1:56 and 2:00. Keep the corner
    // low so the jetty entrance is legible from a car in the through lane.
    for (float x = 382; x < 451; x += .54f + .21f * garden.random()) {
        if ((x > 391 && x < 399) || (x > 425 && x < 434))
            continue;
        for (float row : {0.f, 1.f}) {
            V p = riverside::at(x, riversideKerb(x) + 2.9f + row * .72f + .33f * garden.random(), 0);
            if (world.onRoad(p.x, p.z, .78f) || world.blocked(p.x, p.z))
                continue;
            p.y = world.height(p.x, p.z) - .108f;
            garden.rush(p, .88f + .66f * garden.random());
            if (row && garden.random() > .44f)
                garden.shrub(p, .58f, .49f + .34f * garden.random(), V{.343f, .401f, .187f});
            if (!row && garden.random() > .68f)
                garden.flowers(p, V{.826f, .687f, .46f});
        }
    }

    // The promenades converge on the south steps of Swan Bells. Use short
    // staggered lengths of timber and individual lights alongside the walk.
    Masonry m{mesh, surface(Point{304.12f, -114.2f}, 0), {-.358368f, 0, .93358f}};
    for (int i = 0; i < 213; ++i) {
        float z = 19.48f + .183f * i, split = -2.36f + 4.72f * garden.random();
        V c = ash * (.73f + .25f * garden.random());
        m.box((-3.5f + split) * .5f, -.104f, z + .178f, 3.49f + split, .126f, .178f, c);
        m.box((3.5f + split) * .5f, -.104f, z + .178f, 3.49f - split, .126f, .178f, c * .9f);
    }
    for (float side : {-1.f, 1.f}) {
        for (float z : {21.f, 32.5f, 44.f, 55.5f}) {
            float x = side * 4.05f;
            V p = m.at(x, 0, z);
            if (world.onRoad(p.x, p.z, .61f) || world.blocked(p.x, p.z))
                continue;
            m.shaft(x, -.11f, z, .53f, .122f, .105f, steel, 10, 9);
            m.shaft(x, .42f, z, 4.06f, .083f, .052f, steel, 10, 9);
            m.shaft(x, 4.48f, z, .20f, .052f, .26f, bronze, 12);
            auto start = mesh.size();
            m.shaft(x, 4.68f, z, .24f, .26f, .29f, white, 12, 7);
            for (auto k = start; k < mesh.size(); k += 16)
                mesh[k + 7] = 3.f;
            m.shaft(x, 4.92f, z, .086f, .33f, .018f, steel, 12, 9);
            lights.push_back(F4{p.x, p.y + 4.79f, p.z, .71f});
        }
        for (float z : {26.f, 38.f, 50.f}) {
            float x = side * 6.f;
            V p = m.at(x, 0, z);
            if (world.onRoad(p.x, p.z, 2.1f) || world.blocked(p.x, p.z))
                continue;
            for (float dz : {-1.1f, 1.1f})
                m.box(x, -.09f, z + dz, .5f, .49f, .11f, steel, 9);
            for (int j = -3; j <= 3; ++j)
                m.box(x + .087f * j, .39f, z + 1.52f, .078f, .065f, 3.04f, ash);
            for (int j = 0; j < 4; ++j)
                m.box(x + side * (.275f + .019f * j), .54f + j * .086f, z + 1.52f, .068f, .074f, 3.04f, ash);
        }
    }
    // Shared path, OSM 422329307, 258753590 and 4728567. Cap the
    // low-resolution land-cover boundary with a continuous smooth edge.
    // The surface drops just below the paving at the jetty crossing.
    constexpr Point cycle[] = {
        {265, -62.61f},      {278.53f, -94.03f},  {290.33f, -125.08f}, {293.56f, -132.78f},
        {297.47f, -137.48f}, {302.94f, -139.6f},  {306.82f, -139.2f},  {315.84f, -135.5f},
        {328, -130.17f},     {330.03f, -129.35f}, {364.1f, -115.74f},  {370.29f, -113.36f},
        {378.52f, -107.16f}, {387.26f, -103.6f},  {394.55f, -99.88f},  {409.88f, -94.11f},
        {420.8f, -92.24f},   {430.05f, -91.09f},  {457.38f, -81.57f},  {462.23f, -78.59f},
        {471.61f, -71.73f},  {486.9f, -65.9f},    {518.5f, -53},       {548.2f, -41.2f}};
    auto direction = [&](size_t i) {
        return simd_normalize(cycle[std::min(i + 1, std::size(cycle) - 1)] - cycle[i ? i - 1 : 0]);
    };
    float total = 0;
    for (size_t i = 0; i + 1 < std::size(cycle); ++i) {
        float len = simd_distance(cycle[i], cycle[i + 1]);
        auto spot = [&](float t, float u) -> V {
            Point p = cycle[i] + (cycle[i + 1] - cycle[i]) * t;
            Point n = left(direction(i) * (1.f - t) + direction(i + 1) * t);
            return surface(p + u * n, -.021f);
        };
        int steps = int(ceilf(len / 2.f));
        for (int j = 0; j < steps; ++j) {
            float s = float(j) / steps, t = float(j + 1) / steps;
            auto stripe = [&](float a, float b, V color, int mat) {
                course(spot(s, a), spot(s, b), spot(t, b), spot(t, a), a, b, total + s * len, total + t * len,
                       color, mat);
            };
            stripe(-1.62f, 1.62f, i < 8 ? basalt : V{.533f, .292f, .228f}, i < 8 ? 34 : 38);
            for (float side : {-1.f, 1.f}) {
                stripe(side * 1.62f, side * 1.73f, granite, 23);
                stripe(side * 1.73f, side * 2.88f, granite * .82f, 23);
            }
        }
        total += len;
    }

    // Planting screens the base of the copper sails below the sightline.
    for (int i = 0; i < 32; ++i) {
        float angle = i * .095f;
        V p = m.at(12.5f * cosf(angle), -.11f, -18.f * sinf(angle));
        if (world.onRoad(p.x, p.z, 1.f))
            continue;
        garden.rush(p, 1.43f + garden.random());
        garden.shrub(p, .85f, .73f + .51f * garden.random(), V{.339f, .413f, .207f});
    }
    // Reflective marker posts flank the entrance and the two bends.
    for (size_t i : {1, 2, 3, 5, 7, 9, 11, 13, 15, 17}) {
        Point side = simd_normalize(crossSection(i));
        for (float sign : {-1.f, 1.f}) {
            Point p = path[i] + side * sign * 4.34f;
            if (world.onRoad(p.x, p.y, .28f) || world.blocked(p.x, p.y))
                continue;
            Masonry post{mesh, surface(p), {side.x, 0, side.y}};
            post.shaft(0, -.12f, 0, .87f, .082f, .074f, steel, 10, 9);
            post.shaft(0, .75f, 0, .063f, .074f, .074f, white, 10);
            post.shaft(0, .813f, 0, .06f, .074f, .003f, steel, 10, 9);
        }
    }
}
} // namespace motor::barrack
