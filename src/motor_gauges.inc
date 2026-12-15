// Twin instruments in recessed black bezels. Angles follow the 250-degree
// sweep in the cockpit vertex shader. Left is the tachometer, right is speed.
for (int j = 0; j < 2; ++j) {
    const V p{.308f + (j - .5f) * .202f, .958f, -.373f};
    const V ivory{.70f, .68f, .635f}, hot{.86f, .165f, .085f};
    dial(p, .092f, black * .46f, 18);
    dial(p + Z * .0008f, .050f, black * .86f, 18);
    for (int k = 0; k < 96; ++k) {
        V a = xy(k * 3.75f * rad), b = xy((k + 1) * 3.75f * rad);
        auto bevel = [&](float outer, float inner, float z0, float z1, V color, float mat) {
            V back = p + Z * z0, front = p + Z * z1;
            V n = Z * (outer - inner) + (a + b) * (.5f * (z1 - z0));
            face(back + a * outer, back + b * outer, front + b * inner, front + a * inner, n, color, mat);
        };
        bevel(.092f, .089f, -.010f, .005f, black, 18);
        bevel(.089f, .087f, .005f, .006f, steel * .68f, 19);
        bevel(.087f, .084f, .006f, .001f, black * .66f, 18);
        bevel(.084f, .083f, .001f, .001f, steel * .57f, 19);
    }
    auto legend = [&](NSString *text, V offset, float width, float cap, V color, float brightness) {
        // The common lettering mesh is 8 mm proud of its sign plane.
        V base = p - Z * .0057f;
        drive::lettering(text, offset.x, offset.y, width, cap, [&](V a, V b, V c, V d) {
            face(base + a, base + b, base + c, base + d, Z, color, 20, brightness);
        });
    };
    int count = j ? 36 : 40;
    for (int i = 0; i <= count; ++i) {
        float a = (-125.f + 250.f * i / count) * rad;
        bool major = i % (j ? 4 : 5) == 0;
        V ink = !j && i >= 32 ? hot : ivory;
        V dir = xy(a), t = xy(a + M_PI_2) * (major ? .00118f : .00059f);
        V base = p + Z * .0018f, q = base + dir * (major ? .069f : .076f), r = base + dir * .081f;
        face(q - t, q + t, r + t, r - t, Z, ink, 20, major ? .57f : .35f);
        if (major) {
            NSString *number = [NSString stringWithFormat:@"%d", j ? i * 5 : i / 5];
            legend(number, dir * .058f, .0215f, .0094f, ink, .48f);
        }
    }
    legend(j ? @"km/h" : @"RPM × 1000", Y * .029f, .042f, .0058f, ivory, .36f);

    // A tapered illuminated hand over a charcoal counterweight and metal hub.
    part = 2 + j;
    V centre = p + Z * .004f, tip = centre + Y * .075f;
    V foot = centre - Y * .018f, edge = X * .0024f, point = X * .00072f;
    face(foot - edge, foot + edge, centre + edge, centre - edge, Z, black, 18);
    face(centre - edge, centre + edge, tip + point, tip - point, Z, hot, 20, .79f);
    part = 0;
    dial(p + Z * .005f, .008f, steel * .66f, 19);
    dial(p + Z * .006f, .0067f, black, 18);
}
