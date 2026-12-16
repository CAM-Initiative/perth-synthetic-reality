#pragma once
#include "camera.hpp"
#include <vector>

namespace motor {
// Material 42 encodes a signal group in the first lens index. The three
// consecutive values are green, amber and red. Negative values identify
// the conflicting flow. Keep these indices in step with perth.metal.
enum class SignalFace {
    Fixed = 0,
    Barrack = 1, Southbound = -1,
    Esplanade = 4, Eastbound = -4,
    William = 7, Northbound = -7
};

// Local X runs along the kerb, Y up, Z towards the street. Features are
// baked once into the static city mesh, including emissive lenses and lamps.
inline void furniture(std::vector<float> &mesh, int kind, V base, V front,
                      SignalFace phase = SignalFace::Fixed, bool rightArrow = false) {
    V y{0, 1, 0}, x = simd_cross(y, front), z = front;
    V steel{.49f, .51f, .53f}, charcoal{.105f, .12f, .13f}, white{.95f, .96f, .93f};
    V amber{.96f, .62f, .055f}, red{.86f, .065f, .047f}, green{.01f, .42f, .29f};
    auto pos = [&](float u, float v, float w = 0) { return base + x * u + y * v + z * w; };
    auto face = [&](V a, V b, V c, V d, V n, V color, int material = 0, float power = 0.f) {
        n = simd_normalize(n);
        constexpr int order[] = {0, 1, 2, 2, 3, 0};
        int count = simd_all(d == a) ? 3 : 6;
        for (int i = 0; i < count; ++i) {
            int index = order[i];
            V p = index == 0 ? a : index == 1 ? b : index == 2 ? c : d;
            mesh.insert(mesh.end(), {p.x, p.y, p.z, float(material), n.x, n.y, n.z, power, 0, 0, 0, 0,
                                     color.x, color.y, color.z, 0});
        }
    };
    auto block = [&](V p, float width, float height, float depth, V color, int material = 0) {
        V axis[] = {x, y, z};
        V half[] = {x * (width * .5f), y * (height * .5f), z * (depth * .5f)};
        for (int i = 0; i < 3; i++)
            for (float sign : {-1.f, 1.f}) {
                V q = p + half[i] * sign, u = half[(i + 1) % 3], v = half[(i + 2) % 3];
                face(q - u - v, q + u - v, q + u + v, q - u + v, axis[i] * sign, color, material);
            }
    };
    auto decal = [&](V p, float width, float height, V color, int material = 0, float power = 0.f) {
        V u = x * (width * .5f), v = y * (height * .5f);
        face(p - u - v, p + u - v, p + u + v, p - u + v, z, color, material, power);
    };
    auto tube = [&](V a, V b, float r0, float r1, V color, int count = 6, int mat = 9) {
        V d = simd_normalize(b - a);
        V u = std::abs(simd_dot(d, x)) < .5f ? x : y;
        V v = simd_normalize(simd_cross(d, u));
        u = simd_cross(v, d);
        auto ray = [&](int i) {
            float t = i * (2.f * M_PI / count);
            return u * cos(t) + v * sin(t);
        };
        for (int i = 0; i < count; ++i) {
            V l = ray(i), r = ray(i + 1);
            face(a + l * r0, a + r * r0, b + r * r1, b + l * r1,
                 simd_cross(r - l, b - a + l * (r1 - r0)), color, mat);
        }
    };
    auto post = [&](float h, float radius, V color) {
        tube(pos(0, -.075f), pos(0, h), radius, radius * .85f, color);
    };
    // Regular polygon fronts and optional backed plates.
    auto plate = [&](V p, int n, float r, float angle, V col, int mat = 0, float emission = 0.f,
                     float depth = 0.f) {
        auto edge = [&](int i) {
            float a = rad * (angle + 360.f * i / n);
            return p + (x * sinf(a) + y * cosf(a)) * r;
        };
        for (int i = 0; i < n; i++) {
            V a = edge(i), b = edge((i + 1) % n);
            if (i && i < n - 1) {
                face(edge(0), a, b, edge(0), z, col, mat, emission);
                if (depth)
                    face(edge(0) - z * depth, a - z * depth, b - z * depth, edge(0) - z * depth, -z, steel,
                         9);
            }
            if (depth)
                face(a, b, b - z * depth, a - z * depth, (a - p) + (b - p), steel, 9);
        }
    };
    switch (kind) {
    case 1: {
        // One yellow post, black housing, white target board and hood
        // profile for all junctions. The solid back hides the lenses
        // from drivers approaching the other way.
        const V black{.056f, .064f, .067f};
        post(3.93f, .071f, amber);
        tube(pos(0, 0), pos(0, .25f), .121f, .095f, charcoal);
        block(pos(0, 3.38f, .115f), .384f, 1.17f, .232f, charcoal);
        block(pos(0, 3.38f, .237f), .705f, 1.31f, .034f, black);
        decal(pos(0, 3.38f, .257f), .697f, 1.30f, white);
        decal(pos(0, 3.38f, .260f), .633f, 1.236f, black);
        constexpr V colors[] = {{.066f, .958f, .578f}, {1.f, .53f, .028f}, {.975f, .053f, .028f}};
        for (int j = 0; j < 3; ++j) {
            V lens = pos(0, 3.01f + j * .37f, .269f);
            int group = int(phase);
            int mat = group ? 42 : j == 0 ? 14 : 0;
            float power = group ? (group > 0 ? group + j : group - j) : j == 0 ? 5.6f : 0.f;
            V color = mat ? colors[j] : colors[j] * .18f;
            plate(lens, 16, .171f, 0, charcoal);
            lens += z * .006f;
            if (rightArrow && j == 0) {
                plate(lens, 16, .148f, 0, black);
                lens += z * .004f;
                decal(lens - x * .028f, .202f, .047f, color, mat, power);
                for (float side : {-1.f, 1.f}) {
                    V a = lens + x * .128f, b = lens + x * .014f + y * (.105f * side);
                    face(a, b, b - x * .061f, a - x * .061f, z, color, mat, power);
                }
            } else
                plate(lens, 16, .148f, 0, color, mat, power);
            // Long brow and shallow cheeks. A full-depth tube hides the
            // arrow partway around the turn even while it still applies.
            auto arc = [&](int k) { return x * sinf(k * 22.5f * rad) + y * cosf(k * 22.5f * rad); };
            auto visor = [&](V normal) { return z * (.047f + .155f * std::max(0.f, normal.y)); };
            for (int i = -5; i < 5; ++i) {
                V u = arc(i), v = arc(i + 1);
                V a = lens + u * .172f, b = lens + v * .172f;
                face(a - z * .018f, b - z * .018f, b + visor(v), a + visor(u), u + v, black);
            }
        }
        break;
    }
    case 2: {
        post(2.99f, .039f, steel);
        block(pos(0, 2.67f, .045f), .46f, .684f, .036f, white);
        decal(pos(0, 2.765f, .065f), .41f, .45f, green);
        // Bus pictogram, green footer and route timetable.
        decal(pos(0, 2.77f, .068f), .255f, .269f, white, 12);
        decal(pos(0, 2.797f, .071f), .21f, .139f, green);
        for (float side : {-1.f, 1.f}) {
            decal(pos(.082f * side, 2.63f, .072f), .038f, .054f, white);
            decal(pos(.082f * side, 2.686f, .072f), .034f, .028f, green);
        }
        decal(pos(0, 2.422f, .065f), .41f, .078f, green);
        block(pos(0, 1.50f, .05f), .229f, .405f, .053f, white);
        decal(pos(0, 1.637f, .079f), .223f, .101f, green);
        break;
    }
    case 3: {
        tube(pos(0, -.065f), pos(0, 8.5f), .10f, .053f, steel);
        tube(pos(0, 0), pos(0, .48f), .171f, .151f, charcoal, 4);
        tube(pos(0, 8.45f), pos(0, 8.94f, .43f), .058f, .045f, steel);
        tube(pos(0, 8.92f, .407f), pos(0, 9.14f, 1.90f), .049f, .036f, steel);
        block(pos(0, 9.14f, 2.15f), .344f, .122f, .735f, charcoal, 9);
        V p = pos(0, 9.075f, 2.15f), u = x * .144f, v = z * .332f;
        face(p - u - v, p + u - v, p + u + v, p - u + v, -y, V{1, .827f, .604f}, 7, 14);
        break;
    }
    case 4:
    case 5: {
        post(2.36f, .043f, steel);
        bool stop = kind == 5;
        V p = pos(0, 2.27f, .065f);
        int sides = stop ? 8 : 3;
        float a = stop ? 22.5f : 180.f;
        plate(p, sides, .475f, a, stop ? white : red, 12, 0, .035f);
        plate(p + z * .003f, sides, stop ? .443f : .362f, a, stop ? red : white, 12);
        // Compact raised block lettering. Bit zero is the top horizontal.
        auto glyph = [&](int bits, float cx, float cy, float scale, V ink) {
            auto stroke = [&](int bit, float dx, float dy, float w, float h) {
                if (bits & bit)
                    decal(p + z * .006f + x * (cx + dx * scale) + y * (cy + dy * scale), w * scale, h * scale,
                          ink, 12);
            };
            stroke(1, 0, 1, 1.43f, .30f);
            stroke(2, 0, 0, 1.43f, .30f);
            stroke(4, 0, -1, 1.43f, .30f);
            for (int row : {0, 1}) {
                stroke(8 << row, -.56f, .5f - row, .31f, 1.f);
                stroke(32 << row, .56f, .5f - row, .31f, 1.f);
            }
            stroke(128, 0, 0, .30f, 2);
        };
        if (stop) {
            int letters[] = {79, 129, 125, 59};
            for (int j = 0; j < 4; j++)
                glyph(letters[j], (j - 1.5f) * .164f, 0, .089f, white);
        } else {
            // Two rows of small lettering on the inverted triangular face.
            auto line = [&](float cx, float cy, float dx, float dy) {
                V a = p + z * .006f + x * cx + y * cy, b = a + x * dx + y * dy;
                V u = simd_normalize(y * dx - x * dy) * .006f;
                face(a - u, b - u, b + u, a + u, z, charcoal, 12);
            };
            glyph(93, -.115f, .095f, .041f, charcoal);
            glyph(128, -.047f, .095f, .041f, charcoal);
            line(0, .14f, .03f, -.088f);
            line(.060f, .14f, -.03f, -.088f);
            glyph(31, .115f, .095f, .041f, charcoal);
            for (int j = 0; j < 4; j++)
                line(-.107f + j * .019f, j % 2 ? -.047f : .025f, .019f, j % 2 ? .072f : -.072f);
            glyph(123, .012f, -.012f, .035f, charcoal);
            line(.043f, .026f, .025f, -.037f);
            line(.093f, .026f, -.025f, -.037f);
            line(.068f, -.011f, 0, -.036f);
        }
        break;
    }
    case 6: {
        V oak{.56f, .35f, .193f};
        for (float side : {-.57f, .57f})
            block(pos(side, .225f), .083f, .47f, .401f, charcoal, 9);
        block(pos(0, .466f), 1.56f, .074f, .49f, oak);
        block(pos(0, .685f, -.217f), 1.56f, .37f, .059f, oak * .89f);
        for (float h : {.61f, .74f})
            decal(pos(0, h, -.185f), 1.56f, .012f, charcoal);
        break;
    }
    case 7:
    case 8: {
        bool mail = kind == 8;
        V color = mail ? red : green * .51f;
        float h = mail ? 1.195f : .906f;
        block(pos(0, h * .5f), .532f, h, .475f, color);
        block(pos(0, h + .049f), .562f, .118f, .51f, mail ? red * .87f : charcoal);
        decal(pos(0, h - .125f, .241f), .406f, mail ? .068f : .184f, charcoal);
        block(pos(0, h - .004f, .255f), .45f, .039f, .091f, charcoal, 9);
        if (mail)
            decal(pos(0, h - .378f, .241f), .261f, .164f, white);
        break;
    }
    case 9: {
        // Stainless inverted-U stand with a mitred bend at each end.
        for (float side : {-.395f, .395f}) {
            tube(pos(side, -.043f), pos(side, .708f), .029f, .029f, steel, 5);
            tube(pos(side, .688f), pos(side * .71f, .826f), .03f, .03f, steel, 5);
        }
        tube(pos(-.302f, .809f), pos(.302f, .809f), .029f, .029f, steel, 5);
        break;
    }
    case 10:
        tube(pos(0, -.05f), pos(0, .533f), .113f, .096f, red, 7, 0);
        tube(pos(0, .533f), pos(0, .601f), .108f, .105f, white, 6, 12);
        tube(pos(0, .601f), pos(0, .701f), .123f, .008f, red, 7, 0);
        tube(pos(0, .391f), pos(0, .391f, .169f), .076f, .081f, steel, 6);
        plate(pos(0, .391f, .17f), 6, .081f, 0, charcoal);
        break;
    }
}
} // namespace motor
