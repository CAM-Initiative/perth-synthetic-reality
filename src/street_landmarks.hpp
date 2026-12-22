#pragma once
#include "street_buildings.hpp"
#include "street_floor.hpp"

namespace street {
// The parts of central Perth's best-known buildings that a footprint and a facade family cannot give:
// towers, spires, columns, mansards and gates. Outlines and bearings come from the map; heights and
// details were judged from the photographs credited in references/ATTRIBUTION.md.
class Landmarks {
  public:
    std::vector<simd_float4> lights;
    std::vector<Obstacles::Wall> rails; // balustrades and low walls for people on foot
    std::vector<Obstacles::Post> posts;
    static P middle(const Building &b) { P s{0, 0}; for (P p : b.rings[0]) s += p; return s / float(b.rings[0].size()); }
    static constexpr int64_t lookout = 1274392791; // the DNA Tower
    static constexpr int64_t cenotaph = 51138412;  // the State War Memorial
    static constexpr float cenotaphTurn = 1.879f;  // its steps face the west
    static constexpr float flameAt = 79;           // metres from the obelisk to the Flame of Remembrance
    // Lawns that no tree stands on: x, z and radius.
    static void lawns(const Building &b, std::vector<simd_float3> &out) {
        P c = middle(b);
        if (b.id == lookout) out.push_back(V{c.x, c.y, 20});
        if (b.id == cenotaph) {
            P d{-sinf(cenotaphTurn), cosf(cenotaphTurn)};
            for (float s = -4; s < flameAt + 1; s += 6) out.push_back(V{c.x + d.x * s, c.y + d.y * s, s < 34 ? 19.f : s > 62 ? 15.f : 8.f});
        }
    }
    Landmarks(const Ground &g, const std::vector<Building> &all, const Font &f, Mesh &solid, Mesh &fine) : ground(g), font(f), out(solid), small(fine) {
        for (auto &b : all) byId[b.id] = &b;
        townHall();
        stMarys();
        wesley();
        trinity();
        stGeorges();
        postOffice();
        hisMajestys();
        treasury();
        governmentHouse();
        supremeCourt();
        concertHall();
        museum();
        barracksArch();
        londonCourt();
        oldMill();
        cactus();
        walkway();
        dnaTower();
        warMemorial();
    }

  private:
    const Ground &ground;
    const Font &font;
    Mesh &out, &small;
    std::map<int64_t, const Building *> byId;
    static constexpr V brick{.97f, .92f, .87f}, stone{.92f, .88f, .78f}, white{.94f, .93f, .895f},
        slate{.86f, .93f, 1.03f}, // bluer than red: the shader then takes the clay out of the tile picture
        dark{.12f, .125f, .13f}, glassy{.42f, .50f, .55f}, lead{.50f, .55f, .58f};
    enum Side { North, East, South, West }; // of a local frame: -z, +x, +z, -x
    static V facing(int side) { static const V n[] = {{0, 0, -1}, {1, 0, 0}, {0, 0, 1}, {-1, 0, 0}}; return n[side]; }
    static V rightward(int side) { static const V r[] = {{-1, 0, 0}, {0, 0, -1}, {1, 0, 0}, {0, 0, 1}}; return r[side]; }

    const Building *get(int64_t id) const { auto it = byId.find(id); return it == byId.end() ? nullptr : it->second; }
    // The same axes turned a quarter to the right, about a local point.
    static Builder quarter(const Builder &m, V at) { Builder q(m.out); q.along(m.world(at), P{m.ez.x, m.ez.z}); return q; }

    // Textured paint at the same strength as the facade shader's walls.
    static Builder &coat(Builder &m, V colour, int finish, int layer) { return m.paint(colour * .786f, finish, layer); }

    // A surface that people can stand on: 6 is asphalt, 7 paving, 8 steel plate (see earth() in street.metal).
    static void tread(Builder &m, V a, V b, V c, V d, int look) {
        m.paint(V{1, 1, 1});
        m.kind = Earth;
        m.param = float(look);
        m.quad(a, b, c, d);
    }
    void rail(const Builder &m, V a, V b, float high = 1.1f) {
        V p = m.world(a), q = m.world(b);
        rails.push_back({P{p.x, p.z}, P{q.x, q.z}, std::min(p.y, q.y) - .05f, std::max(p.y, q.y) + high});
    }

    // A wall drawn by the facade shader. Seen from outside it runs from right to left, a to b.
    void sheet(const Builder &m, V a, V b, float y0, float y1, const char *style, float groundH = 0, float below = 0, uint32_t seed = 5) {
        int k = styleNamed(style);
        const Style &s = styles[k];
        V p = m.world({a.x, y0, a.z}), q = m.world({b.x, y0, b.z}), d = q - p;
        float len = simd_length(d), H = y1 - y0, usable = H - groundH - s.top;
        d /= len;
        int levels = std::max(groundH > 0 ? 0 : 1, int(lroundf(usable / s.floor)));
        float floorH = levels ? usable / levels : s.floor, bays = std::max(1.f, roundf(len / s.bay));
        float data = float(k + 128 * int(seed & 127) + 16384 * (Building::Front | Building::Street) + 524288 * 16);
        auto put = [&](V at, float v, float u) { out.push_back({at.x, p.y + v, at.z, Wall, d.z, 0, -d.x, data, u, v, 0, 0, len / bays + 64 * bays, floorH, H, groundH}); };
        put(p, -below, 0); put(q, H, bays); put(q, -below, bays);
        put(p, -below, 0); put(p, H, 0); put(q, H, bays);
    }
    void block(const Builder &m, float x0, float x1, float z0, float z1, float y0, float y1, const char *style, float groundH = 0, float below = 0) {
        sheet(m, {x0, 0, z0}, {x1, 0, z0}, y0, y1, style, groundH, below);
        sheet(m, {x1, 0, z0}, {x1, 0, z1}, y0, y1, style, groundH, below);
        sheet(m, {x1, 0, z1}, {x0, 0, z1}, y0, y1, style, groundH, below);
        sheet(m, {x0, 0, z1}, {x0, 0, z0}, y0, y1, style, groundH, below);
    }
    static void deck(Builder &m, float x0, float x1, float z0, float z1, float y, V colour, int layer = Roofing) {
        coat(m, colour, Matte, layer).quad({x0, y, z1}, {x1, y, z1}, {x1, y, z0}, {x0, y, z0});
    }
    // A frustum with flat sides.
    static void drum(Builder &m, float x, float z, float y0, float y1, float r0, float r1, int sides, float turn = 0) {
        for (int i = 0; i < sides; ++i) {
            float a = turn + 2 * pi * i / sides, b = turn + 2 * pi * (i + 1) / sides;
            V p0{x + cosf(a) * r0, y0, z + sinf(a) * r0}, p1{x + cosf(b) * r0, y0, z + sinf(b) * r0}, q0{x + cosf(a) * r1, y1, z + sinf(a) * r1}, q1{x + cosf(b) * r1, y1, z + sinf(b) * r1};
            if (r1 > .01f) m.quad(p1, p0, q0, q1, 0, y0);
            else m.triangle(p1, p0, q0, P{0, y0}, P{simd_length(p1 - p0), y0}, P{simd_length(p1 - p0) / 2, y1});
        }
    }
    static void square(Builder &m, float x, float z, float y0, float y1, float half0, float half1) { drum(m, x, z, y0, y1, half0 * sqrtf(2.f), half1 * sqrtf(2.f), 4, pi / 4); }
    // An opening with a pale surround on a wall: pointed or round headed, with upright bars if it is wide.
    static void window(Builder &m, int side, float along, float y, float w, float h, float off, V trim, V pane, bool pointed = true, int bars = 0) {
        V n = facing(side), r = rightward(side), c = n * off + r * along;
        float rise = pointed ? w * .85f : w * .5f, spring = h - rise;
        auto head = [&](float t) { return pointed ? powf(t, .8f) : sinf(t * pi / 2); };
        auto outline = [&](float grow) {
            std::vector<V> q;
            float a = w / 2 + grow;
            q.push_back(c + r * a + V{0, y - grow * .6f, 0});
            for (int k = 0; k <= 5; ++k) { float t = k / 5.f; q.push_back(c + r * (a * cosf(t * pi / 2)) + V{0, y + spring + (rise + grow) * head(t), 0}); }
            for (int k = 4; k >= 0; --k) { float t = k / 5.f; q.push_back(c - r * (a * cosf(t * pi / 2)) + V{0, y + spring + (rise + grow) * head(t), 0}); }
            q.push_back(c - r * a + V{0, y - grow * .6f, 0});
            return q;
        };
        auto fan = [&](const std::vector<V> &q, float proud) { for (size_t k = 1; k + 1 < q.size(); ++k) m.triangle(q[0] + n * proud, q[k] + n * proud, q[k + 1] + n * proud, P{0, 0}, P{1, 0}, P{1, 1}); };
        coat(m, trim, Matte, Render); fan(outline(std::min(.32f, .10f + w * .05f)), .03f);
        m.paint(pane, GlassFinish); fan(outline(0), .05f);
        coat(m, trim * .9f, Matte, Render);
        for (int k = 1; k <= bars; ++k) {
            float e = w * (float(k) / (bars + 1) - .5f), top = spring + rise * head(acosf(std::min(1.f, fabsf(e) / (w / 2))) * 2 / pi);
            V p = c + r * e + n * .05f, u = r * .065f;
            m.quad(p - u + V{0, y, 0}, p + u + V{0, y, 0}, p + u + V{0, y + top, 0}, p - u + V{0, y + top, 0});
        }
    }
    // Several lights side by side within one pale frame.
    static void lancets(Builder &m, int side, float along, float y, int count, float w, float h, float off, V trim, V pane) {
        float pitch = w * 1.36f;
        for (int k = 0; k < count; ++k) window(m, side, along + (k - (count - 1) / 2.f) * pitch, y, w, h, off, trim, pane);
    }
    static void disc(Builder &m, int side, float along, float y, float r, float off, V colour, int finish = Matte) {
        V n = facing(side), q = rightward(side), up{0, 1, 0}, c = n * off + q * along + up * y;
        m.paint(colour, finish);
        for (int k = 0; k < 24; ++k) { float a = k * pi / 12, b = (k + 1) * pi / 12; m.triangle(c, c + (q * cosf(a) + up * sinf(a)) * r, c + (q * cosf(b) + up * sinf(b)) * r, P{0, 0}, P{1, 0}, P{0, 1}); }
    }
    static void rose(Builder &m, int side, float along, float y, float r, float off, V trim, V pane) {
        disc(m, side, along, y, r * 1.28f, off + .03f, trim);
        disc(m, side, along, y, r, off + .05f, pane, GlassFinish);
        V n = facing(side), q = rightward(side), up{0, 1, 0}, c = n * (off + .06f) + q * along + up * y;
        coat(m, trim, Matte, Render);
        for (int k = 0; k < 6; ++k) { float a = k * pi / 6; V d = (q * cosf(a) + up * sinf(a)) * r; m.tube(c - d, c + d, r * .05f, r * .05f, 4); }
    }
    static void battlements(Builder &m, float x0, float x1, float z0, float z1, float y, float tooth, V colour, int layer, V cap) {
        auto merlon = [&](float x, float z, float w, float d) {
            coat(m, colour, Matte, layer).box(x, y, z, w, tooth * .95f, d);
            coat(m, cap, Matte, Render).box(x, y + tooth * .95f, z, w + .08f, .10f, d + .08f);
        };
        for (float s : {0.f, 1.f}) {
            int n = std::max(2, int((x1 - x0) / (tooth * 2)));
            for (int i = 0; i <= n; ++i) merlon(x0 + (x1 - x0) * i / n, s > 0 ? z1 : z0, tooth, .34f);
            int k = std::max(2, int((z1 - z0) / (tooth * 2)));
            for (int i = 1; i < k; ++i) merlon(s > 0 ? x1 : x0, z0 + (z1 - z0) * i / k, .34f, tooth);
        }
    }
    // A pitched roof along local x with stone-edged end walls.
    static void gable(Builder &m, float x0, float x1, float half, float y, float rise, V roof, int roofLayer, V wall, int wallLayer, V coping, float eave = .4f) {
        float s = rise / half, drop = eave * s;
        coat(m, roof, Matte, roofLayer);
        m.quad({x0, y - drop, half + eave}, {x1, y - drop, half + eave}, {x1, y + rise, 0}, {x0, y + rise, 0});
        m.quad({x1, y - drop, -half - eave}, {x0, y - drop, -half - eave}, {x0, y + rise, 0}, {x1, y + rise, 0});
        coat(m, wall, Matte, wallLayer);
        m.triangle({x0, y, -half}, {x0, y, half}, {x0, y + rise, 0}, P{0, 0}, P{2 * half, 0}, P{half, rise});
        m.triangle({x1, y, half}, {x1, y, -half}, {x1, y + rise, 0}, P{0, 0}, P{2 * half, 0}, P{half, rise});
        coat(m, coping, Matte, Render);
        for (float x : {x0, x1}) for (float e : {-1.f, 1.f}) {
            V a{x, y - .1f, e * (half + .15f)}, t{x, y + rise + .22f, 0}, w{.26f, 0, 0}, up{0, .26f, 0};
            m.quad(a - w + up, a + w + up, t + w + up, t - w + up); m.quad(a + w + up, a - w + up, t - w + up, t + w + up);
            for (float q : {-1.f, 1.f}) { m.quad(a + w * q, t + w * q, t + w * q + up, a + w * q + up); m.quad(t + w * q, a + w * q, a + w * q + up, t + w * q + up); }
        }
    }
    // Four slopes that meet in a ridge, or a point if the plan is square.
    static void hip(Builder &m, float x0, float x1, float z0, float z1, float y, float rise, V colour, int layer) {
        float c = (z0 + z1) / 2, r = std::min((x1 - x0) / 2, (z1 - z0) / 2);
        V a{x0, y, z1}, b{x1, y, z1}, d{x1, y, z0}, e{x0, y, z0}, p{x0 + r, y + rise, c}, q{x1 - r, y + rise, c};
        coat(m, colour, Matte, layer);
        if (q.x - p.x > .02f) { m.quad(a, b, q, p); m.quad(d, e, p, q); }
        else { m.triangle(a, b, p, P{0, 0}, P{x1 - x0, 0}, P{r, rise}); m.triangle(d, e, p, P{0, 0}, P{x1 - x0, 0}, P{r, rise}); }
        m.triangle(b, d, q, P{0, 0}, P{z1 - z0, 0}, P{r, rise});
        m.triangle(e, a, p, P{0, 0}, P{z1 - z0, 0}, P{r, rise});
    }
    static void pinnacle(Builder &m, float x, float z, float y, float w, float h, V colour, int layer) {
        coat(m, colour, Matte, layer).box(x, y, z, w, h * .42f, w);
        square(m, x, z, y + h * .42f, y + h, w * .62f, 0);
    }
    static void column(Builder &m, float x, float z, float y0, float y1, float r, V colour) {
        coat(m, colour, Matte, Render).box(x, y0, z, r * 2.7f, r * .7f, r * 2.7f);
        m.tube({x, y0 + r * .7f, z}, {x, y1 - r * 1.1f, z}, r, r * .86f, 14);
        m.box(x, y1 - r * 1.1f, z, r * 2.5f, r * .45f, r * 2.5f);
        m.box(x, y1 - r * .65f, z, r * 2.9f, r * .65f, r * 2.9f);
    }
    static void urn(Builder &m, float x, float z, float y, float r, V colour) {
        coat(m, colour, Matte, Render).lathe(x, z, {P{r * .8f, y}, P{r * .35f, y + r * .5f}, P{r, y + r * 1.6f}, P{r * .85f, y + r * 2.2f}, P{r * .3f, y + r * 2.7f}, P{0, y + r * 3.4f}}, 10);
    }
    static void clock(Builder &m, int side, float along, float y, float r, float off, V rim, V face, V hand) {
        V n = facing(side), q = rightward(side), up{0, 1, 0}, c = n * off + q * along + up * y;
        disc(m, side, along, y, r * 1.14f, off + .02f, rim);
        disc(m, side, along, y, r, off + .035f, face, Satin);
        m.paint(hand, Matte);
        auto bar = [&](float a, float from, float to, float w, float proud) {
            V d = q * sinf(a) + up * cosf(a), s = q * cosf(a) - up * sinf(a);
            m.quad(c + n * proud + d * from - s * w, c + n * proud + d * from + s * w, c + n * proud + d * to + s * w, c + n * proud + d * to - s * w);
        };
        for (int k = 0; k < 12; ++k) bar(k * pi / 6, r * .72f, r * .94f, r * (k % 3 ? .035f : .06f), .045f);
        bar(10.2f * pi / 6, -r * .1f, r * .52f, r * .045f, .05f);
        bar(2.4f * pi / 6, -r * .12f, r * .80f, r * .03f, .055f);
    }
    static void flag(Builder &m, V at, float high, V cloth = {.08f, .14f, .42f}) {
        m.paint(white, Satin).tube(at, at + V{0, high, 0}, .05f, .03f, 6);
        V p[] = {at + V{.04f, high - 1.1f, 0}, at + V{.9f, high - 1.2f, .16f}, at + V{1.7f, high - 1.25f, -.05f}}, up{0, 1.f, 0};
        m.paint(cloth, Matte);
        for (int k = 0; k < 2; ++k) { m.quad(p[k], p[k + 1], p[k + 1] + up, p[k] + up); m.quad(p[k + 1], p[k], p[k] + up, p[k + 1] + up); }
    }
    // A steep roof that leans in from the wall top to a flat crown, with stone dormers.
    void mansard(const Building &b, float y, float rise, float in, V tint, int layer, bool dormers) {
        const auto &r = b.rings[0];
        size_t n = r.size();
        std::vector<P> q(n);
        for (size_t i = 0; i < n; ++i) {
            P a = simd_normalize(r[i] - r[(i + n - 1) % n]), c = simd_normalize(r[(i + 1) % n] - r[i]), t = simd_normalize(a + c + P{1e-6f, 0}), k{-t.y, t.x};
            q[i] = r[i] + k * (in / std::max(.35f, simd_dot(P{-a.y, a.x}, k)));
        }
        // The ring's winding decides which side is inwards.
        float turn = 0;
        for (size_t i = 0; i < n; ++i) { P a = r[i], c = r[(i + 1) % n]; turn += a.x * c.y - a.y * c.x; }
        if (turn < 0) for (size_t i = 0; i < n; ++i) q[i] = r[i] * 2 - q[i];
        Builder m(out);
        for (size_t i = 0; i < n; ++i) {
            size_t j = (i + 1) % n;
            V a{r[i].x, y, r[i].y}, c{r[j].x, y, r[j].y}, d{q[j].x, y + rise, q[j].y}, e{q[i].x, y + rise, q[i].y};
            float l = simd_length(c - a);
            if (l < .3f) continue;
            coat(m, tint, Matte, layer);
            m.quad(a, c, d, e); m.quad(c, a, e, d);
            if (!dormers || l < 7) continue;
            V u = (c - a) / l, inw = simd_normalize(V{e.x + d.x - a.x - c.x, 0, e.z + d.z - a.z - c.z});
            Builder w(small);
            int k = std::max(1, int(l / 4.6f));
            for (int s = 0; s < k; ++s) {
                V at = a + u * (l * (s + .5f) / k) + inw * (in * .22f) + V{0, rise * .10f, 0};
                w.along(at, P{u.x, u.z});
                float f = simd_dot(w.ez, inw) < 0 ? 1.f : -1.f, high = rise * .58f;
                coat(w, stone, Matte, Render).box(0, 0, -f * .55f, 1.45f, high, 1.3f);
                w.box(0, high, -f * .5f, 1.75f, .16f, 1.5f);
                w.paint(glassy * .5f, GlassFinish).box(0, .3f, f * .105f, .82f, high * .72f, .03f);
                coat(w, stone, Matte, Render);
                for (float o : {-1.f, 1.f}) w.triangle({-o * .85f, high + .16f, f * .2f}, {o * .85f, high + .16f, f * .2f}, {0, high + .95f, f * .2f}, P{0, 0}, P{1, 0}, P{0, 1});
                coat(w, tint, Matte, layer);
                for (float o : {-1.f, 1.f}) for (float z : {-1.f, 1.f}) {
                    V p{o * .92f, high + .12f, f * .24f}, t{0, high + 1.f, f * .24f}, back{0, 0, -f * 1.6f};
                    if (z < 0) w.quad(p, t, t + back, p + back); else w.quad(t, p, p + back, t + back);
                }
            }
        }
        coat(m, tint * .8f, Matte, Roofing);
        for (size_t k = 0; k + 2 < b.roofTriangles.size(); k += 3) {
            V t[3];
            bool fine = true;
            for (int i = 0; i < 3; ++i) { size_t v = b.roofTriangles[k + size_t(i)]; fine &= v < n; if (fine) t[i] = V{q[v].x, y + rise, q[v].y}; }
            if (!fine) continue;
            if (simd_cross(t[1] - t[0], t[2] - t[0]).y < 0) std::swap(t[1], t[2]);
            m.triangle(t[0], t[1], t[2], P{t[0].x, t[0].z}, P{t[1].x, t[1].z}, P{t[2].x, t[2].z});
        }
    }

    // Perth Town Hall, 1870: Hay Street to the north, Barrack Street to the west, and the clock tower on the corner.
    void townHall() {
        auto *b = get(25560004);
        if (!b) return;
        P c = middle(*b), d{.934f, .358f};
        Builder m(out);
        m.along({c.x, b->datum, c.y}, d);
        const float X = 19.75f, Z = 13.1f, w = 3.5f;
        const V pale{.95f, .94f, .90f}, tile{.90f, .93f, .97f};
        // The arcaded ground storey and its white balustrade.
        block(m, -X, X, -Z, Z, 0, 6.6f, "townHall", 5.3f, 1.4f);
        deck(m, -X, X, -Z, Z, 6.6f, V{.8f, .8f, .78f});
        coat(m, pale, Matte, Render);
        for (float s : {-1.f, 1.f}) {
            m.box(0, 6.45f, s * (Z - .12f), X * 2 + .3f, .3f, .6f); m.box(0, 7.55f, s * (Z - .15f), X * 2, .2f, .4f);
            m.box(s * (X - .12f), 6.45f, 0, .6f, .3f, Z * 2 + .3f); m.box(s * (X - .15f), 7.55f, 0, .4f, .2f, Z * 2);
        }
        Builder f(small);
        coat(f.along({c.x, b->datum, c.y}, d), pale, Matte, Render);
        for (float x = -X + .3f; x < X; x += .42f) for (float s : {-1.f, 1.f}) f.tube({x, 6.7f, s * (Z - .15f)}, {x, 7.55f, s * (Z - .15f)}, .085f, .06f, 5);
        for (float z = -Z + .3f; z < Z; z += .42f) for (float s : {-1.f, 1.f}) f.tube({s * (X - .15f), 6.7f, z}, {s * (X - .15f), 7.55f, z}, .085f, .06f, 5);
        // The hall above, under one steep slate roof with a small gable in the middle of each side.
        block(m, -X + .1f, X - .1f, -8.6f, 8.6f, 6.6f, 11.4f, "townHall");
        gable(m, -X + .1f, X - .1f, 8.6f, 11.4f, 7.6f, tile, RoofTile, brick, Brick, pale);
        for (int s : {West, East}) { rose(m, s, 0, 15.4f, 1.0f, X - .1f, pale, dark); lancets(m, s, 0, 8.4f, 5, .95f, 4.6f, X - .1f, pale, dark); }
        for (float s : {-1.f, 1.f}) {
            Builder g = quarter(m, {0, 0, s * 5.5f});
            block(g, -3.4f, 3.4f, -2.4f, 2.4f, 6.6f, 11.6f, "townHall");
            gable(g, -3.4f, 3.4f, 2.4f, 11.6f, 3.6f, tile, RoofTile, brick, Brick, pale);
        }
        // Corner pavilions with pyramid roofs.
        for (P q : {P{X - 3.4f, -Z + 3.4f}, P{X - 3.4f, Z - 3.4f}, P{-X + 3.4f, Z - 3.4f}}) {
            block(m, q.x - 3.35f, q.x + 3.35f, q.y - 3.35f, q.y + 3.35f, 6.6f, 11.2f, "townHall");
            coat(m, pale, Matte, Render).box(q.x, 11.1f, q.y, 7.1f, .32f, 7.1f);
            coat(m, tile, Matte, RoofTile); square(m, q.x, q.y, 11.4f, 18.6f, 3.45f, .12f);
            for (float x : {-1.f, 1.f}) for (float z : {-1.f, 1.f}) coat(m, pale, Matte, Render).lathe(q.x + x * 3.2f, q.y + z * 3.2f, {P{.2f, 8.6f}, P{.55f, 9.4f}, P{.55f, 12.2f}, P{.68f, 12.3f}, P{0, 14.3f}}, 8);
        }
        // The tower.
        Builder t(out);
        t.along(m.world({-X + w, 0, -Z + w}), d);
        coat(t, brick, Matte, Brick); square(t, 0, 0, -1.4f, 28.8f, w, w);
        for (float y : {7.5f, 16.0f, 21.9f, 28.5f}) coat(t, pale, Matte, Render).box(0, y, 0, w * 2 + .5f, .34f, w * 2 + .5f);
        for (int s = 0; s < 4; ++s) {
            lancets(t, s, 0, 2.6f, 2, .7f, 2.0f, w, pale, dark);
            lancets(t, s, 0, 8.1f, 3, 1.0f, 5.0f, w, pale, V{.20f, .07f, .06f});
            V n = facing(s), r = rightward(s);
            auto panel = [&](float y, float wide, float high, float proud, V colour) {
                V p = n * (w + proud);
                coat(t, colour, Matte, Render).quad(p - r * (wide / 2) + V{0, y, 0}, p + r * (wide / 2) + V{0, y, 0}, p + r * (wide / 2) + V{0, y + high, 0}, p - r * (wide / 2) + V{0, y + high, 0});
            };
            panel(13.6f, 3.8f, 1.7f, .04f, pale); panel(14.0f, 2.8f, .8f, .06f, V{.25f, .24f, .22f});
            lancets(t, s, 0, 16.6f, 4, .82f, 4.8f, w, pale, dark);
            panel(22.7f, 4.0f, 4.0f, .05f, pale);
            clock(t, s, 0, 24.7f, 1.62f, w + .05f, V{.30f, .28f, .22f}, V{.62f, .70f, .66f}, V{.12f, .10f, .06f});
            for (int k = -4; k <= 4; ++k) { V q = n * (w + .12f) + r * (k * .72f); coat(t, pale, Matte, Render).box(q.x, 27.2f, q.z, .34f, .7f, .34f); }
        }
        for (float x : {-1.f, 1.f}) for (float z : {-1.f, 1.f}) {
            coat(t, pale, Matte, Render).lathe(x * w, z * w, {P{.1f, 21.0f}, P{.5f, 22.0f}, P{.92f, 23.3f}}, 12);
            coat(t, brick, Matte, Brick).lathe(x * w, z * w, {P{.86f, 23.3f}, P{.86f, 29.6f}}, 12);
            for (float y : {24.6f, 27.f, 29.5f}) coat(t, pale, Matte, Render).lathe(x * w, z * w, {P{.88f, y}, P{1.0f, y}, P{1.0f, y + .3f}, P{.88f, y + .3f}}, 12);
            t.lathe(x * w, z * w, {P{1.05f, 29.8f}, P{.75f, 30.9f}, P{.1f, 32.6f}, P{0, 32.7f}}, 12);
        }
        battlements(t, -w, w, -w, w, 28.8f, .62f, brick, Brick, pale);
        coat(t, tile * .95f, Matte, RoofTile); square(t, 0, 0, 29.f, 37.6f, w - .35f, .85f);
        t.paint(dark, Metal);
        for (float e : {-.8f, .8f}) { t.box(0, 37.6f, e, 1.7f, .9f, .05f); t.box(e, 37.6f, 0, .05f, .9f, 1.7f); }
        flag(t, {0, 37.5f, 0}, 6.f);
        for (P q : {P{0, -Z - 1.5f}, P{-X - 1.5f, 3.f}, P{10.f, -Z - 1.5f}}) { V p = m.world({q.x, 3.4f, q.y}); lights.push_back(simd_float4{p.x, p.y, p.z, .5f}); }
    }
    // St Mary's Cathedral on Victoria Square: the 1865 church to the west, the 1930 transept and chancel
    // to the east, and the glass drums and slim tower of 2009 between them.
    void stMarys() {
        auto *b = get(146999979);
        if (!b) return;
        Builder m(out);
        m.along({1093.3f, b->datum, -507.2f}, P{.934f, .357f});
        const V tile{.62f, .86f, .60f}, rubble{.96f, 1.03f, 1.12f}, buff{1.05f, .99f, .92f}, cream{.95f, .91f, .80f}, pane{.13f, .12f, .17f};
        // Old nave, porch and south-west tower.
        block(m, -31, -14, -6, 6, 0, 8.8f, "cathedralRender", 0, 1.2f);
        gable(m, -31, -14, 6, 8.8f, 7.4f, slate, RoofTile, buff, Limestone, cream);
        lancets(m, West, 0, 5.4f, 3, 1.3f, 5.6f, 31, cream, pane);
        rose(m, West, 0, 13.f, .8f, 31, cream, pane);
        block(m, -33, -31, -2.6f, 2.6f, 0, 3.6f, "cathedralRender", 0, 1.2f);
        gable(m, -33, -31, 2.6f, 3.6f, 3.f, slate, RoofTile, buff, Limestone, cream, .2f);
        window(m, West, 0, .1f, 2.2f, 4.2f, 33, cream, V{.12f, .07f, .05f});
        for (float z : {-6.f, 6.f}) pinnacle(m, -31, z, 0, 1.1f, 14.5f, cream, Limestone);
        const P old{-27.6f, 8.6f};
        coat(m, buff, Matte, Limestone); square(m, old.x, old.y, -1.2f, 18.f, 2.5f, 2.4f);
        for (float y : {6.f, 12.f, 17.6f}) coat(m, cream, Matte, Render).box(old.x, y, old.y, 5.4f, .3f, 5.4f);
        {
            Builder t(out);
            t.along(m.world({old.x, 0, old.y}), P{.934f, .357f});
            for (int s = 0; s < 4; ++s) { window(t, s, 0, 12.8f, 1.5f, 4.f, 2.42f, cream, pane, true, 1); window(t, s, 0, 7.f, .9f, 3.f, 2.45f, cream, pane); }
            battlements(t, -2.4f, 2.4f, -2.4f, 2.4f, 18.f, .7f, buff, Limestone, cream);
            for (float x : {-1.f, 1.f}) for (float z : {-1.f, 1.f}) pinnacle(t, x * 2.4f, z * 2.4f, 17.6f, .9f, 4.6f, cream, Limestone);
            coat(t, slate * .8f, Matte, RoofTile); drum(t, 0, 0, 18.f, 30.f, 1.9f, 0, 8, pi / 8);
            t.paint(dark, Metal).tube({0, 29.8f, 0}, {0, 32.f, 0}, .05f, .03f, 5);
            // The slim tower of 2009.
            Builder n(out);
            n.along(m.world({-28.2f, 0, -8.6f}), P{.934f, .357f});
            coat(n, V{1.f, .98f, .90f}, Matte, Precast); square(n, 0, 0, -1.2f, 24.f, 2.1f, 2.0f);
            for (float x : {-1.f, 1.f}) for (float z : {-1.f, 1.f}) n.box(x * 1.95f, -1.2f, z * 1.95f, .8f, 26.6f, .8f);
            for (int s = 0; s < 4; ++s) for (float e : {-.5f, .5f}) for (float y : {7.f, 13.f, 19.f}) window(n, s, e, y, .55f, 3.4f, 2.06f, V{.93f, .91f, .84f}, dark, false);
            n.paint(lead, Metal); drum(n, 0, 0, 24.f, 37.5f, 1.7f, 0, 8, pi / 8);
            n.paint(V{.80f, .80f, .78f}, Metal).tube({0, 37.3f, 0}, {0, 40.f, 0}, .05f, .03f, 5);
            n.box(0, 38.9f, 0, .9f, .10f, .10f);
        }
        // The nave between, with its clerestory, and the two drums.
        block(m, -14, 0, -7.4f, 7.4f, 0, 14.2f, "drum");
        gable(m, -14, 0, 7.4f, 14.2f, 8.f, tile, RoofTile, V{1.f, .97f, .88f}, Precast, cream);
        for (float s : {-1.f, 1.f}) {
            std::vector<V> arc;
            const P c{-8.f, -4.2f};
            for (int k = 0; k <= 9; ++k) { float a = pi * (.5f + .5f * k / 9.f); arc.push_back(V{c.x + 20.f * cosf(a), 0, s * (c.y * -1 + 18.f * sinf(a))}); }
            arc.insert(arc.begin(), V{-1.2f, 0, arc[0].z});
            for (size_t k = 0; k + 1 < arc.size(); ++k) {
                V p = arc[k], q = arc[k + 1];
                if (s > 0) sheet(m, p, q, 0, 10.4f, "drum", 0, 1.2f); else sheet(m, q, p, 0, 10.4f, "drum", 0, 1.2f);
                coat(m, V{1.f, .97f, .88f}, Matte, Precast);
                V o = simd_normalize(V{q.x - c.x, 0, q.z - s * 4.2f});
                m.box(q.x + o.x * .25f, -1.f, q.z + o.z * .25f, .5f, 12.6f, .5f);
                V top{-7.f, 13.2f, s * 7.4f}, up{0, 10.6f, 0};
                coat(m, V{.93f, .90f, .80f}, Matte, Render);
                if (s > 0) m.triangle(q + up, p + up, top, P{q.x, q.z}, P{p.x, p.z}, P{top.x, top.z}); else m.triangle(p + up, q + up, top, P{p.x, p.z}, P{q.x, q.z}, P{top.x, top.z});
            }
        }
        // Transept, chancel, chapels.
        Builder t = quarter(m, {6.6f, 0, .4f});
        block(m, 0, 13.2f, -16.8f, 17.6f, 0, 14.2f, "churchStone", 0, 1.2f);
        gable(t, -17.2f, 17.2f, 6.6f, 14.2f, 9.6f, tile, RoofTile, rubble, Ashlar, cream);
        for (int s : {East, West}) {
            window(t, s, 0, 4.6f, 5.2f, 10.4f, 17.25f, cream, pane, true, 4);
            lancets(t, s, 0, 16.6f, 3, .7f, 2.6f, 17.25f, cream, pane);
            for (float e : {-3.6f, 3.6f}) window(t, s, e * 1.25f, 1.2f, 1.2f, 4.4f, 17.25f, cream, pane);
        }
        for (float x : {-17.2f, 17.2f}) for (float z : {-6.6f, 6.6f}) { coat(t, rubble, Matte, Ashlar).box(x, -1, z, 1.6f, 15.6f, 1.6f); pinnacle(t, x, z, 14.4f, 1.2f, 7.6f, cream, Limestone); }
        block(m, 13.2f, 32.8f, -6.4f, 6.4f, 0, 14.2f, "churchStone", 0, 1.2f);
        gable(m, 13.2f, 32.8f, 6.4f, 14.2f, 9.2f, tile, RoofTile, rubble, Ashlar, cream);
        window(m, East, 0, 5.f, 4.4f, 9.4f, 32.82f, cream, pane, true, 3);
        for (float z : {-6.4f, 6.4f}) pinnacle(m, 32.6f, z, 0, 1.5f, 21.f, cream, Limestone);
        for (float s : {-1.f, 1.f}) {
            float o = s < 0 ? 17.f : 13.5f;
            if (s < 0) block(m, 13.2f, 26, -o, -6.4f, 0, 6.2f, "churchStone", 0, 1.2f); else block(m, 13.2f, 26, 6.4f, o, 0, 6.2f, "churchStone", 0, 1.2f);
            coat(m, tile, Matte, RoofTile);
            if (s < 0) m.quad({26, 6.f, -o - .3f}, {13.2f, 6.f, -o - .3f}, {13.2f, 10.f, -6.4f}, {26, 10.f, -6.4f}); else m.quad({13.2f, 6.f, o + .3f}, {26, 6.f, o + .3f}, {26, 10.f, 6.4f}, {13.2f, 10.f, 6.4f});
            coat(m, rubble, Matte, Ashlar); drum(m, 29.6f, s * (o - 1.4f), -1.2f, 8.4f, 3.4f, 3.4f, 8, pi / 8);
            coat(m, tile, Matte, RoofTile); drum(m, 29.6f, s * (o - 1.4f), 8.4f, 13.4f, 3.7f, 0, 8, pi / 8);
        }
    }
    // Wesley Church, 1870: brick, with a broach spire over the corner of Hay and William streets.
    void wesley() {
        auto *b = get(147068709);
        if (!b) return;
        P c{178.6f, -737.6f}, d{.931f, .365f};
        Builder m(out);
        m.along({c.x, b->datum, c.y}, d);
        coat(m, brick, Matte, Brick); square(m, 0, 0, -1.f, 17.5f, 2.9f, 2.8f);
        for (float y : {5.f, 10.6f, 17.2f}) coat(m, stone, Matte, Render).box(0, y, 0, 6.1f, .32f, 6.1f);
        for (int s = 0; s < 4; ++s) { window(m, s, 0, 1.3f, 1.2f, 3.2f, 2.9f, stone, dark); window(m, s, 0, 6.f, 1.1f, 4.0f, 2.88f, stone, dark); lancets(m, s, 0, 11.6f, 2, 1.0f, 5.0f, 2.86f, stone, dark); }
        for (float x : {-1.f, 1.f}) for (float z : {-1.f, 1.f}) { coat(m, brick, Matte, Brick).box(x * 2.75f, -1, z * 2.75f, .9f, 12.f, .9f); pinnacle(m, x * 2.6f, z * 2.6f, 17.4f, .75f, 5.6f, stone, Render); }
        coat(m, V{.90f, .80f, .66f}, Matte, Render); drum(m, 0, 0, 17.5f, 32.5f, 2.95f, .80f, 8, pi / 8);
        for (int s = 0; s < 4; ++s) { window(m, s, 0, 19.4f, .8f, 2.8f, 2.75f, stone, dark); }
        coat(m, slate * .8f, Matte, RoofTile); drum(m, 0, 0, 32.5f, 40.6f, .84f, 0, 8, pi / 8);
        m.paint(dark, Metal).tube({0, 40, 0}, {0, 42.3f, 0}, .05f, .03f, 6);
        // The gabled front to William Street.
        P f = P{164.6f, -751.3f} + d * 20.1f;
        Builder e(out);
        e.along({f.x, b->datum, f.y}, d);
        lancets(e, East, -.5f, 4.4f, 3, 1.25f, 8.8f, .32f, stone, V{.16f, .14f, .18f});
        rose(e, East, -.5f, 15.2f, .75f, .32f, stone, dark);
        for (float z : {-6.2f, 6.2f}) { window(e, East, -z, .4f, 1.6f, 3.6f, .30f, stone, V{.28f, .07f, .05f}); coat(e, brick, Matte, Brick).box(.1f, -1, z * .62f, .9f, 14.f, .9f); pinnacle(e, .1f, z * .62f, 13.f, .8f, 4.6f, stone, Render); }
    }
    void trinity() {
        auto *b = get(147180920);
        if (!b) return;
        P d{.379f, -.925f}, c = P{288.5f, -565.2f} - d * 12.4f + P{-d.y, d.x} * 6.6f;
        Builder m(out);
        m.along({c.x, b->datum, c.y}, d);
        coat(m, brick, Matte, Brick); square(m, 0, 0, -1, 18.f, 2.1f, 2.0f);
        for (float y : {6.f, 12.f, 17.8f}) coat(m, stone, Matte, Render).box(0, y, 0, 4.5f, .3f, 4.5f);
        for (int s = 0; s < 4; ++s) { window(m, s, 0, 7.f, .9f, 3.8f, 2.08f, stone, dark, false); lancets(m, s, 0, 12.8f, 2, .7f, 4.2f, 2.06f, stone, dark); }
        for (float x : {-1.f, 1.f}) for (float z : {-1.f, 1.f}) pinnacle(m, x * 1.9f, z * 1.9f, 18.f, .55f, 3.4f, stone, Render);
        coat(m, slate, Matte, RoofTile); drum(m, 0, 0, 18.f, 29.f, 2.0f, 0, 8, pi / 8);
    }
    // St George's Cathedral: the crenellated bell tower between the south transept and the chancel.
    void stGeorges() {
        auto *b = get(219386985);
        if (!b) return;
        P d{.933f, .36f};
        Builder m(out);
        m.along({587.1f, b->datum, -476.4f}, d);
        window(m, West, 0, 3.4f, 4.6f, 9.6f, 23.45f, stone, V{.17f, .14f, .20f}, true, 4);
        for (float z : {-5.f, 5.f}) pinnacle(m, -23.2f, z, 0, 1.1f, 17.f, stone, Render);
        m.along(m.world({13.7f, 0, 7.6f}), d);
        coat(m, brick, Matte, Brick); square(m, 0, 0, -1, 22.f, 2.9f, 2.9f);
        for (float y : {7.f, 14.f, 21.6f}) coat(m, stone, Matte, Render).box(0, y, 0, 6.1f, .32f, 6.1f);
        for (int s = 0; s < 4; ++s) { lancets(m, s, 0, 8.2f, 2, .8f, 3.6f, 2.92f, stone, dark); lancets(m, s, 0, 15.f, 2, 1.1f, 5.2f, 2.92f, stone, dark); }
        battlements(m, -2.8f, 2.8f, -2.8f, 2.8f, 22.f, .85f, brick, Brick, stone);
    }
    // The General Post Office and the old Commonwealth Bank: paired giant columns over Forrest Place.
    void postOffice() {
        const V sand{.93f, .87f, .74f};
        for (int64_t id : {int64_t(148801420), int64_t(47027342)}) {
            auto *b = get(id);
            if (!b) continue;
            // The longest wall that looks east over the square.
            const auto &r = b->rings[0];
            P a{0, 0}, z{0, 0}, mid = middle(*b), east{.932f, .362f};
            float best = 0;
            for (size_t i = 0; i < r.size(); ++i) {
                P p = r[i], q = r[(i + 1) % r.size()], n = simd_normalize(P{(q - p).y, -(q - p).x});
                if (simd_dot(n, (p + q) / 2 - mid) < 0) n = -n;
                float l = simd_distance(p, q);
                if (simd_dot(n, east) > .8f && l > best) { best = l; a = p; z = q; }
            }
            if (best < 8) continue;
            P along = simd_normalize(z - a), n = simd_normalize(P{along.y, -along.x});
            if (simd_dot(n, east) < 0) { n = -n; std::swap(a, z); along = -along; }
            Builder m(out);
            P c = (a + z) / 2;
            m.along({c.x, b->datum, c.y}, along);
            float f = simd_dot(P{m.ez.x, m.ez.z}, n) > 0 ? 1.f : -1.f, h = b->h, y0 = 8.6f, y1 = h * .72f;
            int k = std::max(3, int(best / 5.6f));
            coat(m, sand, Matte, Render).box(0, y0 - .7f, f * .5f, best * .98f, .7f, 1.6f);
            for (int i = 0; i <= k; ++i) for (float e : {-.72f, .72f}) column(m, best * .86f * (float(i) / k - .5f) + e, f * .72f, y0, y1, .5f, sand);
            coat(m, sand, Matte, Render).box(0, y1, f * .55f, best * .98f, 1.6f, 1.8f);
            m.box(0, y1 + 1.6f, f * .85f, best, .5f, 2.6f);
            for (float x = -best / 2 + .4f; x < best / 2; x += .9f) m.box(x, y1 + 1.2f, f * 1.6f, .45f, .4f, .5f);
            m.box(0, h - .9f, f * .35f, best, .9f, 1.3f);
            // Granite facing on the two lowest storeys.
            for (int i = 0; i <= k; ++i) coat(m, V{.86f, .87f, .88f}, Matte, Granite).box(best * .86f * (float(i) / k - .5f), -1, f * .2f, 2.5f, y0 + .3f, .7f);
            if (id == 148801420) { V p = m.world({0, y1 + .5f, f * 1.47f}), rt = f > 0 ? m.ex : -m.ex; font.write(small, "GENERAL POST OFFICE", p, rt, {0, 1, 0}, .8f, {.32f, .28f, .20f}, 0, .5f, 22.f); flag(m, {0, h, 0}, 8.f); }
        }
    }
    // His Majesty's Theatre, 1904, on the corner of Hay and King streets.
    void hisMajestys() {
        auto *b = get(147743499);
        if (!b) return;
        const P corner{-30.6f, -788.3f}, hay = simd_normalize(P{-70.3f, -802.9f} - corner), king = simd_normalize(P{-49.f, -738.5f} - corner);
        float g = b->datum, h = b->h;
        const V cream{.93f, .91f, .85f};
        auto front = [&](P from, P to, bool grand) {
            P d = simd_normalize(to - from), c = (from + to) / 2, outward{d.y, -d.x};
            if (simd_dot(outward, c - middle(*b)) < 0) outward = -outward;
            float l = simd_distance(from, to);
            Builder m(out), w(small);
            m.along({c.x, g, c.y}, d);
            w.along({c.x, g, c.y}, d);
            float f = simd_dot(P{m.ez.x, m.ez.z}, outward) > 0 ? 1.f : -1.f;
            int k = std::max(3, int(l / 4.6f));
            float bay = l * .97f / k;
            for (int i = 0; i <= k; ++i) {
                float x = bay * (i - k / 2.f);
                coat(m, cream, Matte, Render);
                for (float e : {-.42f, .42f}) m.box(x + e, 5.6f, f * .18f, .52f, h - 8.2f, .5f);
                m.box(x, h - 2.9f, f * .26f, 1.7f, .55f, .7f);
                m.box(x, 0, f * .16f, 1.1f, 5.2f, .5f);
                urn(m, x, f * .1f, h + .9f, .34f, cream);
            }
            for (int i = 0; i < k; ++i) {
                float x = bay * (i + .5f - k / 2.f);
                // Iron balconies below, stone ones above, and a crest over every other bay.
                for (float y : {6.4f, 10.4f, 14.2f}) {
                    bool stoneRail = y > 13;
                    coat(m, cream, Matte, Render).box(x, y - .26f, f * .5f, bay * .58f, .26f, 1.1f);
                    if (stoneRail) m.box(x, y + .72f, f * .98f, bay * .58f, .14f, .16f);
                    w.paint(stoneRail ? cream : V{.26f, .27f, .27f}, Satin);
                    if (!stoneRail) w.box(x, y + .78f, f * 1.f, bay * .58f, .05f, .05f);
                    for (float e = -bay * .27f; e <= bay * .28f; e += stoneRail ? .26f : .15f) w.tube({x + e, y, f * .99f}, {x + e, y + .78f, f * .99f}, stoneRail ? .07f : .014f, stoneRail ? .05f : .014f, stoneRail ? 6 : 4);
                }
                if (i % 2 == 0) {
                    coat(m, cream, Matte, Render);
                    for (int q = 0; q < 8; ++q) {
                        float a = pi * q / 8, e = pi * (q + 1) / 8;
                        V p0{x - cosf(a) * 1.5f, h + .9f + sinf(a) * 1.3f, f * .2f}, p1{x - cosf(e) * 1.5f, h + .9f + sinf(e) * 1.3f, f * .2f}, back{0, 0, -f * .5f};
                        m.quad({p0.x, h + .5f, p0.z}, {p1.x, h + .5f, p1.z}, p1, p0); m.quad({p1.x, h + .5f, p1.z}, {p0.x, h + .5f, p0.z}, p0, p1);
                        m.quad(p0, p1, p1 + back, p0 + back); m.quad(p1, p0, p0 + back, p1 + back);
                    }
                }
            }
            coat(m, cream, Matte, Render);
            for (float y : {5.5f, 9.3f, 13.1f}) m.box(0, y, f * .2f, l, .34f, .7f);
            m.box(0, h - 2.35f, f * .5f, l + .8f, .45f, 1.5f);
            m.box(0, h - 1.9f, f * .3f, l + .4f, .3f, 1.0f);
            m.box(0, h, f * .06f, l, .95f, .42f);
            // The bullnose awning over the footpath.
            const P curve[] = {{0, 5.45f}, {1.5f, 5.4f}, {2.4f, 5.15f}, {3.0f, 4.7f}, {3.2f, 4.1f}};
            for (int q = 0; q < 4; ++q) {
                V a{-l / 2 - .2f, curve[q].y, f * curve[q].x}, e{l / 2 + .2f, curve[q].y, f * curve[q].x}, u{l / 2 + .2f, curve[q + 1].y, f * curve[q + 1].x}, v{-l / 2 - .2f, curve[q + 1].y, f * curve[q + 1].x};
                coat(m, V{.86f, .86f, .83f}, Satin, Corrugated); m.quad(a, e, u, v); m.quad(e, a, v, u);
            }
            m.paint(V{.80f, .79f, .75f}, Satin).box(0, 4.0f, f * 3.2f, l + .5f, .16f, .1f);
            for (int i = 0; i <= k; ++i) m.tube({bay * (i - k / 2.f), 4.2f, f * 3.1f}, {bay * (i - k / 2.f), 5.3f, f * .2f}, .035f, .035f, 5);
            for (int i = 0; i < k; ++i) { V p = m.world({bay * (i + .5f - k / 2.f), 4.3f, f * 1.7f}); lights.push_back(simd_float4{p.x, p.y, p.z, .4f}); }
            if (!grand) return;
            // The pediment and the name.
            float span = 12.5f, y = h + .3f, rise = 3.5f, zf = f * .5f;
            coat(m, cream, Matte, Render);
            m.box(0, y - .3f, zf * .6f, span + .8f, .5f, 1.2f);
            for (float o : {-1.f, 1.f}) {
                m.triangle({-o * span / 2, y, zf}, {o * span / 2, y, zf}, {0, y + rise, zf}, P{0, 0}, P{span, 0}, P{span / 2, rise});
                V p{o * (span / 2 + .4f), y, 0}, t{0, y + rise + .35f, 0}, near{0, 0, zf * 1.5f}, far{0, 0, -zf * 1.5f};
                m.quad(p + near, t + near, t + far, p + far); m.quad(t + near, p + near, p + far, t + far);
                m.tube(p + near, t + near, .16f, .16f, 5);
            }
            V p = m.world({0, h - 1.45f, f * .84f}), rt = f > 0 ? m.ex : -m.ex;
            font.write(small, "HIS MAJESTYS THEATRE", p, rt, {0, 1, 0}, .62f, {.36f, .33f, .26f}, 0, .5f, 12.f);
            urn(m, 0, zf, y + rise + .2f, .5f, cream);
        };
        front(corner + hay * 42.2f, corner, true);
        front(corner, corner + king * 53.f, false);
        // Round oriels either side of the corner, and a dome above it.
        Builder m(out);
        m.along({corner.x, g, corner.y}, hay);
        for (P e : {hay * 2.2f, king * 2.2f}) {
            P w = e; // in world axes; turn into the builder's
            float x = simd_dot(w, P{m.ex.x, m.ex.z}), z = simd_dot(w, P{m.ez.x, m.ez.z});
            coat(m, cream, Matte, Render).lathe(x, z, {P{.2f, 12.2f}, P{.7f, 12.7f}, P{1.35f, 13.8f}, P{1.35f, 14.6f}, P{1.2f, 14.7f}, P{1.2f, 17.2f}, P{1.5f, 17.4f}, P{1.5f, 17.8f}}, 16);
            m.lathe(x, z, {P{1.4f, 17.8f}, P{1.2f, 18.8f}, P{.7f, 19.6f}, P{0, 19.9f}}, 16);
        }
        P t = (hay + king) * 2.6f;
        float x = simd_dot(t, P{m.ex.x, m.ex.z}), z = simd_dot(t, P{m.ez.x, m.ez.z});
        coat(m, cream, Matte, Render).lathe(x, z, {P{2.6f, h}, P{2.6f, h + 1.7f}, P{2.8f, h + 1.8f}, P{2.8f, h + 2.1f}, P{2.45f, h + 2.2f}, P{2.3f, h + 3.1f}, P{1.8f, h + 4.0f}, P{.9f, h + 4.8f}, P{.35f, h + 5.1f}, P{.3f, h + 5.9f}, P{0, h + 6.8f}}, 20);
    }
    // The old Treasury and State Buildings: French roofs in slate with iron-crested pavilions.
    void treasury() {
        auto *b = get(17368390);
        if (!b) return;
        float y = b->datum + b->h;
        const V grey{.80f, .78f, .72f}, blue{1.02f, 1.14f, 1.32f};
        mansard(*b, y, 4.6f, 2.5f, blue, RoofTile, true);
        const auto &r = b->rings[0];
        size_t n = r.size();
        // A deep eaves cornice all the way round.
        for (size_t i = 0; i < n; ++i) {
            P a = r[i], c = r[(i + 1) % n];
            float l = simd_distance(a, c);
            if (l < 1) continue;
            Builder m(out);
            P u = (c - a) / l, k = (a + c) / 2;
            coat(m.along({k.x, y, k.y}, u), grey, Matte, Render).box(0, -.55f, 0, l + 1.2f, .3f, 1.3f);
            m.paint(V{.22f, .19f, .18f}, Satin).box(0, -.25f, 0, l + 1.5f, .28f, 1.6f);
        }
        P mid = middle(*b);
        for (size_t i = 0; i < n; ++i) {
            P a = r[i] - r[(i + n - 1) % n], c = r[(i + 1) % n] - r[i];
            if (simd_length(a) < 9 || simd_length(c) < 9 || fabsf(simd_dot(simd_normalize(a), simd_normalize(c))) > .4f) continue;
            P u = simd_normalize(c), w = -simd_normalize(a), at = r[i] + (u + w) * 4.2f;
            if (simd_dot(u + w, mid - r[i]) < 0 && simd_distance(at, mid) > simd_distance(r[i], mid)) continue;
            Builder m(out);
            m.along({at.x, y, at.y}, u);
            coat(m, blue, Matte, RoofTile); square(m, 0, 0, 0, 7.8f, 4.1f, 1.9f);
            coat(m, grey, Matte, Render).box(0, 7.7f, 0, 4.1f, .3f, 4.1f);
            m.paint(dark, Metal);
            for (float e : {-1.8f, 1.8f}) { m.box(0, 8.f, e, 3.7f, .45f, .05f); m.box(e, 8.f, 0, .05f, .45f, 3.7f); }
            for (float x : {-1.8f, 1.8f}) for (float z : {-1.8f, 1.8f}) m.tube({x, 8.f, z}, {x, 9.2f, z}, .06f, .01f, 5);
            // Tall stone dormers with ball finials on all four sides.
            for (int s = 0; s < 4; ++s) {
                V f = facing(s), p = f * 3.7f;
                bool deep = s % 2 == 0;
                coat(m, grey, Matte, Render).box(p.x, 0, p.z, deep ? 2.5f : 1.6f, 3.9f, deep ? 1.6f : 2.5f);
                for (float e : {-1.f, 1.f}) { V q = p + rightward(s) * (e * 1.15f) + f * .5f; urn(m, q.x, q.z, 3.9f, .2f, V{.25f, .25f, .25f}); }
                V tip = p + V{0, 5.7f, 0} + f * .82f, l = p + rightward(s) * 1.4f + V{0, 3.9f, 0} + f * .82f, q = p - rightward(s) * 1.4f + V{0, 3.9f, 0} + f * .82f;
                coat(m, grey, Matte, Render).triangle(l, q, tip, P{0, 0}, P{1, 0}, P{0, 1}); m.triangle(q, l, tip, P{0, 0}, P{1, 0}, P{0, 1});
                m.quad(l, tip, tip - f * 1.9f, l - f * 1.9f); m.quad(tip, l, l - f * 1.9f, tip - f * 1.9f); m.quad(q, tip, tip - f * 1.9f, q - f * 1.9f); m.quad(tip, q, q - f * 1.9f, tip - f * 1.9f);
                window(m, s, 0, .8f, 1.0f, 2.3f, 4.5f, grey, V{.10f, .12f, .14f}, false);
            }
        }
    }
    // Government House, 1864: brick and stone, with bell-capped turrets on the front to the Terrace.
    void governmentHouse() {
        auto *b = get(68874563);
        if (!b) return;
        P d{.937f, .349f};
        float h = b->h;
        mansard(*b, b->datum + h, 3.4f, 3.f, slate * .9f, RoofTile, false);
        Builder m(out);
        m.along({608.7f, b->datum, -323.7f}, d);
        sheet(m, {19.1f, 0, -20.55f}, {31.1f, 0, -20.55f}, 0, 5.f, "townHall", 4.7f, 1);
        for (P at : {P{32.7f, -19.5f}, P{17.4f, -22.4f}, P{10.f, -22.4f}, P{32.7f, 12.9f}, P{-30.4f, -24.7f}}) {
            Builder t(out);
            t.along(m.world({at.x, 0, at.y}), d);
            block(t, -1.65f, 1.65f, -1.65f, 1.65f, 0, h + 4.6f, "heritageBrick", 0, 1.2f);
            coat(t, stone, Matte, Render);
            for (float y : {4.8f, h - .2f, h + 4.3f}) t.box(0, y, 0, 3.8f, .32f, 3.8f);
            for (int s = 0; s < 4; ++s) for (float e : {-.42f, .42f}) window(t, s, e, h + 1.4f, .5f, 1.6f, 1.68f, stone, dark, false);
            t.paint(V{.31f, .33f, .36f}, Satin);
            float y = h + 4.6f;
            t.lathe(0, 0, {P{2.45f, y}, P{2.3f, y + .4f}, P{1.75f, y + .9f}, P{1.35f, y + 1.7f}, P{.7f, y + 2.4f}, P{.22f, y + 2.9f}, P{.06f, y + 4.1f}, P{0, y + 4.2f}}, 8);
        }
        // The stone porch between two of them.
        coat(m, stone, Matte, Limestone).box(13.7f, -1, -23.6f, 4.4f, 9.4f, 1.6f);
        window(m, North, -13.7f, .1f, 2.3f, 4.4f, 24.45f, white, V{.42f, .28f, .10f});
        window(m, North, -13.7f, 5.4f, 2.0f, 2.3f, 24.45f, white, dark, false, 2);
        flag(m, {2, h + 3.4f, -14}, 9.f);
    }
    // The Supreme Court, 1903: a portico of paired columns under a pediment, on the garden side.
    void supremeCourt() {
        auto *b = get(5646687);
        if (!b) return;
        float h = b->h;
        Builder m(out);
        m.along({460.9f, b->datum, -270.9f}, P{.931f, .366f});
        float z = -27.6f, y = h - 1;
        for (int i = 0; i < 6; ++i) for (float e : {-.55f, .55f}) column(m, 1 - 9 + i * 3.6f + e, z, .6f, h - 2.6f, .36f, white);
        coat(m, white, Matte, Render).box(1, 0, z, 22, .6f, 3.4f);
        m.box(1, h - 2.6f, z, 21.6f, 1.6f, 2.6f);
        m.triangle({12, y, z - 1.4f}, {-10, y, z - 1.4f}, {1, y + 4.2f, z - 1.4f}, P{0, 0}, P{22, 0}, P{11, 4});
        coat(m, white * .9f, Matte, Render);
        for (float s : {-1.f, 1.f}) { V e{1 + s * 11.3f, y, z - 1.7f}, t{1, y + 4.4f, z - 1.7f}, back{0, 0, 7.7f}; m.quad(e, t, t + back, e + back); m.quad(t, e, e + back, t + back); }
    }
    // Perth Concert Hall, 1973: off-form concrete on a podium, under one great overhanging roof.
    void concertHall() {
        auto *b = get(147036007);
        if (!b) return;
        Builder m(out);
        m.along({830.3f, b->datum, -207.9f}, P{.939f, .345f});
        const float X = 31.4f, Z = 25.4f, floor = 1.6f, fascia = 13.8f, inX = X - 6.4f, inZ = Z - 6.4f;
        const V raw{.90f, .85f, .76f};
        coat(m, raw, Matte, Precast).box(0, -1.5f, 0, X * 2 + 2, floor + 1.5f, Z * 2 + 2, "b");
        block(m, -inX, inX, -inZ, inZ, floor, fascia - .9f, "concertHall");
        m.paint(V{.60f, .64f, .62f}, GlassFinish);
        // The underside slopes from the wall to the edge, carried on splayed fins.
        const float lo = fascia - 1.2f, hi = fascia - .1f;
        coat(m, raw * .92f, Matte, Precast);
        m.quad({-inX, lo, -inZ}, {inX, lo, -inZ}, {X, hi, -Z}, {-X, hi, -Z}); m.quad({inX, lo, inZ}, {-inX, lo, inZ}, {-X, hi, Z}, {X, hi, Z});
        m.quad({inX, lo, -inZ}, {inX, lo, inZ}, {X, hi, Z}, {X, hi, -Z}); m.quad({-inX, lo, inZ}, {-inX, lo, -inZ}, {-X, hi, -Z}, {-X, hi, Z});
        coat(m, raw, Matte, Precast);
        for (float s : {-1.f, 1.f}) {
            for (int i = 0; i < 8; ++i) { float x = -inX + 2 * inX * i / 7; m.box(x, floor, s * (inZ + 2.6f), .42f, lo - floor + .5f, .9f); m.box(x, lo - .5f, s * (inZ + 3.f), .42f, .9f, 6.f); }
            for (int i = 0; i < 6; ++i) { float z = -inZ + 2 * inZ * i / 5; m.box(s * (inX + 2.6f), floor, z, .9f, lo - floor + .5f, .42f); m.box(s * (inX + 3.f), lo - .5f, z, 6.f, .9f, .42f); }
            m.box(0, fascia - .2f, s * (Z - .2f), X * 2 + .8f, 2.5f, .4f); m.box(s * (X - .2f), fascia - .2f, 0, .4f, 2.5f, Z * 2 + .8f);
        }
        const float y = fascia + 1.6f, t = y + 2.4f, x0 = X - 11, z0 = Z - 9;
        coat(m, V{.66f, .68f, .46f}, Satin, Corrugated);
        m.quad({-X, y, Z}, {X, y, Z}, {x0, t, z0}, {-x0, t, z0}); m.quad({X, y, -Z}, {-X, y, -Z}, {-x0, t, -z0}, {x0, t, -z0});
        m.quad({X, y, Z}, {X, y, -Z}, {x0, t, -z0}, {x0, t, z0}); m.quad({-X, y, -Z}, {-X, y, Z}, {-x0, t, z0}, {-x0, t, -z0});
        m.quad({-x0, t, z0}, {x0, t, z0}, {x0, t, -z0}, {-x0, t, -z0});
        const V cloth[] = {{.08f, .14f, .42f}, {.75f, .10f, .08f}, {.95f, .80f, .10f}, {.10f, .35f, .16f}, {.85f, .85f, .83f}, {.05f, .05f, .05f}, {.10f, .30f, .62f}};
        for (int i = 0; i < 7; ++i) flag(m, {-18.f + i * 6.f, 0, -Z - 6.f}, 9.5f, cloth[i]);
        for (float s : {-1.f, 1.f}) for (float x = -21; x <= 21; x += 7) { V q = m.world({x, floor + 5.f, s * (inZ + 1.6f)}); lights.push_back(simd_float4{q.x, q.y, q.z, .45f}); }
    }
    // WA Museum Boola Bardip: the 1899 Jubilee Building and 1913 Hackett Hall held between new glass and
    // ribbed metal boxes, with a red-gold soffit over the City Room.
    void museum() {
        auto *b = get(14256203);
        if (!b) return;
        Builder m(out);
        m.along({641.9f, b->datum, -1162.f}, P{.875f, .483f});
        const V tile{.80f, .82f, .90f}, dress{.90f, .84f, .70f}, rib{.84f, .85f, .86f}, soffit{.66f, .24f, .13f};
        const float eaves = 13.4f;
        auto wing = [&](Builder g, float x0, float x1, float half) { // gabled at both ends
            block(g, x0, x1, -half, half, 0, eaves, "museumOld", 5.5f, 1.5f);
            gable(g, x0, x1, half, eaves, half * .95f, tile, RoofTile, brick, Brick, dress);
            for (int s : {West, East}) { float o = s == West ? -x0 : x1; window(g, s, 0, 6.6f, 4.4f, 7.6f, o + .01f, dress, V{.16f, .17f, .19f}, false, 3); lancets(g, s, 0, eaves + 1.2f, 3, .7f, 2.4f, o + .01f, dress, dark); }
            for (float x : {x0, x1}) for (float z : {-half, half}) { coat(g, brick, Matte, Brick).box(x, -1, z, 1.3f, eaves + 2.2f, 1.3f); pinnacle(g, x, z, eaves + 1.2f, 1.1f, 4.4f, dress, Limestone); }
        };
        wing(quarter(m, {48.6f, 0, 0}), -43.4f, 12.f, 8.4f);  // along Beaufort Street
        { Builder s(out); s.along(m.world({27.f, 0, 22.4f}), P{.875f, .483f}); wing(s, -16.f, 12.f, 8.6f); } // along James Street
        // The round reading room and its arcade in the corner between them.
        const P c{46.4f, 19.6f};
        auto ring = [&](float r, float y0, float y1, const char *style, float groundH, float below) {
            for (int k = 0; k < 24; ++k) {
                float a = 2 * pi * k / 24, e = 2 * pi * (k + 1) / 24;
                sheet(m, {c.x + r * cosf(a), 0, c.y + r * sinf(a)}, {c.x + r * cosf(e), 0, c.y + r * sinf(e)}, y0, y1, style, groundH, below);
            }
        };
        ring(12.4f, 0, 7.4f, "museumOld", 7.2f, 1.5f);
        ring(9.6f, 9.0f, 14.2f, "museumOld", 0, 0);
        coat(m, tile, Matte, RoofTile); drum(m, c.x, c.y, 7.4f, 9.4f, 12.9f, 9.6f, 24); drum(m, c.x, c.y, 14.6f, 19.6f, 10.3f, .3f, 24);
        coat(m, dress, Matte, Render); drum(m, c.x, c.y, 7.0f, 7.5f, 12.7f, 12.9f, 24); drum(m, c.x, c.y, 13.9f, 14.6f, 9.8f, 10.3f, 24);
        // Hackett Hall.
        block(m, -56.8f, -10.f, 22.6f, 40.6f, 0, 12.6f, "museumOld", 5.5f, 1.5f);
        hip(m, -57.4f, -9.4f, 22.f, 41.2f, 12.6f, 5.4f, tile, RoofTile);
        // New building: glass below, ribbed boxes above.
        block(m, -57.2f, 38.f, -44.2f, -17.6f, 0, 19.f, "museumGlass", 6, 1.5f);
        deck(m, -57.2f, 38.f, -44.2f, -17.6f, 19.f, V{.8f, .8f, .8f});
        block(m, -57.2f, -8.f, -17.6f, 21.f, 0, 17.f, "museumGlass", 6, 1.5f);
        deck(m, -57.2f, -8.f, -17.6f, 21.f, 17.f, V{.8f, .8f, .8f});
        auto box = [&](float x0, float x1, float z0, float z1, float y0, float y1) {
            coat(m, rib, Satin, Corrugated).box((x0 + x1) / 2, y0, (z0 + z1) / 2, x1 - x0, y1 - y0, z1 - z0, "b");
            m.paint(soffit, Satin).quad({x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1});
            m.paint(V{.90f, .905f, .91f}, Satin);
            for (float x = x0; x <= x1; x += .85f) for (float z : {z0 - .16f, z1 + .16f}) m.box(x, y0 - .1f, z, .13f, y1 - y0 + .2f, .32f, "b");
            for (float z = z0; z <= z1; z += .85f) for (float x : {x0 - .16f, x1 + .16f}) m.box(x, y0 - .1f, z, .32f, y1 - y0 + .2f, .13f, "b");
        };
        box(-60.f, 40.f, -46.f, -13.f, 19.4f, 30.f);
        box(-61.f, 9.f, -13.f, 28.f, 17.4f, 25.4f);
        for (int k = 0; k < 6; ++k) { V q = m.world({-4.f + k * 7.f, 6.f, -12.f}); lights.push_back(simd_float4{q.x, q.y, q.z, .5f}); }
    }
    // The Barracks Arch, 1866: what is left of the Pensioner Barracks, in dark patterned brick.
    void barracksArch() {
        auto *b = get(48446878);
        if (!b) return;
        const auto &r = b->rings[0];
        P c = middle(*b), d{1, 0};
        float most = 0;
        for (size_t i = 0; i < r.size(); ++i) { P e = r[(i + 1) % r.size()] - r[i]; if (simd_length(e) > most) { most = simd_length(e); d = e / most; } }
        Builder m(out);
        m.along({c.x, b->datum - .1f, c.y}, d);
        const V clay{.86f, .83f, .80f}, sand{.80f, .66f, .48f};
        const float w = 6.7f, z = 2.4f, top = 17.4f, gate = 2.f, in = 1.55f;
        for (float s : {-1.f, 1.f}) {
            coat(m, clay, Matte, Brick).box(s * (w + gate) / 2, -1, 0, w - gate, top + 1, z * 2);
            m.box(s * (w + gate) / 2, -1, 0, w - gate + .3f, 2.4f, z * 2 + .3f);
            // Pale brick bands and corner blocks.
            for (float y : {5.9f, 10.3f, 14.f, 16.9f}) coat(m, sand, Matte, Brick).box(s * (w + gate) / 2, y, 0, w - gate + .1f, .16f, z * 2 + .1f);
            for (float y = 1.8f; y < 16.6f; y += .96f) for (float e : {gate + .28f, w - .28f}) m.box(s * e, y, 0, .62f, .2f, z * 2 + .06f);
        }
        coat(m, clay, Matte, Brick).box(0, 5.6f, 0, gate * 2 + .1f, top - 6.6f, in * 2);
        // The gateway and the tall blind arch over it.
        for (float s : {-1.f, 1.f}) for (int k = 0; k < 6; ++k) {
            float x0 = gate * k / 6, x1 = gate * (k + 1) / 6, y0 = 5.3f - 1.25f * powf(x0 / gate, 2.f), y1 = 5.3f - 1.25f * powf(x1 / gate, 2.f);
            float u0 = 15.7f - 2.3f * powf(x0 / gate, 1.6f), u1 = 15.7f - 2.3f * powf(x1 / gate, 1.6f);
            for (float f : {-1.f, 1.f}) {
                auto patch = [&](float a0, float a1, float t, float q, V colour) {
                    V a{s * x0, a0, f * q}, e{s * x1, a1, f * q}, u{s * x1, t, f * q}, v{s * x0, t, f * q};
                    coat(m, colour, Matte, Brick); m.quad(a, e, u, v); m.quad(e, a, v, u);
                };
                patch(y0, y1, 5.75f, z - .35f, clay);
                patch(u0, u1, top, z - .1f, clay);
                coat(m, sand, Matte, Brick);
                m.tube({s * x0, u0, f * (z - .08f)}, {s * x1, u1, f * (z - .08f)}, .13f, .13f, 5);
                m.tube({s * x0, y0, f * (z - .33f)}, {s * x1, y1, f * (z - .33f)}, .13f, .13f, 5);
                V a{s * x0, u0, f * (z - .1f)}, e{s * x1, u1, f * (z - .1f)}, back{0, 0, -f * .9f};
                coat(m, clay, Matte, Brick); m.quad(a, e, e + back, a + back); m.quad(e, a, a + back, e + back);
            }
            V a{s * x0, y0, -z + .35f}, e{s * x1, y1, -z + .35f}, back{0, 0, z * 2 - .7f};
            m.quad(a, e, e + back, a + back); m.quad(e, a, a + back, e + back);
        }
        for (int side : {North, South}) {
            for (float s : {-1.f, 1.f}) for (float y : {2.2f, 6.8f, 11.1f}) window(m, side, s * 4.35f, y, 1.2f, y < 3 ? 1.6f : 2.3f, z, sand, V{.17f, .10f, .09f}, false, 1);
            for (float y : {6.8f, 10.7f}) window(m, side, 0, y, 1.25f, 2.4f, in, sand, V{.17f, .13f, .13f}, true, 1);
            float f = side == South ? 1.f : -1.f;
            for (float s : {-1.f, 1.f}) { m.paint(V{.86f, .74f, .56f}, Matte).box(s * 4.35f, 14.4f, f * (z + .03f), .2f, 2.1f, .06f); m.box(s * 4.35f, 15.6f, f * (z + .03f), .9f, .2f, .06f); }
        }
        for (int side : {West, East}) for (float y : {2.2f, 6.8f, 11.1f}) window(m, side, 0, y, .7f, 1.9f, w, sand, V{.17f, .10f, .09f}, false);
        for (float s : {-1.f, 1.f}) { float a = s * gate, e = s * w; battlements(m, std::min(a, e), std::max(a, e), -z + .1f, z - .1f, top, .78f, clay, Brick, V{.86f, .84f, .78f}); }
        battlements(m, -gate, gate, -z + .3f, z - .3f, top - .7f, .7f, clay, Brick, V{.86f, .84f, .78f});
        flag(m, {-4, top, 0}, 7.f); flag(m, {4, top, 0}, 7.f);
    }
    // London Court, 1937: a mock-Tudor front with a clock at each end of the arcade.
    void londonCourt() {
        auto front = [&](P at, P outward, float w) {
            P d{-outward.y, outward.x};
            float g = ground.surface(at.x + outward.x * 2, at.y + outward.y * 2);
            Builder m(out);
            m.along({at.x, g - .05f, at.y}, d);
            float f = simd_dot(P{m.ez.x, m.ez.z}, outward) > 0 ? 1.f : -1.f;
            const int side = f > 0 ? South : North;
            const V cream{.93f, .87f, .72f}, oak{.17f, .12f, .09f}, carved{.90f, .84f, .66f};
            const float gate = 1.75f;
            auto slab = [&](float x, float y, float ww, float hh, float proud, V c, int layer) { coat(m, c, Matte, layer).box(x, y, f * (proud / 2 - .15f), ww, hh, proud + .3f); };
            for (float s : {-1.f, 1.f}) { slab(s * (w / 2 + gate) / 2, 0, w / 2 - gate, 5.6f, .5f, V{.86f, .78f, .76f}, Brick); slab(s * (gate + .28f), 0, .56f, 5.f, .75f, carved, Limestone); }
            slab(0, 4.5f, gate * 2 + .6f, 1.1f, .75f, carved, Limestone);
            for (float s : {-1.f, 1.f}) for (int k = 0; k < 6; ++k) { // the depressed arch
                float x0 = gate * k / 6, x1 = gate * (k + 1) / 6, y0 = 4.5f - 1.25f * powf(x0 / gate, 2.f), y1 = 4.5f - 1.25f * powf(x1 / gate, 2.f), q = f * .72f;
                coat(m, carved, Matte, Limestone);
                m.quad({s * x0, y0, q}, {s * x1, y1, q}, {s * x1, 4.6f, q}, {s * x0, 4.6f, q}); m.quad({s * x1, y1, q}, {s * x0, y0, q}, {s * x0, 4.6f, q}, {s * x1, 4.6f, q});
                m.quad({s * x0, y0, q}, {s * x1, y1, q}, {s * x1, y1, 0}, {s * x0, y0, 0}); m.quad({s * x1, y1, q}, {s * x0, y0, q}, {s * x0, y0, 0}, {s * x1, y1, 0});
            }
            for (float s : {-1.f, 1.f}) { m.paint(V{.9f, .9f, .88f}, Matte).box(s * 1.35f, 4.75f, f * .77f, .42f, .5f, .06f); m.paint(V{.72f, .08f, .07f}, Matte).box(s * 1.35f, 4.75f, f * .80f, .1f, .5f, .04f); m.box(s * 1.35f, 4.96f, f * .80f, .42f, .1f, .04f); }
            slab(0, 5.6f, w, 6.2f, .55f, cream, Render);
            // Timber frame: posts, rails and braces.
            const float face = f * .60f;
            coat(m, oak, Satin, Timber);
            for (int i = 0; i <= 8; ++i) m.box(w * .97f * (i / 8.f - .5f), 5.6f, face, .20f, 6.2f, .16f);
            for (float y : {5.6f, 7.4f, 8.7f, 11.6f}) m.box(0, y, face, w, .22f, .20f);
            for (float s : {-1.f, 1.f}) for (float x : {.18f, .31f, .43f}) m.tube({s * w * x, 5.8f, face}, {s * w * (x + .10f), 7.4f, face}, .08f, .08f, 4);
            for (float s : {-1.f, 1.f}) for (float x : {.22f, .37f}) {
                m.paint(V{.24f, .27f, .28f}, GlassFinish).box(s * w * x, 8.9f, face, w * .11f, 2.5f, .10f);
                m.paint(oak, Satin).box(s * w * x, 8.9f, face, .07f, 2.5f, .14f); m.box(s * w * x, 10.4f, face, w * .11f, .07f, .14f);
            }
            // Two gables above, on brackets.
            for (float s : {-1.f, 1.f}) {
                float x = s * w * .25f, h = w * .25f, out_ = f * .95f;
                for (float o : {-1.f, 1.f}) { coat(m, cream, Matte, Render).triangle({x - o * h, 11.8f, out_}, {x + o * h, 11.8f, out_}, {x, 11.8f + h * 1.1f, out_}, P{0, 0}, P{1, 0}, P{0, 1}); }
                coat(m, oak, Satin, Timber).box(x, 11.6f, f * .7f, h * 2.1f, .26f, .7f);
                for (float o : {-1.f, 1.f}) {
                    m.tube({x + o * (h + .25f), 11.65f, out_ * 1.06f}, {x, 12.f + h * 1.1f, out_ * 1.06f}, .15f, .15f, 5);
                    m.tube({x + o * h * .5f, 11.8f, out_ * 1.02f}, {x + o * h * .15f, 11.8f + h * .9f, out_ * 1.02f}, .07f, .07f, 4);
                    coat(m, V{.70f, .82f, .68f}, Matte, RoofTile);
                    V a{x + o * (h + .35f), 11.55f, out_ * 1.15f}, t{x, 12.2f + h * 1.1f, out_ * 1.15f}, back{0, 0, -f * 6.5f};
                    m.quad(a, t, t + back, a + back); m.quad(t, a, a + back, t + back);
                    coat(m, oak, Satin, Timber);
                }
                m.tube({x, 11.8f, out_ * 1.02f}, {x, 11.7f + h * 1.1f, out_ * 1.02f}, .09f, .09f, 4);
            }
            // The clock in its carved bay over the arch.
            coat(m, carved, Matte, Limestone).box(0, 6.1f, f * 1.0f, 2.7f, 3.f, 1.5f);
            m.box(0, 9.1f, f * 1.0f, 3.1f, .4f, 1.9f);
            drum(m, 0, f * .9f, 5.2f, 6.1f, .3f, 1.6f, 8, pi / 8);
            coat(m, slate, Matte, RoofTile); drum(m, 0, f * .9f, 9.5f, 10.4f, 1.8f, .5f, 8, pi / 8);
            clock(m, side, 0, 7.6f, 1.05f, 1.76f, V{.62f, .50f, .24f}, V{.93f, .93f, .90f}, dark);
            V right = f > 0 ? m.ex : -m.ex, p = m.world({0, 4.9f, f * .93f});
            font.write(small, "LONDON COURT", p, right, {0, 1, 0}, .30f, {.12f, .07f, .03f}, 0, .5f, 2.3f);
            lights.push_back(simd_float4{at.x + outward.x * 1.5f, g + 3.1f, at.y + outward.y * 1.5f, .45f});
        };
        front(P{351.f, -522.6f}, simd_normalize(P{-.37f, .93f}), 10.4f);
        front(P{394.f, -628.4f}, simd_normalize(P{.36f, -.93f}), 12.8f);
        // The Hay Street end passes under a building.
        if (auto *b = get(147109111)) {
            const auto &r = b->rings[0];
            Builder m(out);
            m.paint(V{.80f, .75f, .62f}, Matte);
            float y = b->datum + b->low;
            for (size_t k = 1; k + 1 < r.size(); ++k) for (int s = 0; s < 2; ++s) {
                P a = r[0], c = r[k + size_t(s)], e = r[k + 1 - size_t(s)];
                m.triangle({a.x, y, a.y}, {c.x, y, c.y}, {e.x, y, e.y}, a, c, e);
            }
        }
    }
    // The Old Mill at Mill Point, 1835: a whitewashed tower with four sails.
    void oldMill() {
        auto *b = get(52054712);
        if (!b) return;
        P c = middle(*b);
        Builder m(out);
        m.along({c.x, b->datum - .1f, c.y}, P{.80f, .60f});
        coat(m, V{.96f, .955f, .94f}, Matte, Render).lathe(0, 0, {P{3.5f, -.4f}, P{3.25f, 2.4f}, P{2.95f, 5.f}, P{2.75f, 7.6f}}, 28);
        coat(m, V{.36f, .27f, .20f}, Matte, Timber).lathe(0, 0, {P{3.05f, 7.5f}, P{2.9f, 8.1f}, P{2.2f, 9.2f}, P{1.1f, 10.1f}, P{.12f, 10.6f}, P{0, 10.65f}}, 28);
        for (int s : {North, East, West}) window(m, s, 0, 4.4f, .7f, 1.1f, 2.98f, white, dark, false);
        coat(m, V{.24f, .16f, .11f}, Satin, Timber).box(0, .1f, 3.42f, 1.1f, 2.1f, .1f);
        // Sails turn on a windshaft that points up a little.
        coat(m, V{.40f, .31f, .23f}, Matte, Timber).tube({2.2f, 8.4f, 0}, {4.6f, 8.9f, 0}, .22f, .18f, 8, true);
        for (int k = 0; k < 4; ++k) {
            float a = pi / 4 + k * pi / 2;
            V hub{4.4f, 8.85f, 0}, d{0, sinf(a), cosf(a)}, w{0, cosf(a), -sinf(a)};
            m.paint(V{.86f, .85f, .81f}, Matte).tube(hub, hub + d * 7.4f, .11f, .06f, 6);
            for (float e : {.12f, .62f, 1.15f}) m.tube(hub + d * 1.5f + w * e, hub + d * 7.2f + w * e, .03f, .03f, 4);
            for (float l = 1.5f; l < 7.3f; l += .42f) m.tube(hub + d * l, hub + d * l + w * 1.15f, .028f, .028f, 4);
        }
    }
    // "Grow Your Own" by James Angus, the green cactus of Forrest Place, as loose glossy limbs.
    void cactus() {
        const P at{432.6f, -902.f};
        Builder m(out);
        m.frame({at.x, ground.surface(at.x, at.y), at.y}, .4f);
        m.paint(V{.20f, .78f, .25f}, Satin);
        auto limb = [&](const std::vector<V> &p, float r0, float r1) {
            for (size_t i = 0; i + 1 < p.size(); ++i) {
                float a = r0 + (r1 - r0) * i / (p.size() - 1), b = r0 + (r1 - r0) * (i + 1) / (p.size() - 1);
                V q = p[i + 1];
                m.tube(p[i], q, a, b, 16);
                m.lathe(q.x, q.z, {P{0, q.y - b}, P{b * .71f, q.y - b * .71f}, P{b, q.y}, P{b * .71f, q.y + b * .71f}, P{0, q.y + b}}, 16);
            }
        };
        limb({V{0, 0, 0}, V{.1f, 1.8f, .1f}, V{-.2f, 3.4f, 0}, V{.2f, 5.f, .2f}, V{0, 6.6f, 0}}, 1.05f, .85f);
        limb({V{.1f, 1.9f, .1f}, V{1.7f, 2.3f, .5f}, V{2.3f, 3.7f, .6f}, V{2.0f, 5.1f, .5f}}, .72f, .62f);
        limb({V{-.2f, 3.4f, 0}, V{-1.7f, 3.6f, -.5f}, V{-2.3f, 4.9f, -.7f}, V{-1.9f, 6.1f, -.6f}}, .66f, .55f);
        limb({V{.2f, 5.f, .2f}, V{.9f, 5.8f, 1.2f}, V{1.1f, 7.f, 1.6f}}, .55f, .45f);
        limb({V{0, .5f, 0}, V{-.9f, .8f, 1.3f}, V{-1.2f, 1.9f, 1.8f}}, .6f, .5f);
    }
    // The surroundings of the State War Memorial, 1929. motor_heritage.hpp has the obelisk, steps and palisade.
    // Local +z runs from the obelisk down the steps and along the axis to the Flame of Remembrance.
    void warMemorial() {
        auto *b = get(cenotaph);
        if (!b) return;
        P c = middle(*b);
        Builder m(out), f(small);
        P step{c.x - sinf(cenotaphTurn) * 7.66f, c.y + cosf(cenotaphTurn) * 7.66f};
        const float g = ground.surface(step.x, step.y) - .02f, terrace = 1.46f;
        m.frame({c.x, g, c.y}, cenotaphTurn);
        f.frame({c.x, g, c.y}, cenotaphTurn);
        const V granite{.86f, .84f, .79f}, iron{.20f, .22f, .22f};
        // The terrace, its parapet, and the gated openings of the crypt below it.
        coat(m, V{.84f, .82f, .77f}, Matte, Slab).quad({-7, terrace + .02f, 4.3f}, {7, terrace + .02f, 4.3f}, {7, terrace + .02f, -7.6f}, {-7, terrace + .02f, -7.6f});
        coat(m, granite, Matte, Ashlar).box(0, terrace, -7.5f, 14.2f, .85f, .42f);
        for (float s : {-1.f, 1.f}) coat(m, granite, Matte, Ashlar).box(s * 6.89f, terrace, -1.7f, .42f, .85f, 11.2f);
        for (float s : {-1.f, 1.f}) coat(m, granite, Matte, Concrete).box(s * 6.89f, terrace + .85f, -1.7f, .5f, .1f, 11.2f);
        coat(m, granite, Matte, Concrete).box(0, terrace + .85f, -7.5f, 14.3f, .1f, .5f);
        auto gate = [&](V at, V along, V face, float wide) {
            const float low = terrace - 3.05f, high = terrace - .95f;
            V a = at - along * (wide / 2) + face * .02f, e = at + along * (wide / 2) + face * .02f;
            m.paint(V{.035f, .04f, .042f}, Matte).quad({a.x, low, a.z}, {e.x, low, e.z}, {e.x, high, e.z}, {a.x, high, a.z});
            for (int i = 0, n = int(wide / .14f); i <= n; ++i) {
                V p = a + (e - a) * (float(i) / n) + face * .03f;
                f.paint(iron, Metal).tube({p.x, low, p.z}, {p.x, high, p.z}, .014f, .014f, 4);
            }
            for (float y : {low + .1f, high - .1f}) m.paint(iron, Metal).tube({a.x + face.x * .03f, y, a.z + face.z * .03f}, {e.x + face.x * .03f, y, e.z + face.z * .03f}, .024f, .024f, 5);
            coat(m, granite, Matte, Concrete);
            V mid = at + face * .03f;
            if (fabsf(face.z) > .5f) m.box(mid.x, high, mid.z, wide + .5f, .24f, .12f);
            else m.box(mid.x, high, mid.z, .12f, .24f, wide + .5f);
        };
        for (auto [x, w] : {std::pair{-5.4f, 1.4f}, {-2.5f, 3.f}, {.7f, 1.6f}, {3.9f, 2.8f}}) gate(V{x, 0, -7.71f}, V{-1, 0, 0}, V{0, 0, -1}, w);
        for (float s : {-1.f, 1.f})
            for (float z : {-5.f, -1.2f, 2.5f}) gate(V{s * 7.1f, 0, z}, V{0, 0, -s}, V{s, 0, 0}, 3);
        // The forecourt narrows to a straight walk and opens again round the pool.
        auto half = [&](float z) {
            float court = z < 13 ? 9.f : 3.2f + 5.8f * (1 - smooth01((z - 13) / 11)), ring = 81 - (z - flameAt) * (z - flameAt);
            return std::max(court, ring > 0 ? sqrtf(ring) : 0.f);
        };
        auto laid = [&](float x, float z) {
            V q = m.world({x, 0, z});
            return V{x, ground.surface(q.x, q.z) - g + (z < 9 ? .02f : z < 62 ? .05f : .11f), z};
        };
        for (float z = 7.4f; z < flameAt + 8.6f; z += .8f)
            for (int i = 0; i < 12; ++i) {
                float a = i / 6.f - 1, e = (i + 1) / 6.f - 1, n = half(z + .8f), w = half(z);
                tread(m, laid(a * n, z + .8f), laid(e * n, z + .8f), laid(e * w, z), laid(a * w, z), 9);
            }
        // The Flame of Remembrance in its pool.
        const float level = laid(0, flameAt).y;
        for (int k = 0; k < 32; ++k) {
            float a = k * pi / 16, e = (k + 1) * pi / 16;
            auto at = [&](float r, float t, float y) { return V{cosf(t) * r, y, flameAt + sinf(t) * r}; };
            coat(m, V{.62f, .60f, .57f}, Satin, Granite);
            m.quad(at(3.5f, e, level - .4f), at(3.5f, a, level - .4f), at(3.5f, a, level + .42f), at(3.5f, e, level + .42f));
            m.quad(at(3.0f, a, level), at(3.0f, e, level), at(3.0f, e, level + .42f), at(3.0f, a, level + .42f));
            m.quad(at(3.5f, e, level + .42f), at(3.5f, a, level + .42f), at(3.0f, a, level + .42f), at(3.0f, e, level + .42f));
            m.paint(V{.10f, .16f, .18f}, GlassFinish).quad(at(3.02f, e, level + .27f), at(3.02f, a, level + .27f), at(.01f, a, level + .27f), at(.01f, e, level + .27f));
            V p = m.world(at(3.25f, a, 0)), q = m.world(at(3.25f, e, 0));
            rails.push_back({P{p.x, p.z}, P{q.x, q.z}, g + level - .3f, g + level + .42f});
        }
        coat(m, V{.70f, .66f, .60f}, Matte, Rock).box(0, level, flameAt, 1.25f, .82f, 1.05f);
        m.paint(V{.36f, .25f, .13f}, Metal).tube({0, level + .80f, flameAt}, {0, level + .96f, flameAt}, .22f, .40f, 16, true);
        for (int k = 0; k < 5; ++k) {
            float a = k * 2.51f, r = .07f + .02f * k;
            m.paint(V{1.f, .42f + .06f * k, .09f}, Lamp).tube({cosf(a) * r, level + .95f, flameAt + sinf(a) * r}, {cosf(a) * r * .3f, level + 1.22f + .06f * (k % 3), flameAt + sinf(a) * r * .3f}, .06f, .006f, 6);
        }
        V glow = m.world({0, level + 1.3f, flameAt});
        lights.push_back(simd_float4{glow.x, glow.y, glow.z, .30f});
    }
    // The DNA Tower, 1966, on the highest ground in Kings Park: two white stairs that wind round each other,
    // 101 steps up to a round lookout at 15 metres. Both can be climbed.
    void dnaTower() {
        auto *b = get(lookout);
        if (!b) return;
        P c = middle(*b);
        const float g = std::max(b->base, ground.surface(c.x, c.y));
        Builder m(out), f(small);
        m.frame({c.x, g, c.y}, .6f);
        f.frame({c.x, g, c.y}, .6f);
        const V steel{.93f, .94f, .93f};
        const float in = .98f, wide = 2.32f, top = 14.2f, rise = top / 101, turn = .1758f; // per step
        const int steps = 101;
        auto at = [](float a, float r, float y) { return V{cosf(a) * r, y, sinf(a) * r}; };
        auto both = [&](V p, V q, V s, V t) { m.quad(p, q, s, t); m.quad(q, p, t, s); };
        for (int k = 0; k < 4; ++k) {
            V p = at(k * pi / 2 + .4f, in + .04f, 0);
            m.paint(steel, Satin).tube(p - V{0, .3f, 0}, p + V{0, top + (k % 2 ? 1.1f : 0), 0}, .11f, .11f, 12, true);
            V q = m.world(p);
            posts.push_back({P{q.x, q.z}, .11f, g - 1, g + top + 1, 0});
        }
        auto railing = [&](V p, V q, int bars) { // from p to q at foot level
            const V up{0, 1.08f, 0};
            m.paint(steel, Satin).tube(p + up, q + up, .024f, .024f, 6);
            m.tube(p + up * .84f, q + up * .84f, .016f, .016f, 5);
            f.paint(steel, Satin);
            for (int i = 0; i < bars; ++i) { V e = p + (q - p) * ((i + .5f) / bars); f.tube(e, e + up * .84f, .008f, .008f, 4); }
            rail(m, p, q);
        };
        for (int helix = 0; helix < 2; ++helix) {
            const int count = helix ? 82 : steps;
            for (int k = 0; k < count; ++k) {
                float a = helix * pi + k * turn, e = a + turn * 1.12f, n = a + turn, y = (k + 1) * rise;
                tread(m, at(a, wide, y), at(a, in, y), at(e, in, y), at(e, wide, y), 8);
                m.paint(steel * .92f, Satin).quad(at(a, in, y - .03f), at(a, wide, y - .03f), at(e, wide, y - .03f), at(e, in, y - .03f));
                m.paint(steel, Satin);
                for (float r : {in, wide}) both(at(a, r, y - .30f), at(n, r, y + rise - .30f), at(n, r, y + rise + .03f), at(a, r, y + .03f));
                railing(at(a, wide, y), at(n, wide, y + rise), 3);
                if (k > 3) railing(at(a, in, y), at(n, in, y + rise), 1);
            }
            if (helix) { // the lower stair ends in a small landing
                float a = pi + count * turn, y = count * rise;
                for (int k = 0; k < 4; ++k) {
                    float p = a + k * .16f, q = p + .16f;
                    tread(m, at(p, wide, y), at(p, in, y), at(q, in, y), at(q, wide, y), 8);
                    m.paint(steel * .92f, Satin).quad(at(p, in, y - .05f), at(p, wide, y - .05f), at(q, wide, y - .05f), at(q, in, y - .05f));
                    railing(at(p, wide, y), at(q, wide, y), 2);
                }
                railing(at(a + .64f, in, y), at(a + .64f, wide, y), 8);
            }
        }
        // The lookout covers the half of the plan that the last turn of the stair does not need.
        const float a = steps * turn, span = 3.5f;
        for (int k = 0; k < 16; ++k) {
            float p = a + span * k / 16, q = a + span * (k + 1) / 16;
            tread(m, at(p, wide + .1f, top), V{0, top, 0}, V{0, top, 0}, at(q, wide + .1f, top), 8);
            V l = at(p, wide + .1f, top), r = at(q, wide + .1f, top), o{0, top, 0}, down{0, -.22f, 0};
            m.kind = Earth; m.param = 8;
            m.triangle(l, o, r, P{0, 0}, P{1, 0}, P{0, 1});
            m.paint(steel * .92f, Satin).triangle(l + down, r + down, o + down, P{0, 0}, P{1, 0}, P{0, 1});
            both(l + down, r + down, r, l);
            railing(l, r, 4);
        }
        railing(at(a + span, wide + .1f, top), V{0, top, 0}, 14);
        railing(V{0, top, 0}, at(a - .02f, in, top), 6);
        // Paving of stones sent by the towns and shires of the state, laid to the fall of the ground.
        auto paved = [&](float a, float r) {
            V p = at(a, r, 0), q = m.world(p);
            return V{p.x, ground.surface(q.x, q.z) - g + .035f, p.z};
        };
        for (int ring = 0; ring < 4; ++ring)
            for (int k = 0; k < 28; ++k) {
                float p = k * 2 * pi / 28, q = (k + 1) * 2 * pi / 28, near = ring * 1.2f + .01f, far = near + 1.2f;
                tread(m, paved(p, far), paved(p, near), paved(q, near), paved(q, far), 7);
            }
        // A low wall of local stone on the lawn side.
        for (float s : {-1.f, 1.f}) {
            coat(m, V{.98f, .95f, .90f}, Matte, Rock).box(s * 2.6f, -.6f, 5.4f, 5.2f, 1.35f, .42f);
            coat(m, V{.98f, .95f, .90f}, Matte, Rock).box(s * 5.2f, -.6f, 2.6f, .42f, 1.35f, 5.2f);
            coat(m, V{.80f, .77f, .70f}, Matte, Concrete).box(s * 2.6f, .75f, 5.4f, 5.4f, .08f, .5f);
            rail(m, {0, 0, 5.4f}, {s * 5.2f, 0, 5.4f}, .8f);
            rail(m, {s * 5.2f, 0, 0}, {s * 5.2f, 0, 5.4f}, .8f);
        }
    }
    // The Federation Walkway in Kings Park: an arched deck through the treetops.
    void walkway() {
        const std::vector<P> path{P{-1446.3f, 461.2f}, P{-1458.9f, 493.f}, P{-1464.6f, 497.6f}, P{-1502.8f, 528.2f}, P{-1512.2f, 553.7f}, P{-1537.1f, 566.7f}, P{-1550.2f, 573.5f}, P{-1569.8f, 561.7f}};
        // A smooth line through the mapped points, level with the higher end and bowed upwards.
        std::vector<V> line;
        float total = 0;
        for (size_t i = 0; i + 1 < path.size(); ++i) total += simd_distance(path[i], path[i + 1]);
        float y0 = ground.surface(path.front().x, path.front().y) + .1f, y1 = ground.surface(path.back().x, path.back().y) + .1f, done = 0;
        auto at = [&](int i) { return path[size_t(std::clamp(i, 0, int(path.size()) - 1))]; };
        for (int i = 0; i + 1 < int(path.size()); ++i) {
            P a = at(i - 1), b = at(i), c = at(i + 1), d = at(i + 2);
            for (int k = 0; k < 10; ++k) {
                float t = k / 10.f;
                P p = (b * 2 + (c - a) * t + (a * 2 - b * 5 + c * 4 - d) * t * t + (b * 3 - a - c * 3 + d) * t * t * t) * .5f;
                float s = (done + simd_distance(b, c) * t) / total;
                line.push_back(V{p.x, std::max(y0 + (y1 - y0) * s + 4.4f * sinf(pi * s), ground.surface(p.x, p.y) + .08f), p.y});
            }
            done += simd_distance(b, c);
        }
        Builder m(out), w(small);
        const V rust{.44f, .25f, .16f}, up{0, 1, 0};
        for (size_t i = 0; i + 1 < line.size(); ++i) {
            V a = line[i], b = line[i + 1], d = simd_normalize(b - a), r = simd_normalize(V{-d.z, 0, d.x}) * 1.25f;
            tread(m, a + r, b + r, b - r, a - r, 8);
            for (float s : {-1.f, 1.f}) rail(m, a + r * s, b + r * s);
            m.paint(rust, Satin); m.quad(a - r - up * .35f, b - r - up * .35f, b + r - up * .35f, a + r - up * .35f);
            for (float s : {-1.f, 1.f}) {
                m.quad(a + r * s - up * .35f, b + r * s - up * .35f, b + r * s, a + r * s); m.quad(b + r * s - up * .35f, a + r * s - up * .35f, a + r * s, b + r * s);
                w.paint(V{.62f, .72f, .72f}, Metal);
                if (i % 2 == 0) w.tube(a + r * s, a + r * s + up * 1.15f, .02f, .02f, 5);
                for (float h : {.28f, .52f, .76f}) w.tube(a + r * s + up * h, b + r * s + up * h, .008f, .008f, 4);
                w.paint(V{.75f, .77f, .78f}, Metal).tube(a + r * s + up * 1.15f, b + r * s + up * 1.15f, .028f, .028f, 5);
            }
            float s = float(i) / line.size();
            if (s > .30f && s < .72f) { // the steel arch springs from under the deck and rises over it
                float u = (s - .30f) / .42f, u2 = (float(i + 1) / line.size() - .30f) / .42f, h0 = -5.5f + 10.5f * sinf(pi * u), h1 = -5.5f + 10.5f * sinf(pi * std::min(1.f, u2));
                for (float e : {-1.f, 1.f}) m.paint(rust, Satin).tube(a + r * (e * 1.12f) + up * h0, b + r * (e * 1.12f) + up * h1, .17f, .17f, 7);
                if (i % 3 == 0) for (float e : {-1.f, 1.f}) m.tube(a + r * (e * 1.12f) + up * h0, a + r * e, .04f, .04f, 5);
            }
        }
    }
};
} // namespace street
