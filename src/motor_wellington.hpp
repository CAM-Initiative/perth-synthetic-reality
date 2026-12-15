#pragma once

namespace motor {
// OSM way 148802770. The aerial extrusion has a square corner, which would
// stick through the cut entrance. Test all three vertices in the two street
// axes, preserving the recessed south-east corner and the ground mesh.
inline bool wellingtonShell(const float *p) {
    if (p[0] < 285 || p[0] > 320 || p[2] < -957 || p[2] > -922 || (p[3] != 0 && p[3] != 2 && p[3] != 4))
        return false;
    for (int i = 0; i < 48; i += 16) {
        float x = p[i] - 296.5599f, z = p[i + 2] + 956.149f;
        float u = .932313f * x + .361653f * z, v = -.361653f * x + .932313f * z;
        if (u < -.13f || v < -.13f || u > 24.65f || v > 29.8f || (u > 17 && v > 19.7f) || p[i + 1] < 12.4f ||
            p[i + 1] > 27.5f)
            return false;
    }
    return true;
}

// Dimensions estimated by matching the mapped frontages and the 2023
// photograph of Wellington Buildings. All three elevations share a datum.
struct WellingtonFront : Masonry {
    enum Face { Wellington, Entrance, William };
    Face face;
    float width;
    V render{.89f, .777f, .587f}, trim{.979f, .893f, .72f}, ochre{.64f, .49f, .34f};
    V iron{.165f, .096f, .083f}, ebony{.077f, .063f, .059f};

    WellingtonFront(std::vector<float> &mesh, V a, V b, Face side)
        : Masonry{mesh, a, simd_cross(simd_normalize(b - a), V{0, 1, 0})}, face(side),
          width(simd_length(b - a)) {}

    // Angled junctions need a mitred return. The canopy, cornice and
    // stringcourses follow the same plan all the way around the splay.
    float start(float d) const { return face == Wellington ? 0 : -.41421f * d; }
    float end(float d) const { return width + (face == William ? 0 : .41421f * d); }
    void course(float y, float h, float depth, V color) {
        V a = at(0, y, -.03f), b = at(width, y, -.03f);
        V c = at(end(depth), y, depth), d = at(start(depth), y, depth), rise = up * h;
        quad(a, b, c, d, -up, color * .87f);
        quad(d, c, c + rise, d + rise, front, color);
        quad(d + rise, c + rise, b + rise, a + rise, up, color);
        if (face == Wellington)
            quad(a, d, d + rise, a + rise, -right, color);
        if (face == William)
            quad(b, c, c + rise, b + rise, right, color);
    }
    void sash(float x, int index) {
        for (int floor = 0; floor < 2; ++floor) {
            float sill = floor ? 10.52f : 6.21f, h = floor ? 2.19f : 2.36f;
            // Narrow, black double-hung timber sashes in deep reveals.
            panel(x, sill, .039f, 1.23f, h, ebony);
            V sky{.39f, .468f, .527f};
            float blind = .52f + .075f * ((index * 7 + floor * 3) % 6);
            for (int pane = 0; pane < 2; ++pane)
                panel(x, sill + .063f + h * .5f * pane, .061f + .009f * pane, 1.045f, h * .5f - .088f,
                      sky * (pane ? blind : blind * .78f), 3);
            box(x, sill + h * .5f - .031f, .118f, 1.106f, .063f, .07f, ebony);
            for (float s : {-1.f, 1.f}) {
                box(x + s * .663f, sill, .206f, .129f, h, .195f, render);
                box(x + s * .663f, sill + h - .109f, .243f, .18f, .096f, .134f, trim);
            }
            box(x, sill - .099f, .274f, 1.55f, .115f, .272f, trim);
            box(x, sill + h, .198f, 1.54f, .111f, .205f, trim);
        }
        panel(x, 9.81f, .04f, 1.25f, .47f, ochre);
        box(x, 9.868f, .106f, 1.114f, .312f, .078f, render);
        box(x, 10.205f, .141f, 1.26f, .072f, .145f, trim);
    }
    void pilaster(float x) {
        box(x, 4.95f, .37f, .91f, 2.35f, .412f, render);
        box(x, 5.13f, .48f, 1.04f, .4f, .51f, trim);
        box(x, 7.08f, .47f, 1.04f, .115f, .5f, ochre);
        box(x, 7.19f, .54f, 1.09f, .129f, .55f, trim);
        box(x, 7.32f, .414f, .838f, .138f, .43f, render);
        box(x, 7.46f, .39f, .708f, 5.74f, .41f, trim);
        panel(x, 7.72f, .395f, .55f, 1.46f, ochre);
        box(x, 7.78f, .424f, .452f, 1.33f, .04f, render);
        for (int i = -3; i <= 3; ++i) {
            float u = x + i * .089f;
            V a = at(u - .032f, 9.34f, .425f), b = at(u, 9.34f, .395f);
            V c = at(u + .032f, 9.34f, .425f), rise = up * 3.7f;
            quad(a, b, b + rise, a + rise, front, render);
            quad(b, c, c + rise, b + rise, front, trim);
        }
        box(x, 13.02f, .47f, .795f, .109f, .49f, trim);
        box(x, 13.16f, .537f, 1.02f, .208f, .55f, render);
        box(x, 13.35f, .603f, 1.14f, .116f, .625f, trim);
        // Ionic volutes with an inset spiral on the face of the capital.
        for (float s : {-1.f, 1.f}) {
            V center = at(x + .387f * s, 13.197f, .552f);
            auto scroll = [&](int i, float r, float z) {
                float a = i * .392699f;
                return center + (right * (s * sinf(a)) + up * cosf(a)) * r + front * z;
            };
            for (int i = 0; i < 24; ++i) {
                if (i < 16)
                    quad(center, scroll(i, .192f, 0), scroll(i + 1, .192f, 0), center, front, ochre);
                float r = .194f - .007f * i;
                quad(scroll(i, r, .018f), scroll(i + 1, r - .007f, .018f), scroll(i + 1, r - .052f, .018f),
                     scroll(i, r - .045f, .018f), front, trim);
            }
        }
    }
    void parapet(float a, float b) {
        float middle = (a + b) * .5f, pitch = (b - a) * .5f;
        for (float s : {-1.f, 1.f}) {
            float x = middle + s * pitch * .5f;
            box(x, 15.35f, -.105f, pitch, 1.22f, .36f, ochre * .46f);
            for (float r : {-1.f, 1.f})
                box(x + r * pitch * .397f, 15.36f, .121f, pitch * .21f, 1.18f, .333f, render);
            for (int i = -2; i <= 2; ++i) {
                float u = x + pitch * i * .111f, radius = pitch * .039f;
                shaft(u, 15.42f, .017f, .26f, radius, radius * .43f, trim, 6);
                shaft(u, 15.68f, .017f, .28f, radius * .43f, radius * .99f, trim, 6);
                shaft(u, 15.96f, .017f, .24f, radius * .99f, radius * .55f, trim, 6);
            }
        }
    }
    void gable(float x, float span) {
        box(x, 15.31f, .143f, span, 2.154f, .711f, render);
        box(x, 17.36f, .258f, span + .17f, .196f, .808f, trim);
        box(x, 17.28f, .215f, span + .092f, .083f, .788f, ochre);
        float w = span * .541f;
        V apex = at(x, 16.53f, .505f);
        V a = at(x - w, 15.07f, .505f), b = at(x + w, 15.07f, .505f);
        quad(a, b, apex, a, front, render * .94f);
        for (float s : {-1.f, 1.f}) {
            V e = s > 0 ? b : a;
            V t = up * .142f;
            for (int j = 0; j < 3; ++j) {
                V u = e + front * (.113f + j * .072f) + t * float(j);
                V v = apex + (u - e);
                quad(u, v, v + t, u + t, front, j == 1 ? render : trim);
                quad(u, v, v - front * .128f, u - front * .128f, -up, ochre);
                if (j == 2)
                    quad(u + t, v + t, v + t - front * .81f, u + t - front * .81f, up, trim);
            }
            // Palmettes in relief inside the tympanum.
            for (int k = 0; k < 4; ++k) {
                float f = k * .25f;
                V root = at(x + s * k * .278f, 15.31f, .511f);
                V tip = root + up * (.859f - .676f * f) + right * (s * (.18f + f * .41f));
                V spine = (root + tip) * .5f + front * .125f;
                V wing = right * (.12f * s) - up * .111f;
                for (float sign : {-1.f, 1.f}) {
                    V edge = spine - front * .112f + wing * sign;
                    quad(root, spine, edge, root, front, render);
                    quad(tip, spine, edge, tip, front, trim);
                }
            }
        }
    }
    void canopy() {
        constexpr float reach = 2.58f;
        course(4.01f, .17f, reach, iron);
        V inner = at(0, 4.67f, 0), outer = at(start(reach), 4.18f, reach);
        V zinc{.56f, .568f, .554f};
        quad(inner, at(width, 4.67f, 0), at(end(reach), 4.18f, reach), outer, up, zinc, 9);
        // Corrugated metal roof over an iron diamond lattice.
        float run = end(reach) - start(reach);
        int ribs = int(run / .151f);
        for (int i = 0; i < ribs; ++i) {
            float u = (i + .5f) / ribs;
            V a = inner + right * (width * u), b = outer + right * (run * u);
            V half = right * .016f, lip = up * .024f;
            quad(a - half, b - half, b + lip, a + lip, up, zinc, 9);
            quad(a + lip, b + lip, b + half, a + half, up, zinc, 9);
        }
        float mid = (start(reach) + end(reach)) * .5f;
        box(mid, 3.346f, reach, run, .088f, .117f, iron);
        box(mid, 3.984f, reach + .032f, run, .073f, .16f, iron);
        int diamonds = int(run / .384f);
        for (int i = 0; i < diamonds; ++i) {
            float x = start(reach) + i * run / diamonds;
            for (int j = 0; j < 2; ++j) {
                float d = reach - .032f - j * .036f;
                V a = at(x + j * run / diamonds, 3.421f, d);
                V b = at(x + (1 - j) * run / diamonds, 4.014f, d), web = right * .044f;
                quad(a, b, b + web, a + web, front, iron);
            }
        }
        int posts = std::max(1, int(roundf(run / 5.5f)));
        for (int i = 0; i <= posts; ++i) {
            if (!i && face != Wellington)
                continue;
            float x = start(reach) + .116f + (run - .232f) * i / posts, z = reach - .134f;
            shaft(x, -.48f, z, 4.5f, .069f, .051f, iron);
            shaft(x, -.48f, z, 1.13f, .106f, .091f, iron);
            for (float y : {.636f, 3.38f, 3.61f, 3.776f})
                shaft(x, y, z, .081f, .106f, .118f, iron * 1.26f);
            column(x, 3.684f, z, .49f, .082f, iron);
        }
        if (face == Entrance) {
            box(mid, 3.369f, 2.627f, run - .419f, .609f, .16f, iron * .63f);
            inscription(@"BOCELLI ESPRESSO", mid, 3.679f, 2.65f, run - .599f, .391f, V{1, .985f, .949f});
            box(width * .5f, 4.662f, .516f, width + .666f, 1.76f, .147f, ebony);
            inscription(@"FOR LEASE", width * .5f, 5.905f, .538f, width, .418f, cream);
            panel(width * .5f, 5.53f, .535f, width, .028f, cream);
            inscription(@"HERITAGE OFFICES", width * .5f, 5.218f, .538f, width, .175f, cream);
            inscription(@"150 WILLIAM STREET", width * .5f, 4.919f, .538f, width, .139f, cream);
        } else if (face == Wellington) {
            box(2.33f, 3.351f, 2.625f, 3.72f, .605f, .18f, iron);
            inscription(@"DENTAL CENTRE", 2.33f, 3.663f, 2.646f, 3.48f, .25f, cream);
        }
    }
    void shop(float a, float b, bool entry) {
        float w = b - a, x = (a + b) * .5f;
        if (entry) {
            box(x, -.38f, .168f, w, 4.93f, .198f, render);
            box(x, 0, .24f, 1.806f, 2.916f, .25f, iron);
            for (float s : {-1.f, 1.f}) {
                panel(x + s * .389f, .26f, .254f, .719f, 2.5f, pane, 3);
                box(x + s * .121f, 1.02f, .346f, .051f, .46f, .12f, bronze, 9);
                panel(x + s * 1.446f, .26f, .186f, .823f, 2.485f, ochre);
                panel(x + s * 1.446f, .301f, .193f, .74f, 2.402f, render);
            }
            for (int j = 0; j < 9; ++j)
                box(x, 2.96f + .124f * j, .29f, 2.18f, .065f, .18f, trim);
            return;
        }
        box(x, -.56f, .136f, w, .782f, .194f, iron);
        panel(x, .222f, .05f, w, 3.699f, ebony, 24);
        int panes = std::max(2, int(roundf(w / 1.31f)));
        for (int j = 0; j <= panes; ++j)
            box(a + w * j / panes, .16f, .158f, .081f, 3.86f, .169f, ebony);
        box(x, 2.868f, .169f, w, .094f, .176f, iron);
        box(x, 3.644f, .174f, w, .36f, .205f, iron);
        for (float s : {-1.f, 1.f})
            box(x + s * (w * .5f - .153f), -.46f, .267f, .316f, 4.53f, .305f, render);
    }
    void build() {
        panel(width * .5f, -.68f, 0, width, 16.01f, render);
        course(4.801f, .143f, .236f, ochre);
        course(4.94f, .241f, .338f, trim);
        course(5.18f, .24f, .285f, render);
        course(5.41f, .086f, .331f, trim);
        course(5.96f, .187f, .176f, trim);
        course(8.84f, .105f, .112f, trim);
        course(9.126f, .111f, .186f, ochre);
        course(9.22f, .131f, .287f, trim);
        course(9.35f, .128f, .182f, render);
        course(9.479f, .082f, .243f, trim);
        course(10.392f, .066f, .123f, trim);
        course(12.827f, .103f, .183f, trim);
        course(13.34f, .11f, .305f, trim);
        course(13.45f, .179f, .247f, render);
        course(13.625f, .146f, .349f, trim);
        course(13.77f, .621f, .142f, render);
        course(14.39f, .126f, .232f, trim);
        course(14.51f, .117f, .309f, ochre);
        course(14.625f, .091f, .405f, render);
        int teeth = int(width / .44f);
        for (int i = 0; i < teeth; ++i)
            box(width * (i + .5f) / teeth, 14.685f, .577f, .142f, .206f, .335f, trim);
        course(14.872f, .079f, .654f, ochre);
        course(14.95f, .114f, .711f, trim);
        course(15.063f, .101f, .495f, render);
        course(15.161f, .276f, .357f, trim);
        course(16.175f, .097f, .177f, ochre);
        course(16.269f, .124f, .235f, render);
        course(16.386f, .189f, .284f, trim);

        if (face == Entrance) {
            box(width * .5f, 15.319f, .112f, width + .097f, 1.18f, .53f, render);
            pilaster(.361f);
            pilaster(width - .361f);
            sash(width * .5f, 1);
            shop(0, width, false);
        } else {
            // The Wellington frontage ends in a narrower, single sash
            // bay. William has three sashes in its southern middle bay.
            bool north = face == Wellington;
            float pier[] = {.376f, north ? 4.35f : 6.71f, north ? 10.16f : 13.21f, north ? 15.53f : 21.60f,
                            width - .376f};
            for (float x : pier)
                pilaster(x);
            for (int i = 0; i < 4; ++i) {
                float a = pier[i], b = pier[i + 1], x = (a + b) * .5f;
                int count = north && i == 0 ? 1 : (!north && i == 2 ? 3 : 2);
                float pitch = north && i == 2 ? 1.649f : (b - a - .867f) / count;
                for (int j = 0; j < count; ++j)
                    sash(x + (j - (count - 1) * .5f) * pitch, 3 * i + j);
                shop(i ? a : 0, i == 3 ? width : b, north && i == 2);
                if (north && (i == 1 || i == 3))
                    inscription(i == 1 ? @"W E L L I N G T O N" : @"B U I L D I N G S", x, 14.075f, .165f,
                                b - a - .724f, .327f, ochre);
                if (i == (north ? 2 : 1))
                    gable(x, b - a + .415f);
                else if (i == (north ? 0 : 3))
                    box(x, 15.317f, .12f, b - a + .751f, 1.051f, .438f, render);
                else
                    parapet(a - .376f, b + .376f);
            }
        }
        canopy();
    }
};

inline void wellington(std::vector<float> &mesh, const World &world) {
    float y = world.height(296.5599f, -956.149f);
    V corner{296.5599f, y, -956.149f}, east{319.4006f, y, -947.2889f}, south{285.7396f, y, -928.5263f};
    // The OSM footprint gives the two street axes. Set back the entrance
    // by 2.36 m along each to match the photographed diagonal frontage.
    V plan[] = {east,
                corner + simd_normalize(east - corner) * 2.36f,
                corner + simd_normalize(south - corner) * 2.36f,
                south,
                {301.5023f, y, -922.4052f},
                {305.1877f, y, -931.8198f},
                {312.2658f, y, -929.0697f},
                east};
    V up{0, 1, 0}, hub{303.14f, y + 14.91f, -942.26f};
    for (int i = 0; i < 7; ++i) {
        V a = plan[i], b = plan[i + 1], along = b - a;
        Masonry wall{mesh, a, simd_cross(simd_normalize(along), up)};
        wall.quad(hub, a + 14.91f * up, b + 14.91f * up, hub, up, {.372f, .355f, .331f});
        if (i < 3) {
            WellingtonFront(mesh, a, b, static_cast<WellingtonFront::Face>(i)).build();
            continue;
        }
        float width = simd_length(along);
        wall.box(width * .5f, -.85f, 0, width, 16.19f, .254f, {.576f, .295f, .188f}, 25);
        wall.box(width * .5f, 15.23f, .119f, width + .13f, .224f, .475f, wall.cream);
        int bays = int(width / 3.56f);
        for (int j = 0; j < bays; ++j)
            for (float sill : {1.17f, 6.23f, 10.56f})
                wall.window(width * (j + .5f) / bays, sill, .532f, 1.922f, .031f, wall.stone, false);
    }
}
} // namespace motor
