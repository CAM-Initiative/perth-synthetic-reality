// The same local seat coordinates feed the dashboard, trim and rear cameras.
// Surfaces are open only at the window apertures. Reflections on the glazing
// are composited after the world has been shaded.
const V graphite{.126f, .127f, .13f}, suede{.328f, .312f, .289f}, hide{.607f, .376f, .219f};
auto welt = [&](V a, V b, float radius, V color, int material = 18) {
    V axis = simd_normalize(b - a);
    V u = simd_normalize(simd_cross(axis, fabsf(axis.y) > .82f ? X : Y)), v = simd_cross(axis, u);
    for (int i = 0; i < 10; i++) {
        auto side = [&](int k) { return u * cosf(k * 36 * rad) + v * sinf(k * 36 * rad); };
        V n = side(i), m = side(i + 1);
        smoothPanel(a + n * radius, b + n * radius, b + m * radius, a + m * radius, n, n, m, m, color,
                    material);
    }
};

// Rounded inset with a rolled lip. Centre is on the visible face, U and W
// span its full width and height. Mirror UVs follow the curved outline.
auto inset = [&](V centre, V U, V W, float radius, float depth, V color, int material = 18,
                 float param = 0.f) {
    float width = simd_length(U), height = simd_length(W);
    V u = U / width, v = W / height, normal = simd_normalize(simd_cross(u, v));
    float bevel = std::min({.007f, radius * .45f, depth * .63f});
    auto vertex = [&](V p, V n) {
        V d = p - centre;
        data.insert(data.end(),
                    {p.x, p.y, p.z, float(material), n.x, n.y, n.z, param, .5f + simd_dot(d, u) / width,
                     .5f - simd_dot(d, v) / height, -50.f, part, color.x, color.y, color.z, 0});
    };
    auto point = [&](int i, V &n) {
        int corner = (i % 28) / 7;
        float angle = (corner * 90 + i % 7 * 15) * rad;
        n = cosf(angle) * u + sinf(angle) * v;
        return centre + (corner == 0 || corner == 3 ? 1.f : -1.f) * (width * .5f - radius) * u +
               (corner < 2 ? 1.f : -1.f) * (height * .5f - radius) * v + n * radius;
    };
    for (int i = 0; i < 28; ++i) {
        V s, t;
        V a = point(i, s), b = point(i + 1, t);
        if (simd_distance_squared(a, b) < 1.e-12f)
            continue;
        vertex(centre, normal);
        vertex(a, normal);
        vertex(b, normal);
        if (depth == 0)
            continue;
        V c = a + (s - normal) * bevel, d = b + (t - normal) * bevel;
        smoothPanel(a, b, d, c, normal, normal, t, s, color, material);
        smoothPanel(c, d, b + t * bevel - normal * depth, a + s * bevel - normal * depth, s, t, t, s,
                    color * .87f, material);
    }
};

// Small embossed labels use the same cap height in millimetres whether
// printed on an inclined switch, the climate panel or the steering wheel.
auto label = [&](NSString *text, V mid, V u, V v, float width, float cap, V ink, float power) {
    V normal = simd_normalize(simd_cross(u, v));
    drive::lettering(text, 0, 0, width, cap, [&](V a, V b, V c, V d) {
        auto point = [&](V p) { return mid + u * p.x + v * p.y; };
        face(point(a), point(b), point(c), point(d), normal, ink, 20, power);
    });
};
const V satin = steel * .79f;
const V white{.81f, .86f, .899f}, amber{.976f, .506f, .193f}, red{.94f, .211f, .113f};
const V walnut{.264f, .184f, .124f};
// Horizontal vanes sit just inside a two-stage satin surround. The
// thumb tab and narrow vertical blades stand out from the dark duct.
auto vent = [&](V p, float w, float h) {
    inset(p, X * w, Y * h, .015f, .055f, graphite);
    inset(p + Z * .001f, X * (w - .005f), Y * (h - .005f), .012f, .005f, satin, 19);
    inset(p + Z * .002f, X * (w - .009f), Y * (h - .010f), .010f, .003f, shadow);
    for (int i = -2; i <= 2; ++i)
        box(p + Z * .003f + X * (i * w * .152f), V{.002f, h - .015f, .002f}, graphite, 18);
    for (int i = -1; i <= 1; ++i) {
        V a = p + Z * .004f + Y * (h * .192f * i);
        box(a, V{w - .015f, .0022f, .003f}, graphite * 1.4f, 18);
        box(a + Y * .0008f + Z * .0017f, V{w - .017f, .0008f, .0007f}, satin * .68f, 19);
    }
    inset(p + Z * .009f, X * .029f, Y * .008f, .003f, .009f, graphite);
    inset(p + Z * .0097f, X * .023f, Y * .003f, .001f, 0, satin, 19);
};
// The soft lower pad bridges the passenger side to the console, with a
// slim wood fillet and a bright reveal continuing the door waist line.
inset(V{-.493f, .893f, -.348f}, X * .590f, Y * .188f, .023f, .114f, hide * .87f);
inset(V{-.493f, .966f, -.342f}, X * .566f, Y * .035f, .01f, .02f, walnut);
inset(V{-.493f, .947f, -.34f}, X * .566f, Y * .003f, .001f, .003f, satin, 19);
vent(V{-.692f, .960f, -.327f}, .136f, .062f);
inset(V{.667f, .89f, -.334f}, X * .230f, Y * .219f, .035f, .146f, graphite);
inset(V{.661f, .950f, -.327f}, X * .224f, Y * .046f, .018f, .026f, walnut);
inset(V{.661f, .925f, -.325f}, X * .220f, Y * .003f, .001f, .005f, satin, 19);
vent(V{.680f, .959f, -.317f}, .153f, .071f);
for (float s : {-1.f, 1.f}) {
    // Triangular demister vents in the dashboard corners.
    for (int j = 0; j < 4; ++j) {
        float w = .045f - .006f * j;
        V v = dash(.838f * s, .432f + .024f * j) + Y * .0016f;
        V r = simd_normalize(X + s * Z * .12f) * w;
        face(v - r, v + r, v + r + Z * .003f, v - r + Z * .003f, Y, shadow, 18);
    }
}
// Recess the two live analog gauges into a common instrument binnacle.
inset(V{.308f, .948f, -.389f}, X * .48f, Y * .214f, .095f, .061f, graphite);
inset(V{.308f, .952f, -.386f}, X * .45f, Y * .201f, .095f, .022f, shadow);
for (float s : {-1.f, 1.f}) {
    V p{.308f + s * .101f, .958f, -.365f};
    for (int i = 0; i < 72; ++i) {
        float a = i * 5 * rad, b = (i + 1) * 5 * rad;
        auto hood = [&](float t) { return p + xy(t) * .093f + Z * (.013f * (1.f + cosf(t))); };
        V n = -xy((a + b) * .5f);
        face(p + xy(a) * .094f - Z * .022f, p + xy(b) * .094f - Z * .022f, hood(b), hood(a), n, black, 18);
        face(hood(a), hood(b), hood(b) + xy(b) * .0035f, hood(a) + xy(a) * .0035f, Z, graphite, 18);
    }
    // Indicator and wiper stalks remain fixed behind the moving wheel.
    V base{.308f + s * .042f, .904f, -.236f}, end = base + X * (s * .151f) + Y * .027f;
    V dir = simd_normalize(end - base);
    welt(base, end, .011f, black);
    welt(end - dir * .058f, end, .016f, graphite);
    welt(end - dir * .028f, end - dir * .025f, .0164f, satin, 19);
    welt(end - dir * .014f, end - dir * .012f, .0168f, shadow);
    inset(end, s * Z * (-.026f), Y * .026f, .012f, .008f, black);
}
welt(V{.308f, .833f, -.384f}, V{.308f, .990f, -.136f}, .045f, black);
// Centre stack. The radio, hazard switch and dual climate dials sit
// below the dash brow and remain clear of the view over the bonnet.
V stack{-.071f, .866f, -.353f};
inset(stack, X * .268f, Y * .303f, .028f, .142f, graphite);
inset(stack + Z * .004f, X * .249f, Y * .290f, .021f, .012f, black);
V display = stack + Y * .092f + Z * .014f;
inset(display, X * .227f, Y * .119f, .011f, .015f, satin, 19);
inset(display + Z * .001f, X * .224f, Y * .116f, .010f, .005f, black);
inset(display + Z * .002f, X * .203f, Y * .099f, .005f, .004f, V{.078f, .104f, .121f}, 20, .069f);
V centre = display + Z * .003f;
label(@"FM", centre + V{-.080f, .030f, 0}, X, Y, .019f, .007f, amber, .58f);
label(@"96.1", centre + Y * .006f, X, Y, .056f, .018f, white, .72f);
label(@"MHz", centre + V{.039f, .001f, 0}, X, Y, .019f, .006f, white, .42f);
for (int i = -20; i <= 20; ++i) {
    float height = i == 0 ? .015f : (i % 5 == 0 ? .009f : .004f);
    V p = centre + V{.004f * i, -.033f, 0};
    face(p, p + X * .001f, p + X * .001f + Y * height, p + Y * height, Z, i == 0 ? amber : white, 20,
         i == 0 ? .74f : .18f);
}
for (float s : {-1.f, 1.f}) {
    vent(stack + V{s * .065f, 0, .010f}, .097f, .049f);
    V knob = stack + V{s * .091f, -.083f, .027f};
    inset(knob, X * .052f, Y * .052f, .025f, .026f, satin, 19);
    inset(knob + Z * .001f, X * .045f, Y * .045f, .022f, .011f, graphite);
    label(s < 0 ? @"AUTO" : @"A/C", knob + Z * .002f, X, Y, .021f, .005f, white, .52f);
    for (int j = -8; j < 8; ++j) {
        V a = xy(13 * j * rad), b = xy(13 * (j + 1) * rad);
        V p = knob - Z * .019f;
        face(p + a * .030f, p + b * .030f, p + b * .032f, p + a * .032f, Z,
             j < 0 ? V{.168f, .525f, .964f} : red, 20, .61f);
    }
    label(s < 0 ? @"23.0" : @"22.0", stack + V{s * .037f, -.073f, .006f}, X, Y, .042f, .012f, white, .71f);
    for (int j = 0; j < 3; ++j) {
        V p = stack + V{s * (.012f + .019f * j), -.104f, .011f};
        inset(p, X * .016f, Y * .021f, .003f, .009f, graphite);
        inset(p + Z * .001f, X * .006f, Y * .0018f, .0007f, 0, j == 0 ? amber : white, 20, .41f);
    }
}
V hazard = stack + Z * .013f;
inset(hazard, X * .023f, Y * .036f, .005f, .01f, graphite);
for (int j = 0; j < 3; ++j) {
    V a = xy(j * 120.f * rad), b = xy((j + 1) * 120.f * rad), p = hazard + Z * .001f;
    face(p + a * .009f, p + b * .009f, p + b * .006f, p + a * .006f, Z, red, 20, .56f);
}
// The screen's rubber reveal sweeps into the two A-pillars. A recessed
// cant rail on either side keeps the roof continuous through a head turn.
auto header = [](float x) -> V { return {x, 1.638f - .04f * x * x, -.405f + .114f * x * x}; };
for (int i = 0; i < 48; ++i) {
    auto section = [&](int k, int j) {
        V p = header((k - 24) * .038f);
        constexpr float arc[][2] = {{.018f, -.024f}, {-.007f, -.017f}, {-.012f, 0},    {-.009f, .013f},
                                    {0, .020f},      {.016f, .030f},   {.044f, .077f}, {.054f, .24f},
                                    {.057f, 1.f},    {-.01f, 1.65f},   {-.092f, 2.1f}};
        return p + Y * arc[j][0] + Z * arc[j][1];
    };
    for (int j = 0; j < 10; ++j) {
        V a = section(i, j), b = section(i + 1, j), c = section(i + 1, j + 1), d = section(i, j + 1);
        face(a, b, c, d, simd_cross(b - a, d - a), j < 4 ? black : suede, 18);
    }
}
inset(V{0, 1.622f, -.182f}, X * .206f, Z * .272f, .038f, .093f, graphite);
inset(V{0, 1.617f, -.191f}, X * .169f, Z * .199f, .031f, .018f, black);
for (float s : {-1.f, 1.f}) {
    V read{s * .043f, 1.613f, -.149f};
    inset(read, X * .061f, Z * .078f, .019f, .012f, steel * .67f, 19);
    inset(read - Y * .002f, X * .054f, Z * .071f, .017f, .003f, V{.63f, .598f, .544f}, 20, .044f);
    for (int i = 0; i < 3; i++)
        inset(V{s * (.018f + .023f * i), 1.613f, -.233f}, X * .017f, Z * .034f, .004f, .005f, graphite);

    // Folded sun visor, hinge barrels and recessed vanity cover.
    V visor{s * .466f, 1.638f, -.191f};
    inset(visor, X * .507f, Z * .202f, .028f, .076f, suede * .84f);
    V door = visor - Y * .004f - X * (.034f * s);
    inset(door, X * .237f, Z * .123f, .009f, .014f, black);
    inset(door - Y * .001f, X * .228f, Z * .116f, .008f, .007f, suede * .71f);
    inset(door - Y * .005f + Z * .049f, X * .059f, Z * .008f, .003f, .006f, graphite * .77f);
    for (float offset : {-.217f, .217f}) {
        V p = visor + V{offset, .008f, -.118f};
        welt(p - X * .022f, p + X * .022f, .008f, steel * .63f, 19);
        inset(p, X * .027f, Z * .034f, .008f, .061f, graphite);
    }

    V side = X * s, along = Z * s;
    V top = header(.907f * s);
    welt(top, top + Z * 1.825f, .061f, suede);
    welt(top - Y * .038f, top - Y * .038f + Z * 1.83f, .021f, black);
    // B-pillar trim tapers toward the roof. A recessed webbing guide and
    // latch follow the seat, with a quarter-light behind the door.
    V rail{.972f * s, .962f, .688f};
    V climb = simd_normalize(top + Z * (.688f - top.z) - rail);
    inset(rail + climb * .234f - side * .042f, along * .151f, climb * .821f, .029f, .126f, graphite);
    inset(rail + climb * .298f - side * .052f, along * .113f, climb * .670f, .024f, .04f, suede);
    inset(rail - side * .081f - Y * .234f, along * .212f, Y * .492f, .039f, .129f, graphite);
    V guide = rail + climb * .426f - side * .073f;
    inset(guide, along * .081f, climb * .107f, .025f, .042f, black);
    inset(guide - side * .002f, along * .063f, climb * .018f, .006f, .008f, shadow);
    inset(guide - side * .005f - Y * .416f, along * .049f, Y * .83f, .006f, .007f, graphite * .74f);
    V handle{.806f * s, 1.582f, .20f};
    for (float end : {-.111f, .111f}) {
        V joint = handle + Z * end;
        inset(joint + Y * .008f, X * .071f, Z * .059f, .021f, .119f, suede * .8f);
        welt(joint, joint + Y * .036f, .015f, graphite);
    }
    welt(handle - Z * .112f, handle + Z * .112f, .014f, suede);

    // Upholstered armrest and upper door card. Wrap these past the B-pillar
    // so no road is visible under the rear side light when looking down.
    box(V{s * .955f, .541f, .476f}, V{.121f, .884f, 1.98f}, black, 18);
    V quarter{.864f * s, 1.157f, 1.491f};
    inset(quarter, along * .509f, Y * .951f, .084f, .128f, graphite);
    inset(quarter - side * .009f, along * .448f, Y * .914f, .091f, .021f, suede * .64f);
    inset(V{.876f * s, .78f, 1.051f}, along * .558f, Y * .407f, .047f, .061f, graphite);
    inset(V{.862f * s, .916f, 1.045f}, along * .54f, Y * .050f, .021f, .021f, leather);
    welt(V{s * .972f, .999f, -.53f}, V{s * .972f, .999f, 1.323f}, .021f, black);
    V panel{.878f * s, .799f, .063f};
    inset(panel, along * 1.076f, Y * .316f, .052f, .052f, graphite);
    inset(panel - side * .009f + Y * .121f, along * 1.029f, Y * .057f, .023f, .022f, leather * 1.47f);
    inset(panel - side * .015f + Y * .098f, along * 1.014f, Y * .005f, .002f, .006f, steel * .68f, 19);
    inset(panel - side * .017f + Y * .090f, along * 1.00f, Y * .0026f, .001f, 0, thread, 20, .227f);
    // Saddle-coloured insert returns under the black upper rail.
    inset(panel - side * .011f - Y * .002f, along * 1.018f, Y * .169f, .023f, .023f, hide * .82f);
    // Satin release lever. A raised pivot and the tapered blade stand off
    // the door pocket, catching a different reflection along the return.
    V latch = panel - Z * .196f - side * .015f + Y * .033f;
    inset(latch, along * .238f, Y * .087f, .035f, .026f, leather * .81f);
    inset(latch - side * .001f, along * .23f, Y * .079f, .033f, .008f, shadow);
    V pivot = latch - Z * .072f - side * .008f;
    inset(pivot, along * .053f, Y * .056f, .019f, .016f, graphite);
    inset(pivot + Y * .018f - side * .002f, along * .024f, Y * .003f, .001f, 0, V{.85f, .187f, .07f}, 20,
          .24f);
    auto blade = [&](float t, float angle) {
        float lift = smooth(t);
        V centre =
            pivot + Z * (t * .155f) + Y * (lift * .025f - .006f) - side * (.004f + .016f * sinf(t * 2.5f));
        return centre + (.014f - .006f * lift) * Y * sinf(angle) - side * .0055f * cosf(angle);
    };
    for (int j = 0; j < 12; ++j) {
        float a = j * 30 * rad, b = a + 30 * rad;
        V n = Y * sinf(a) - side * cosf(a), m = Y * sinf(b) - side * cosf(b);
        for (int k = 0; k < 10; ++k) {
            float t = k * .1f, u = t + .1f;
            smoothPanel(blade(t, a), blade(u, a), blade(u, b), blade(t, b), n, n, m, m, steel * 1.08f, 19);
        }
        V end = (blade(1, 0) + blade(1, M_PI)) * .5f;
        face(end, blade(1, a), blade(1, b), end, Z, steel, 19);
    }
    // One recessed switch in the passenger door. The driver's side has
    // four, plus lockout and an adjustable mirror pad. Each rocker has
    // its own finger pocket and small backlit window symbol.
    V arm = panel - side * .111f - Y * .126f + Z * .104f;
    inset(arm, along * .719f, Y * .098f, .044f, .141f, hide);
    V console = arm + Y * .058f + side * .067f - Z * .18f;
    V pad = arm + Y * .051f + side * .070f + Z * .111f;
    inset(pad, X * .088f, -Z * .339f, .036f, .013f, hide * .87f);
    inset(console, X * .101f, -Z * .225f, .022f, .015f, satin * .6f, 19);
    inset(console + Y * .001f, X * .097f, -Z * .220f, .021f, .016f, shadow);
    for (int j = 0; j < (s > 0 ? 4 : 1); ++j) {
        float x = s > 0 ? ((j % 2) - .5f) * .039f : 0;
        V rocker = console + V{x, .005f, .002f + .046f * (j / 2)};
        inset(rocker, X * .032f, -Z * .035f, .005f, .011f, graphite * 1.28f);
        inset(rocker + Y * .003f + Z * .013f, X * .031f, -Z * .006f, .002f, .007f, graphite * 1.35f);
        inset(rocker + Y * .0035f + Z * .015f, X * .025f, -Z * .002f, .0008f, .004f, satin, 19);
        V mark = rocker + Y * .001f - Z * .004f;
        inset(mark, X * .012f, -Z * .008f, .0013f, 0, white, 20, .36f);
        inset(mark + Y * .0003f, X * .009f, -Z * .005f, .001f, 0, graphite);
    }
    if (s > 0) {
        V dial = console - Z * .061f + Y * .008f;
        inset(dial, X * .049f, -Z * .049f, .024f, .012f, satin, 19);
        inset(dial + Y * .001f, X * .045f, -Z * .045f, .022f, .006f, graphite);
        inset(dial + Y * .003f, X * .024f, -Z * .024f, .011f, .006f, black);
        for (float sign : {-1.f, 1.f}) {
            label(sign < 0 ? @"L" : @"R", dial + X * (sign * .033f) - Y * .003f, X, -Z, .008f, .007f, white,
                  .45f);
            inset(console + Z * .087f + X * (sign * .019f) + Y * .004f, X * .032f, -Z * .019f, .005f, .007f,
                  graphite);
        }
    } else {
        inset(console - Z * .043f + Y * .005f, X * .032f, -Z * .019f, .004f, .006f, graphite * 1.22f);
        inset(console + Z * .061f + Y * .004f, X * .068f, -Z * .060f, .016f, .007f, black);
    }
    // An inclined grip joins the latch to the stitched armrest.
    for (int j = 0; j < 16; ++j) {
        auto handle = [&](float t, float a) {
            V root = arm + side * .067f - Z * .056f + Y * .011f;
            return root + Z * (.183f * t) + Y * (.119f * t) + side * (.034f * t - .053f * sinf(M_PI * t)) +
                   side * cosf(a) * .019f + (Y - Z * .65f) * sinf(a) * .016f;
        };
        float a = j * 22.5f * rad, b = a + 22.5f * rad;
        V n = simd_normalize(side * cosf(a) + (Y - Z * .65f) * sinf(a));
        V m = simd_normalize(side * cosf(b) + (Y - Z * .65f) * sinf(b));
        for (int k = 0; k < 10; ++k) {
            float t = k * .1f, u = t + .1f;
            smoothPanel(handle(t, a), handle(u, a), handle(u, b), handle(t, b), n, n, m, m,
                        j == 6 ? satin : leather * 1.33f, j == 6 ? 19 : 18);
        }
    }
    for (int j = 0; j < 85; ++j) {
        V line = arm - side * .0008f + Y * .031f + Z * (j * .0075f - .314f);
        face(line, line + Z * .0049f, line + Z * .0049f + Y * .0013f, line + Y * .0013f, -side, thread, 18);
    }
}

// Footwells and back bench below the parcel shelf.
box(V{0, .235f, .48f}, V{1.87f, .095f, 2.529f}, shadow, 18);
box(V{0, .623f, 1.481f}, V{1.86f, .886f, .434f}, graphite, 18);
for (float s : {-1.f, 1.f}) {
    V cushion{s * .414f, .797f, 1.16f};
    inset(cushion, -X * .788f, (Y + Z * .166f) * .631f, .088f, .19f, hide * .70f);
    inset(cushion - Z * .011f, -X * .453f, (Y + Z * .166f) * .586f, .060f, .05f, hide * .57f);
    inset(cushion + Y * .376f + Z * .082f, -X * .294f, (Y + Z * .166f) * .177f, .058f, .142f, hide);
}
box(V{0, .50f, -.56f}, V{1.911f, .63f, .241f}, black, 18);
inset(V{-.035f, .709f, .010f}, X * .222f, -Z * .932f, .045f, .47f, leather);
inset(V{-.035f, .786f, .30f}, X * .218f, -Z * .34f, .041f, .105f, graphite);
// Satin console bezel, two recessed cupholders and a rotary selector.
inset(V{-.035f, .715f, -.121f}, X * .182f, -Z * .452f, .018f, .021f, steel * .63f, 19);
inset(V{-.035f, .717f, -.121f}, X * .173f, -Z * .44f, .015f, .012f, black);
for (float z : {-.064f, .038f}) {
    V well{-.035f, .719f, z};
    inset(well, X * .093f, -Z * .093f, .045f, .005f, graphite);
    inset(well + Y * .001f, X * .085f, -Z * .085f, .041f, .003f, shadow);
}
V selector{-.035f, .752f, -.210f};
inset(selector, X * .081f, -Z * .081f, .039f, .042f, steel, 19);
inset(selector + Y * .002f, X * .078f, -Z * .078f, .037f, .025f, graphite);
inset(selector + Y * .003f - Z * .026f, X * .003f, -Z * .014f, .001f, 0, ice, 20, .39f);
// Shallow recess for the glovebox below the passenger air vent.
inset(V{-.54f, .782f, -.346f}, X * .564f, Y * .234f, .029f, .099f, graphite);
inset(V{-.54f, .876f, -.337f}, X * .136f, Y * .032f, .009f, .011f, black);
inset(V{-.54f, .880f, -.336f}, X * .112f, Y * .012f, .005f, .007f, steel * .8f, 19);
// The front cushion is 510 x 495 mm. The same longitudinal section is
// carried through the bolster and the pleats, avoiding hard box corners.
constexpr float seatX = -.454f;
auto sq = [](float x) { return x * x; };
auto rounded = [](float x, float power) { return copysignf(powf(fabsf(x), power), x); };
auto upholstery = [&](int rings, int rows, auto point, auto colour) {
    auto normal = [&](float a, float t) {
        V du = point(a + .001f, t) - point(a - .001f, t);
        V dv = point(a, t + .001f) - point(a, t - .001f);
        return simd_normalize(simd_cross(dv, du));
    };
    for (int i = 0; i < rings; ++i) {
        float a = i * (2 * M_PI / rings), b = (i + 1) * (2 * M_PI / rings);
        for (int j = 0; j < rows; ++j) {
            float t = float(j) / rows, u = float(j + 1) / rows;
            smoothPanel(point(a, t), point(b, t), point(b, u), point(a, u), normal(a, t), normal(b, t),
                        normal(b, u), normal(a, u), colour((a + b) * .5f, (t + u) * .5f), 18);
        }
        for (float t : {0.f, 1.f}) {
            V p = .5f * (point(0, t) + point(M_PI, t));
            face(p, point(a, t), point(b, t), p, Y * (2 * t - 1), colour((a + b) * .5f, t), 18);
        }
    }
    // Recessed seams on the side rolls and raised, contrasting topstitch.
    for (float side : {-1.f, 1.f}) {
        auto trim = [&](float a, int steps, float contrast) {
            auto edge = [&](float t, float delta) {
                float angle = side * (a + delta);
                return point(angle, t) + normal(angle, t) * .0012f;
            };
            for (int i = 0; i < steps; ++i) {
                float t = (i + .8f) / (steps + 2), u = t + .66f / (steps + 2), v = t + 1.f / (steps + 2);
                V n = normal(a * side, t);
                face(edge(t, -.013f), edge(t, .007f), edge(v, .007f), edge(v, -.013f), n, shadow, 18);
                for (float d : {-.037f, .021f})
                    face(edge(t, d), edge(t, d + .013f), edge(u, d + .013f), edge(u, d), n, thread * contrast,
                         18);
            }
        };
        trim(.589f, rows * 2, 1.f);
        trim(1.563f, rows * 2, .83f);
    }
};
auto pad = [&](float a, float t) -> V {
    float x = rounded(sinf(a), .404f), z = rounded(cosf(a), .413f);
    float rise = powf(std::max(0.f, 1.f - powf(fabsf(2 * t - 1), 4)), .28f);
    float bolster = .039f * expf(-sq((fabsf(x) - .828f) / .18f));
    return {seatX + x * (.185f + .070f * rise), .405f + .199f * t + .032f * z + bolster * t,
            .152f - z * (.201f + .0465f * rise)};
};
upholstery(48, 14, pad, [&](float a, float t) { return hide * (t < .45f ? .37f : 1.f); });
// Reclined seat back with a lumbar swell low down, recessed insert,
// overstuffed bolsters and a rolled shoulder taper below the headrest.
auto back = [&](float a, float t) -> V {
    float x = rounded(sinf(a), .764f), z = rounded(cosf(a), .731f);
    float crown = std::max(0.f, (t - .865f) / .135f);
    float roll = 1.f - sqrtf(std::max(.00001f, 1.f - crown * crown));
    float width =
        .25f + .013f * expf(-sq((t - .70f) / .20f)) - .048f * smooth((t - .72f) / .28f) - .065f * roll;
    float rib = .067f * expf(-sq((fabsf(x) - .786f) / .189f)) * (1.f - smooth((t - .71f) / .28f));
    float crease = .007f * expf(-sq((fabsf(x) - .639f) / .052f));
    float pads = .011f * powf(fabsf(sinf(5 * M_PI * t)), .70f) * (1.f - smooth((fabsf(x) - .44f) / .21f));
    float lumbar = .034f * expf(-sq((t - .24f) / .21f));
    float lift = (rib + pads + lumbar - crease) * smooth(cosf(a) * 2.f);
    return {seatX + x * width, .507f + .697f * t - .034f * sq(x) * t,
            .393f + .192f * t - z * (.098f - .057f * roll) - lift};
};
upholstery(64, 50, back, [&](float a, float t) {
    float x = fabsf(sinf(a));
    float shade = x < .55f ? .83f : (x > .998f ? .78f : 1.06f);
    return hide * shade * (.8f + .2f * smooth((t - .1f) / .28f));
});
// The restraint rolls over the top and narrows away from the driver's
// view. Two chromed posts sit in black collars sunk into the shoulder.
for (float s : {-1.f, 1.f}) {
    V post{seatX + s * .073f, 1.145f, .564f};
    welt(post, post + Y * .154f, .0063f, steel, 19);
    welt(post, post + Y * .063f, .013f, black);
    inset(post + Y * .065f, X * .037f, -Z * .033f, .016f, .013f, graphite);
}
auto restraint = [&](float a, float t) -> V {
    float x = rounded(sinf(a), .718f), z = rounded(cosf(a), .766f);
    float u = std::max(.00001f, 1.f - powf(fabsf(2 * t - 1.f), 2.46f));
    float roll = powf(u, .423f);
    float half = .037f + .101f * roll;
    return {seatX + x * half, 1.225f + .221f * t - .014f * x * x * t,
            .527f + .018f * t - z * (.013f + .062f * roll)};
};
upholstery(48, 22, restraint, [&](float a, float t) { return hide * (.95f + .085f * cosf(a)); });
// Each reflective face has its own live feed index. Tangents run from
// screen left to screen right when seen from the right-hand driving seat.
auto mirror = [&](V centre, float turn, int feed) {
    V u = cosf(turn) * X - sinf(turn) * Z;
    V n = simd_cross(u, Y);
    float w = feed ? .248f : .288f, h = feed ? .126f : .078f, r = feed ? .034f : .013f;
    inset(centre - n * .007f, u * (w + .030f), Y * (h + .028f), r + .012f, feed ? .091f : .036f, black);
    inset(centre - n * .004f, u * (w + .016f), Y * (h + .016f), r + .007f, .012f, steel * .56f, 19);
    inset(centre - n * .002f, u * (w + .012f), Y * (h + .012f), r + .005f, .005f, shadow);
    inset(centre, u * w, Y * h, r, 0.f, ice, 22, float(feed));
};
V stem = rearGlass + Y * .036f - Z * .025f, cleat = stem + Y * .074f + X * .027f;
welt(stem, cleat, .013f, graphite);
welt(stem + (cleat - stem) * .43f, stem + (cleat - stem) * .54f, .014f, steel * .82f, 19);
welt(cleat, cleat + Y * .024f + Z * .108f, .014f, black);
mirror(rearGlass, 10.f * rad, 0);
for (float s : {-1.f, 1.f}) {
    V glass = wingGlass(s);
    V joint{1.004f * s, 1.010f, -.309f};
    V brace{1.124f * s, 1.03f, -.329f};
    welt(joint, brace, .020f, black);
    welt(joint - Y * .019f, joint + Y * .007f, .041f, graphite);
    mirror(glass, (s > 0 ? -30.f : 37.f) * rad, s > 0 ? 2 : 1);
}
