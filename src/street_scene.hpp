#pragma once
#include "street_buildings.hpp"
#include "street_landmarks.hpp"
#include "street_furniture.hpp"
#include "street_sky.hpp"
#include "street_tunnel.hpp"

namespace street {
// Four independent fractal fields in one tileable 256 px image: two broad, then the slope of a third.
inline std::vector<uint8_t> noiseImage() {
    constexpr int N = 256;
    Dice dice(7);
    auto field = [&](int first, int octaves, float fall) {
        std::vector<float> f(N * N, 0.f);
        float amp = 1;
        for (int o = 0, n = first; o < octaves; ++o, n *= 2, amp *= fall) {
            std::vector<float> g(size_t(n) * n);
            for (float &q : g) q = dice();
            for (int y = 0; y < N; ++y)
                for (int x = 0; x < N; ++x) {
                    float u = float(x) / N * n, v = float(y) / N * n;
                    int i = int(u), j = int(v);
                    float a = smooth01(u - i), b = smooth01(v - j);
                    auto p = [&](int jj, int ii) { return g[size_t(jj % n) * n + ii % n]; };
                    f[size_t(y) * N + x] += amp * ((p(j, i) * (1 - a) + p(j, i + 1) * a) * (1 - b) + (p(j + 1, i) * (1 - a) + p(j + 1, i + 1) * a) * b);
                }
        }
        auto [lo, hi] = std::minmax_element(f.begin(), f.end());
        float a = *lo, k = 1 / (*hi - *lo);
        for (float &q : f) q = (q - a) * k;
        return f;
    };
    auto a = field(4, 6, .55f), b = field(8, 5, .6f), c = field(12, 4, .62f);
    std::vector<uint8_t> out(N * N * 4);
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            size_t i = size_t(y) * N + x;
            float gx = c[size_t(y) * N + (x + 1) % N] - c[size_t(y) * N + (x + N - 1) % N];
            float gy = c[size_t((y + 1) % N) * N + x] - c[size_t((y + N - 1) % N) * N + x];
            const float v[] = {a[i], b[i], gx * 3 + .5f, gy * 3 + .5f};
            for (int k = 0; k < 4; ++k) out[i * 4 + k] = uint8_t(std::clamp(v[k], 0.f, 1.f) * 255 + .5f);
        }
    return out;
}

// Everything that stands still in the street-level region, and where it replaces the baked scene.
struct Scene {
    Pack groundPack{"streets/ground.gz"}, buildingPack{"streets/buildings.gz"}, opennessPack{"streets/openness.gz"}, networkPack{"streets/network.gz"}, tunnelPack{"streets/tunnel.gz"};
    Ground ground{groundPack};
    Network network{networkPack, ground};
    Signals signals{network, networkPack};
    Tunnel tunnel{tunnelPack};
    Floor floor;
    Obstacles obstacles;
    std::vector<simd_float3> clearings; // lawns that no tree stands on: x, z, radius
    std::vector<Shop> shops;
    std::vector<Building> buildings = loadBuildings(buildingPack, shops);
    Font font;
    std::vector<uint8_t> taken; // 1 m cells: 1 a building drawn here, 2 one that keeps its own model
    Ways ways{network, ground}; // only while the scene is put together
    std::vector<simd_float4> lights;

    static constexpr int strip = 128; // cover bit: the hand-made foreshore

    Scene() {
        int w = ground.coverWidth, h = ground.coverHeight;
        taken.assign(size_t(w) * h, 0);
        for (int pass = 0; pass < 2; ++pass)
            for (auto &b : buildings)
                if (b.kept == bool(pass)) fill(b, pass ? 2 : 1);
        auto open = groundPack.get<float>("clearing");
        for (size_t i = 0; i < open.rows; ++i) clearings.push_back(V{open[i][0], open[i][1], open[i][2]});
        for (auto &b : buildings) Landmarks::lawns(b, clearings);
    }
    bool corridor(float x, float z) const { return ground.coverAt(x, z) & strip; }
    int cell(float x, float z) const {
        int i = int(floorf(x - ground.x0)), j = int(floorf(z - ground.z0));
        return i < 0 || j < 0 || i >= ground.coverWidth || j >= ground.coverHeight ? 0 : taken[size_t(j) * ground.coverWidth + i];
    }
    // True for a triangle of the baked mesh that this layer draws better.
    bool replaces(const Vert *t) const {
        float x = (t[0].x + t[1].x + t[2].x) / 3, z = (t[0].z + t[1].z + t[2].z) / 3;
        if (!ground.inside(x, z)) return false;
        int kind = int(t[0].kind + .5f);
        if (kind == 12) return true; // lane lines on its bridges
        if (kind == 0 || kind == 9) {
            // Parapets and rails of its bridges that stand in a lane.
            const float top = std::max({t[0].y, t[1].y, t[2].y});
            if (top > ground.surface(x, z) + .4f && ways.beside(P{x, z}, top - 1.6f, top - .05f, 1.35f) < 1.35f) return true;
        }
        if (kind == 5) {
            // Terrain goes unless some of it lies under the foreshore strip.
            for (int k = 0; k < 3; ++k) {
                if (!ground.inside(t[k].x, t[k].z, 2)) return false;
                const Vert &a = t[k], &b = t[(k + 1) % 3];
                for (float u = 0; u < 1; u += .125f)
                    if (nearStrip(a.x + (b.x - a.x) * u, a.z + (b.z - a.z) * u)) return false;
            }
            return !nearStrip(x, z);
        }
        if (kind > 4 && kind != 10 && kind != 9) return false;
        if (cell(x, z) == 2) return false;
        auto near = [&](float r, int what) {
            for (float a : {-r, 0.f, r})
                for (float b : {-r, 0.f, r})
                    if (cell(x + a, z + b) == what) return true;
            return false;
        };
        // The baked scene simplified its outlines, so a wall of it can stand a little off the mapped one.
        return near(1, 1) || (kind == 2 && !near(1, 2) && near(3, 1));
    }
    // Remove replaced triangles in place. Returns the number of vertices left. Terrain at the rim of the strip is cut
    // to fit: `more` takes the pieces.
    size_t strip3(Vert *v, size_t count, std::vector<float> &more) {
        size_t out = 0;
        for (size_t i = 0; i + 2 < count; i += 3)
            if (fencing(v + i) ? trim(v + i) : !replaces(v + i)) {
                if (v[i].kind == 5 && hem(v[i], v[i + 1], v[i + 2], more)) continue;
                if (out != i) std::copy_n(v + i, 3, v + out);
                out += 3;
            }
        verge = {};
        return out;
    }
    // Three meshes by how far they stay useful: solid always, marks for a few blocks, fine close up.
    // known: posts placed by the older street layer, and the lamps among them.
    void build(Mesh &solid, Mesh &marks, Mesh &fine, const std::vector<P> &known, const std::vector<P> &lit = {}) {
        auto outside = [&](float x, float z) { return !corridor(x, z); };
        struct Skip {
            const Scene &s;
            bool operator()(float x, float z) const { return s.corridor(x, z) || !s.ground.inside(x, z, 3); }
            // The strip has no bridges of its own.
            bool operator()(float x, float z, float y) const { return (*this)(x, z) && !(s.corridor(x, z) && y > s.ground.surface(x, z) + 2); }
        } skip{*this};
        ground.build(groundPack, solid, outside);
        Furniture extras{ground, network, signals, font, floor, obstacles, ways, {}};
        extras.decks(solid);
        std::vector<simd_float4> cuttings;
        tunnel.build(solid, marks, fine, ground, font, obstacles, cuttings);
        survey(solid.data(), solid.size());
        CityBuilder city(ground, font, solid, fine);
        std::vector<std::vector<const Shop *>> by(buildings.size());
        for (auto &s : shops) by[size_t(s.building)].push_back(&s);
        for (size_t i = 0; i < buildings.size(); ++i) {
            const Building &b = buildings[i];
            if (!b.kept && !b.custom) city.add(b, by[i]);
            if (b.use == Canopy) continue;
            for (auto &r : b.rings)
                for (size_t k = 0; k < r.size(); ++k)
                    obstacles.walls.push_back({r[k], r[(k + 1) % r.size()], b.low > 2.4f ? b.datum + b.low : b.base - 2, b.top});
        }
        Landmarks landmarks(ground, buildings, font, solid, fine);
        obstacles.walls.insert(obstacles.walls.end(), landmarks.rails.begin(), landmarks.rails.end());
        obstacles.posts.insert(obstacles.posts.end(), landmarks.posts.begin(), landmarks.posts.end());
        extras.markings(marks, skip);
        extras.streetLights(marks, lit, skip);
        extras.signalPosts(marks, skip);
        extras.namePlates(fine, skip);
        lights = std::move(city.lights);
        lights.insert(lights.end(), extras.lights.begin(), extras.lights.end());
        lights.insert(lights.end(), landmarks.lights.begin(), landmarks.lights.end());
        lights.insert(lights.end(), cuttings.begin(), cuttings.end());
        for (P p : known) obstacles.posts.push_back({p, .16f, -5, 60, 0});
        obstacles.finish(ground.x0, ground.z0, ground.x1, ground.z1);
    }
    // The strip brings its own streets along, also where a bridge of the baked scene passes over it at their height.
    // Takes them out of a mesh of 16 numbers a vertex. city: the baked scene.
    void clearDecks(const Vert *city, size_t count, std::vector<float> &street) const {
        Floor decks;
        decks.build(city, count, ground.x0, ground.z0, ground.x1, ground.z1, [&](const Vert *t) { return int(t->kind + .5f) == 8 && t->y > ground.surface(t->x, t->z) + 2; });
        size_t out = 0;
        for (size_t i = 0; i + 48 <= street.size(); i += 48) {
            const float *p = &street[i];
            const int kind = int(p[3] + .5f);
            const float x = (p[0] + p[16] + p[32]) / 3, y = (p[1] + p[17] + p[33]) / 3, z = (p[2] + p[18] + p[34]) / 3;
            if ((kind == 17 || kind == 12 || kind == 0) && y > ground.surface(x, z) + 2 && fabsf(p[5]) > .5f && decks.near(x, z, y, .6f).found) continue;
            if (out != i) std::copy_n(p, 48, &street[out]);
            out += 48;
        }
        street.resize(out);
    }
    // Index every surface that can be stood on, including the strip and the bridges of the baked scene.
    void survey(const Vert *v, size_t count) {
        floor.build(v, count, ground.x0, ground.z0, ground.x1, ground.z1, [](const Vert *t) { return Floor::walkable(int(t->kind + .5f)); });
    }

  private:
    // Garden fences of the baked scene, known by their five colours (geo/lots.py). They were laid out from the
    // houses alone, so they run on to the kerb, across paths and through the house next door.
    static constexpr float fencesX = -1500, fencesZ = 700;
    static constexpr int fencesWide = 3800, fencesDeep = 2300;
    std::vector<uint8_t> verge; // metres to the nearest carriageway, times 3, where there are fences
    static bool fencing(const Vert *t) {
        const Vert &v = t[0];
        if (v.kind != 0 || v.x < fencesX || v.z < fencesZ || v.x > fencesX + fencesWide || v.z > fencesZ + fencesDeep) return false;
        // Panels and posts are upright. The posts have small caps.
        bool cap = v.ny > .99f && std::max(fabsf(t[2].x - v.x), fabsf(t[2].z - v.z)) < .4f;
        if (fabsf(v.ny) > .01f && !cap) return false;
        static const V paint[] = {{.62f, .58f, .51f}, {.52f, .52f, .48f}, {.68f, .66f, .63f}, {.48f, .41f, .35f}, {.33f, .38f, .30f}};
        for (V c : paint)
            if (simd_length(V{v.r, v.g, v.b} - c) < .004f) return true;
        return false;
    }
    float kerbside(float x, float z) {
        if (verge.empty()) { // two passes that carry the distance across the map
            verge.assign(size_t(fencesWide) * fencesDeep, 255);
            auto at = [&](int i, int j) -> uint8_t & { return verge[size_t(j) * fencesWide + i]; };
            auto carry = [&](int i, int j, int di, int dj, int step) {
                int a = i + di, b = j + dj;
                if (a >= 0 && b >= 0 && a < fencesWide && b < fencesDeep) at(i, j) = uint8_t(std::min(int(at(i, j)), at(a, b) + step));
            };
            for (int j = 0; j < fencesDeep; ++j)
                for (int i = 0; i < fencesWide; ++i) {
                    if (ground.onRoad(fencesX + i + .5f, fencesZ + j + .5f)) at(i, j) = 0;
                    carry(i, j, -1, 0, 3); carry(i, j, 0, -1, 3); carry(i, j, -1, -1, 4); carry(i, j, 1, -1, 4);
                }
            for (int j = fencesDeep - 1; j >= 0; --j)
                for (int i = fencesWide - 1; i >= 0; --i) { carry(i, j, 1, 0, 3); carry(i, j, 0, 1, 3); carry(i, j, 1, 1, 4); carry(i, j, -1, 1, 4); }
        }
        int i = std::clamp(int(x - fencesX), 0, fencesWide - 1), j = std::clamp(int(z - fencesZ), 0, fencesDeep - 1);
        return verge[size_t(j) * fencesWide + i] / 3.f;
    }
    // Keep the longest stretch of a panel that is clear of streets, paths and houses. Its two triangles share their
    // ends, so they agree. Posts go, since the panels no longer end at them. Returns false when nothing useful is left.
    bool trim(Vert *t) {
        P a{t[0].x, t[0].z}, b = a;
        for (int k = 1; k < 3; ++k)
            if (simd_distance(a, P{t[k].x, t[k].z}) > .01f) { b = P{t[k].x, t[k].z}; break; }
        if (!ground.inside(a.x, a.y, 2) || !ground.inside(b.x, b.y, 2)) return true;
        float length = simd_distance(a, b);
        if (length < .4f || t[0].param > 1) return false;
        P d = (b - a) / length;
        auto clear = [&](P p) {
            if (cell(p.x, p.y) || ground.coverAt(p.x, p.y) & (Ground::OnRoad | Ground::OnPath)) return false;
            float far = kerbside(p.x, p.y);
            if (far > 7) return true;
            // A fence between two front gardens stops at the houses. One along a side street may stand closer.
            P away{kerbside(p.x + 2, p.y) - kerbside(p.x - 2, p.y), kerbside(p.x, p.y + 2) - kerbside(p.x, p.y - 2)};
            bool along = simd_length(away) > .1f && fabsf(simd_dot(simd_normalize(away), d)) < .6f;
            return along && far > 2.6f;
        };
        int n = std::max(2, int(length / .5f)), from = -1, best0 = 0, best1 = -1;
        for (int k = 0; k <= n + 1; ++k) {
            bool ok = k <= n && clear(a + d * (length * k / n));
            if (ok && from < 0) from = k;
            if (!ok && from >= 0) {
                if (k - 1 - from > best1 - best0) { best0 = from; best1 = k - 1; }
                from = -1;
            }
        }
        float u0 = float(best0) / n, u1 = float(best1) / n;
        if (best1 < best0 || (u1 - u0) * length < 2) return false;
        P p = a + (b - a) * u0, q = a + (b - a) * u1;
        float high = 0; // of the panel, from the end that shows both its edges
        for (int k = 0; k < 3; ++k)
            for (int m = 0; m < 3; ++m)
                if (simd_distance(P{t[k].x, t[k].z}, P{t[m].x, t[m].z}) < .01f) high = std::max(high, t[m].y - t[k].y);
        bool first = simd_distance(P{t[1].x, t[1].z}, P{t[2].x, t[2].z}) < .01f;
        for (int k = 0; k < 3; ++k) {
            bool start = simd_distance(P{t[k].x, t[k].z}, a) < .01f;
            bool top = first ? k == 2 : k > 0;
            P w = start ? p : q;
            t[k].x = w.x; t[k].z = w.y;
            t[k].y = ground.paving(w.x, w.y) - .35f + (top ? high - .10f : 0);
        }
        if (first) obstacles.addWall({p, q, ground.paving(p.x, p.y) - 1, ground.paving(p.x, p.y) + high - .45f});
        return true;
    }
    // Cut a triangle of terrain that is partly under the strip down to that part. False if it can stay as it is.
    bool hem(const Vert &a, const Vert &b, const Vert &c, std::vector<float> &more) const {
        for (auto *q : {&a, &b, &c}) if (!ground.inside(q->x, q->z, 2)) return false;
        const float size = std::max({hypotf(a.x - b.x, a.z - b.z), hypotf(b.x - c.x, b.z - c.z), hypotf(c.x - a.x, c.z - a.z)});
        const int n = std::max(1, int(ceilf(size / 1.5f)));
        int in = 0, all = 0;
        for (int i = 0; i <= n; ++i)
            for (int j = 0; i + j <= n; ++j, ++all) {
                const float u = float(i) / n, w = float(j) / n;
                in += corridor(a.x + (b.x - a.x) * u + (c.x - a.x) * w, a.z + (b.z - a.z) * u + (c.z - a.z) * w);
            }
        if (in == all) return false;
        if (!in) return true;
        auto half = [](const Vert &p, const Vert &q) {
            Vert m = p;
            m.x = (p.x + q.x) / 2; m.y = (p.y + q.y) / 2; m.z = (p.z + q.z) / 2;
            m.nx = (p.nx + q.nx) / 2; m.ny = (p.ny + q.ny) / 2; m.nz = (p.nz + q.nz) / 2;
            m.u = (p.u + q.u) / 2; m.v = (p.v + q.v) / 2;
            return m;
        };
        auto keep = [&](Vert p, Vert q, Vert r) {
            for (Vert *k : {&p, &q, &r}) {
                if (!corridor(k->x, k->z)) k->y = std::min(k->y, ground.surface(k->x, k->z) - .05f);
                const float *f = &k->x;
                more.insert(more.end(), f, f + 16);
            }
        };
        if (size < 1.6f) { keep(a, b, c); return true; }
        const Vert p = half(a, b), q = half(b, c), r = half(c, a);
        const Vert *parts[4][3] = {{&a, &p, &r}, {&p, &b, &q}, {&r, &q, &c}, {&p, &q, &r}};
        for (auto &t : parts) if (!hem(*t[0], *t[1], *t[2], more)) keep(*t[0], *t[1], *t[2]);
        return true;
    }
    bool nearStrip(float x, float z) const {
        for (float a : {-3.f, 0.f, 3.f})
            for (float b : {-3.f, 0.f, 3.f})
                if (corridor(x + a, z + b)) return true;
        return false;
    }
    void fill(const Building &b, uint8_t value) {
        float lo = 1e9f, hi = -1e9f;
        for (P p : b.rings[0]) { lo = std::min(lo, p.y); hi = std::max(hi, p.y); }
        int w = ground.coverWidth, h = ground.coverHeight;
        for (int j = std::max(0, int(lo - ground.z0)); j <= std::min(h - 1, int(hi - ground.z0)); ++j) {
            std::vector<float> cut;
            float z = ground.z0 + j + .5f;
            for (auto &r : b.rings)
                for (size_t i = 0, k = r.size() - 1; i < r.size(); k = i++)
                    if ((r[i].y > z) != (r[k].y > z)) cut.push_back(r[i].x + (r[k].x - r[i].x) * (z - r[i].y) / (r[k].y - r[i].y));
            std::sort(cut.begin(), cut.end());
            for (size_t i = 0; i + 1 < cut.size(); i += 2)
                for (int x = std::max(0, int(ceilf(cut[i] - ground.x0 - .5f))); x <= std::min(w - 1, int(floorf(cut[i + 1] - ground.x0 - .5f))); ++x)
                    taken[size_t(j) * w + x] = value;
        }
    }
};

// Light from every lamp in the region as it falls on level ground, for the hours after dark. One value
// directly under a nine-metre street light. Stored as its square root in 8 bits, up to 4.
struct LampMap {
    static constexpr float cell = 1.5f;
    int columns = 0, rows = 0;
    std::vector<uint8_t> bytes;
    LampMap(const Ground &g, const std::vector<simd_float4> &lights, const Floor &floor) {
        columns = int((g.x1 - g.x0) / cell);
        rows = int((g.z1 - g.z0) / cell);
        std::vector<float> sum(size_t(columns) * rows, 0.f);
        for (auto &l : lights) {
            if (!g.inside(l.x, l.z, 1)) continue;
            float h = std::clamp(l.y - floor.height(l.x, l.z, l.y), 1.8f, 14.f), reach = h * 4.2f, k = 125 * l.w * (h < 5 ? .22f : 1);
            int i0 = std::max(0, int((l.x - reach - g.x0) / cell)), i1 = std::min(columns - 1, int((l.x + reach - g.x0) / cell));
            int j0 = std::max(0, int((l.z - reach - g.z0) / cell)), j1 = std::min(rows - 1, int((l.z + reach - g.z0) / cell));
            for (int j = j0; j <= j1; ++j)
                for (int i = i0; i <= i1; ++i) {
                    float dx = g.x0 + (i + .5f) * cell - l.x, dz = g.z0 + (j + .5f) * cell - l.z, r2 = dx * dx + dz * dz;
                    if (r2 > reach * reach) continue;
                    float fade = 1 - r2 / (reach * reach);
                    sum[size_t(j) * columns + i] += k * h / powf(h * h + r2, 1.5f) * fade * fade;
                }
        }
        bytes.resize(sum.size());
        for (size_t i = 0; i < sum.size(); ++i) bytes[i] = uint8_t(std::min(255.f, sqrtf(std::min(4.f, sum[i])) / 2 * 255 + .5f));
    }
};

// Uniforms for one moment of daylight, in the order of the shader's Frame.
struct Daylight {
    simd_float4 live, beam, bounce, glow, azimuth, moon, sh[9];
    V sun;
    std::vector<simd_float4> table;
};
inline Daylight daylight(const Atmosphere &air, double unixSeconds, float cloud) {
    Daylight d{};
    V s = sunDirection(unixSeconds);
    d.table = air.table(s.y);
    V beam = air.beam(s.y);
    float night = smooth01((-s.y + .02f) / .13f);
    V glow = V{.026f, .026f, .033f} * (.075f * night);
    auto a = air.ambient(d.table, s.y, beam, glow);
    // White balance, as in any camera: a white card half turned to the sun comes out neutral in the middle of the day
    // and keeps most of the warmth of a low sun.
    const V luma{.2126f, .7152f, .0722f}, card = a.down * .6f + beam * std::max(.35f, s.y);
    const float settled = .96f * smooth01((s.y - .02f) / .50f);
    V white;
    for (int k = 0; k < 3; ++k) white[k] = powf(simd_dot(card, luma) / std::max(card[k], 1e-6f), settled);
    for (auto &q : d.table) q *= simd_float4{white.x, white.y, white.z, 1};
    for (auto &q : a.sh) q *= white;
    a.down *= white;
    beam *= white;
    for (int k = 0; k < 9; ++k) d.sh[k] = simd_float4{a.sh[k].x, a.sh[k].y, a.sh[k].z, 0};
    // Street canyons are lit by walls and paving that see part of the sun.
    V lit = V{.24f, .215f, .18f} / pi * (a.down * .55f + beam * (std::max(0.f, s.y) * .34f + .06f * (s.y > 0)));
    // Expose for a sunlit pavement by day and for lamplight after dark.
    float key = simd_dot(V{.21f, .72f, .07f}, V{.28f, .26f, .22f} / pi * (a.down + beam * std::max(.10f, s.y)));
    float exposure = .60f / std::max(key, .012f);
    exposure = 1 / (1 / std::min(exposure, 24.f) + .045f);
    float haze = 9e-5f;
    d.sun = s;
    d.live = simd_float4{1, exposure, haze, cloud};
    d.beam = simd_float4{beam.x, beam.y, beam.z, night};
    // Offices empty through the evening.
    float hour = float(fmod(unixSeconds + 8 * 3600, 86400.)) / 3600, late = hour > 12 ? smooth01((hour - 20) / 3.5f) : smooth01((6 - hour) / 1.5f);
    d.bounce = simd_float4{lit.x, lit.y, lit.z, smooth01((.22f - s.y) / .30f) * (1 - .55f * late)};
    d.glow = simd_float4{glow.x, glow.y, glow.z, 0};
    P h = simd_normalize(P{s.x, s.z});
    d.azimuth = simd_float4{h.x, h.y, s.y, 0};
    V m = moonDirection(unixSeconds);
    d.moon = simd_float4{m.x, m.y, m.z, 0};
    return d;
}
} // namespace street
