#pragma once
#include "street_font.hpp"
#include "street_ground.hpp"
#include "street_styles.hpp"

namespace street {
// Buildings from streets/buildings.gz: walls for the facade shader, roofs, and the parts that need
// real geometry close up (awnings, verandas, balconies, cornices, rooftop plant).
struct Building {
    enum Flag { Front = 1, Party = 2, Street = 4, Curved = 8 };
    int64_t id = 0;
    int use, roof, floors, seed, style;
    bool urban, kept, custom, slate; // kept: the baked model stays; custom: street_landmarks.hpp draws it
    float base, high, h, low;
    std::vector<std::vector<P>> rings;
    std::vector<std::vector<uint8_t>> flags;
    struct Wing { float x, z, w, d, a; };
    std::vector<Wing> wings;
    std::vector<uint16_t> roofTriangles;
    std::string name;
    float r[4];
    // Levels shared by every later step.
    float datum, top, groundH, wallTop, parapet = 0, eaves = 0, rise = 0, floorH;
    int levels;
    bool pitched;

    float pitch() const {
        return use == Church ? 1.05f : use == Warehouse ? .16f : use == Shed ? .24f : .42f + r[2] * .09f;
    }
    void settle(int preset) {
        Dice d{uint32_t(id)};
        for (float &q : r) q = d();
        style = preset < styleCount ? preset : pickStyle(use, r[0]);
        const Style &s = styles[style];
        float slope = high - base;
        datum = base + (slope < 1.3f ? slope : slope * .55f);
        top = datum + h;
        bool front = false;
        for (auto &f : flags) for (auto q : f) front |= q & Front;
        groundH = s.ground && h > 5.2f ? std::min(s.groundH, h * .72f) : s.ground && h > 3 ? std::min(s.groundH, h - .6f) : 0;
        if (!front && groundH && h < 9) groundH = std::min(groundH, 3.4f);
        pitched = !wings.empty() && (roof == 1 || roof == 2);
        if (pitched) {
            for (auto &w : wings) rise = std::max(rise, std::min(w.w, w.d) / 2 * pitch());
            eaves = datum + std::max(use == Church ? h * .55f : 2.35f, h - rise * .8f);
            wallTop = eaves;
        } else {
            parapet = use == House || use == Shed || use == Canopy ? .18f : h > 24 ? 1.1f : .7f;
            wallTop = top;
        }
        float usable = wallTop - datum - groundH - s.top - (pitched ? .1f : parapet * .6f);
        levels = std::max(groundH > 0 ? 0 : 1, int(lroundf(usable / s.floor)));
        floorH = levels ? std::max(2.2f, usable / levels) : s.floor;
    }
};

struct Shop { int building, wall; float at; std::string name; int use; };

inline std::vector<Building> loadBuildings(const Pack &p, std::vector<Shop> &shops) {
    auto id = p.get<int64_t>("id");
    auto meta = p.get<uint8_t>("meta"), flag = p.get<uint8_t>("flag");
    auto size = p.get<float>("size"), wing = p.get<float>("wing");
    auto ring = p.get<uint16_t>("ring"), roofs = p.get<uint16_t>("roofs"), roof = p.get<uint16_t>("roof");
    auto point = p.get<int32_t>("point"), shop = p.get<int32_t>("shop");
    std::vector<Building> out(id.rows);
    size_t atRing = 0, atPoint = 0, atWing = 0, atRoof = 0;
    for (size_t i = 0; i < id.rows; ++i) {
        Building &b = out[i];
        const uint8_t *m = meta[i];
        b.id = id.data[i];
        b.use = m[0]; b.roof = m[1]; b.floors = m[4]; b.seed = m[5]; b.urban = m[7] & 1; b.kept = m[7] & 2; b.custom = m[7] & 4; b.slate = m[7] & 8;
        b.base = size[i][0]; b.high = size[i][1]; b.h = size[i][2]; b.low = size[i][3];
        for (int k = 0; k < m[2]; ++k) {
            size_t n = ring.data[atRing++];
            std::vector<P> q(n);
            for (size_t j = 0; j < n; ++j) q[j] = P{point[atPoint + j][0] * .02f, point[atPoint + j][1] * .02f};
            b.rings.push_back(std::move(q));
            b.flags.emplace_back(flag.data + atPoint, flag.data + atPoint + n);
            atPoint += n;
        }
        for (int k = 0; k < m[3]; ++k, ++atWing) {
            const float *w = wing[atWing];
            b.wings.push_back({w[0], w[1], w[2], w[3], w[4]});
        }
        b.roofTriangles.assign(roof[atRoof], roof[atRoof] + 3 * size_t(roofs.data[i]));
        atRoof += roofs.data[i];
        b.name = p.text("name", "nameat", i);
        b.settle(m[6]);
    }
    for (size_t i = 0; i < shop.rows; ++i)
        shops.push_back({shop[i][0], shop[i][1], shop[i][2] * .01f, p.text("shopname", "shopat", i), shop[i][3]});
    return out;
}

class CityBuilder {
    struct Segment { int i; P a, b; float len, at; };
    struct Run { std::vector<Segment> parts; float len = 0; int flags = 0; };
    // Join walls that turn only a little, so windows run evenly round a curved front.
    static std::vector<Run> runs(const std::vector<P> &ring, const std::vector<uint8_t> &flags) {
        size_t n = ring.size();
        std::vector<float> dir(n);
        for (size_t i = 0; i < n; ++i) { P d = ring[(i + 1) % n] - ring[i]; dir[i] = atan2f(d.y, d.x); }
        auto joins = [&](size_t i) {
            size_t p = (i + n - 1) % n;
            return fabsf(remainderf(dir[i] - dir[p], 2 * pi)) < .42f && (flags[i] & 2) == (flags[p] & 2);
        };
        size_t start = 0;
        while (start < n && joins(start)) ++start;
        if (start == n) start = 0;
        std::vector<Run> out;
        for (size_t k = 0; k < n; ++k) {
            size_t i = (start + k) % n;
            P a = ring[i], b = ring[(i + 1) % n];
            float len = simd_distance(a, b);
            if (len < .02f) continue;
            if (out.empty() || (k && !joins(i))) out.emplace_back();
            Run &r = out.back();
            r.parts.push_back({int(i), a, b, len, r.len});
            r.len += len;
            r.flags |= flags[i];
        }
        return out;
    }
    static std::vector<P> inset(const std::vector<P> &ring, float d) {
        size_t n = ring.size();
        std::vector<P> out(n);
        for (size_t i = 0; i < n; ++i) {
            P a = ring[i] - ring[(i + n - 1) % n], b = ring[(i + 1) % n] - ring[i];
            a /= std::max(1e-4f, simd_length(a));
            b /= std::max(1e-4f, simd_length(b));
            P m{-(a.y + b.y), a.x + b.x};
            float l = simd_length(m);
            if (l < .05f) { out[i] = ring[i] + P{-a.y, a.x} * d; continue; }
            m /= l;
            out[i] = ring[i] + m * (d * std::min(3.f, 1 / std::max(.33f, -a.y * m.x + a.x * m.y)));
        }
        return out;
    }
    static V rgb(const float *c, float k = 1) { return V{c[0], c[1], c[2]} * k; }

  public:
    const Ground &ground;
    const Font &font;
    Mesh &walls, &details; // details are only drawn near the viewer
    std::vector<simd_float4> lights;
    CityBuilder(const Ground &g, const Font &f, Mesh &wallMesh, Mesh &detailMesh)
        : ground(g), font(f), walls(wallMesh), details(detailMesh) {}

    static int roofLayer(const Building &b) {
        // Behind their parapets most low buildings in Perth have a nearly flat metal roof.
        if (!b.pitched) return b.h < 9 && (b.use == Shed || b.use == Warehouse || b.r[2] < .62f) ? Corrugated : Roofing;
        if (b.slate) return RoofTile;
        if (b.use == Warehouse || b.use == Shed) return Corrugated;
        return b.r[1] < (b.use == Church ? .6f : .56f) ? RoofTile : Corrugated;
    }
    // Terracotta, brown and charcoal tiles; cream, grey and dark steel sheeting.
    static V roofTint(const Building &b) {
        static const V tiles[] = {{1, 1, 1}, {1, 1, 1}, {1.05f, 1.02f, 1}, {1.05f, 1.02f, 1}, {1.f, 1.02f, 1.06f}, {.72f, .74f, .78f}, {.80f, .94f, .78f}, {.93f, .96f, .93f}};
        static const V steel[] = {{.92f, .91f, .88f}, {.86f, .84f, .76f}, {.62f, .64f, .65f}, {.38f, .40f, .42f}, {.72f, .46f, .36f}, {.78f, .80f, .80f}, {.45f, .53f, .50f}};
        static const V zinc[] = {{.90f, .90f, .89f}, {.80f, .82f, .83f}, {.74f, .75f, .75f}, {.96f, .95f, .92f}, {.84f, .82f, .76f}, {.66f, .68f, .69f}, {.86f, .87f, .87f}};
        int layer = roofLayer(b);
        if (!b.pitched && layer == Corrugated) return zinc[int(b.r[3] * 6.99f)];
        if (b.slate) return V{.86f, .89f, .95f};
        if (layer == RoofTile) return tiles[int(b.r[3] * 7.99f)];
        if (layer == Corrugated) return steel[int(b.r[3] * 6.99f)];
        return V{.86f + b.r[3] * .34f, .86f + b.r[3] * .33f, .85f + b.r[3] * .31f};
    }

    void add(const Building &b, const std::vector<const Shop *> &shops) {
        if (b.use != Canopy) wall(b);
        roof(b);
        if (b.use == Canopy) return;
        const Style &s = styles[b.style];
        for (size_t k = 0; k < b.rings.size(); ++k)
            for (auto &run : runs(b.rings[k], b.flags[k])) {
                if (run.flags & Building::Party) continue;
                bool front = run.flags & Building::Front;
                if (front && s.ground == Shopfront && b.groundH > 2.9f && b.low < 2.4f && run.len > 2.4f) awning(b, run, k == 0 ? shops : std::vector<const Shop *>());
                if ((s.flags & Slabs) && b.levels > 1 && run.len > 5 && (run.flags & (Building::Front | Building::Street) || b.h > 20)) balconies(b, run);
                if (s.top > 0 && run.len > 2 && (front || run.flags & Building::Street)) cornice(b, run);
                if (front && s.ground == Lobby && b.h > 18 && run.len > 12) porch(b, run);
            }
        if (!b.pitched && b.h > 6 && b.use != Shed && b.rings[0].size() >= 4) plant(b);
    }

  private:
    void wall(const Building &b) {
        const Style &s = styles[b.style];
        float y0 = b.low > 0 ? b.datum + b.low : b.base - .7f, y1 = b.wallTop, H = y1 - b.datum;
        int tint = int(b.r[1] * 31.9f);
        for (size_t k = 0; k < b.rings.size(); ++k)
            for (auto &run : runs(b.rings[k], b.flags[k])) {
                float bays = std::max(1.f, roundf(run.len / s.bay)), bay = run.len / bays;
                for (auto &q : run.parts) {
                    P d = (q.b - q.a) / q.len;
                    V n{d.y, 0, -d.x};
                    int f = (b.flags[k][q.i] & 7) | (run.parts.size() > 2 ? Building::Curved : 0);
                    float c = float(b.style + 128 * (b.seed & 127) + 16384 * f + 524288 * tint);
                    auto put = [&](P p, float y, float u) {
                        walls.push_back({p.x, y, p.y, Wall, n.x, n.y, n.z, c, u, y - b.datum, 0, 0, bay + 64 * bays, b.floorH, H, b.groundH});
                    };
                    float u0 = q.at / bay, u1 = (q.at + q.len) / bay;
                    put(q.a, y0, u0); put(q.b, y1, u1); put(q.b, y0, u1);
                    put(q.a, y0, u0); put(q.a, y1, u0); put(q.b, y1, u1);
                }
            }
    }
    void roof(const Building &b) {
        const Style &s = styles[b.style];
        Builder m(walls);
        int layer = roofLayer(b);
        V tint = roofTint(b) * .78f;
        if (b.use == Canopy) return canopy(b);
        if (b.pitched) {
            for (auto &w : b.wings) wing(b, w, tint, layer);
            return;
        }
        float y = b.top - b.parapet * .8f;
        std::vector<P> all;
        for (auto &r : b.rings) all.insert(all.end(), r.begin(), r.end());
        m.paint(tint, Matte, layer);
        for (size_t i = 0; i + 2 < b.roofTriangles.size(); i += 3) {
            P q[3];
            for (int k = 0; k < 3; ++k) q[k] = all[b.roofTriangles[i + k]];
            if ((q[1].x - q[0].x) * (q[2].y - q[0].y) - (q[1].y - q[0].y) * (q[2].x - q[0].x) > 0) std::swap(q[1], q[2]);
            m.triangle({q[0].x, y, q[0].y}, {q[1].x, y, q[1].y}, {q[2].x, y, q[2].y}, q[0], q[1], q[2]);
        }
        m.paint(rgb(s.wallRGB, .77f), Matte, Render);
        for (auto &ring : b.rings) {
            if (ring.size() > 60 && b.h < 6) continue;
            auto in = inset(ring, .28f);
            for (size_t i = 0, n = ring.size(); i < n; ++i) {
                size_t j = (i + 1) % n;
                P a = ring[i], c = ring[j], d = in[j], e = in[i];
                m.quad({a.x, b.top, a.y}, {e.x, b.top, e.y}, {d.x, b.top, d.y}, {c.x, b.top, c.y});
                m.quad({d.x, y, d.y}, {d.x, b.top, d.y}, {e.x, b.top, e.y}, {e.x, y, e.y});
            }
        }
    }
    void wing(const Building &b, const Building::Wing &w, V tint, int layer) {
        float pitch = b.pitch(), over = b.use == Shed ? .15f : b.use == Church ? .25f : .48f;
        float along = w.w, across = w.d, a = w.a;
        if (w.d > w.w) { std::swap(along, across); a += pi / 2; }
        float half = across / 2 + over, L = along / 2 + over, rise = half * pitch, hip = b.roof == 1 ? std::min(half, L) : 0;
        Builder m(walls);
        m.frame({w.x, b.eaves - over * pitch, w.z}, a).paint(tint, layer == Corrugated ? Satin : Matte, layer);
        float r = L - hip, q = hypotf(half, rise);
        V A{-L, 0, half}, B{L, 0, half}, C{L, 0, -half}, D{-L, 0, -half}, R0{-r, rise, 0}, R1{r, rise, 0};
        auto slope = [&](V p0, V p1, V p2, V p3) {
            m.triangle(p0, p1, p2, {0, 0}, {2 * L, 0}, {2 * L - hip, q});
            m.triangle(p0, p2, p3, {0, 0}, {2 * L - hip, q}, {hip, q});
        };
        slope(A, B, R1, R0);
        slope(C, D, R0, R1);
        if (hip > 0) {
            float e = hypotf(hip, rise);
            m.triangle(B, C, R1, {0, 0}, {2 * half, 0}, {half, e});
            m.triangle(D, A, R0, {0, 0}, {2 * half, 0}, {half, e});
        } else {
            const Style &g = styles[b.style];
            m.paint(rgb(g.wallRGB, .78f), Matte, g.wall);
            for (float s : {-1.f, 1.f}) {
                float x = s * along / 2, h = across / 2 * pitch + over * pitch;
                m.triangle({x, over * pitch, s * across / 2}, {x, over * pitch, -s * across / 2}, {x, h, 0}, {0, 0}, {across, 0}, {across / 2, h});
            }
        }
        m.paint({.84f, .83f, .80f}); // fascia and gutter
        constexpr float f = .17f;
        V ring[] = {A, B, C, D};
        for (int k = 0; k < 4; ++k) {
            if (hip <= 0 && k % 2) continue;
            V p = ring[k], t = ring[(k + 1) % 4];
            m.quad({p.x, -f, p.z}, {t.x, -f, t.z}, t, p);
        }
        m.paint({.69f, .67f, .63f}).quad({-L, -f, -half}, {L, -f, -half}, {L, -f, half}, {-L, -f, half});
    }
    void canopy(const Building &b) {
        Builder m(details);
        float y = b.datum + std::max(2.6f, b.h);
        std::vector<P> all;
        for (auto &r : b.rings) all.insert(all.end(), r.begin(), r.end());
        for (int side = 0; side < 2; ++side) {
            m.paint(side ? V{.80f, .80f, .78f} : V{.72f, .73f, .73f}, Satin, side ? int(Bare) : int(Corrugated));
            float h = y - side * .16f;
            for (size_t i = 0; i + 2 < b.roofTriangles.size(); i += 3) {
                P q[3];
                for (int k = 0; k < 3; ++k) q[k] = all[b.roofTriangles[i + k]];
                bool up = (q[1].x - q[0].x) * (q[2].y - q[0].y) - (q[1].y - q[0].y) * (q[2].x - q[0].x) < 0;
                if (up == bool(side)) std::swap(q[1], q[2]);
                m.triangle({q[0].x, h, q[0].y}, {q[1].x, h, q[1].y}, {q[2].x, h, q[2].y}, q[0], q[1], q[2]);
            }
        }
        for (auto &ring : b.rings)
            for (size_t i = 0, n = ring.size(); i < n; ++i) {
                P a = ring[i], c = ring[(i + 1) % n];
                m.paint({.86f, .86f, .84f}, Satin);
                m.quad({c.x, y - .16f, c.y}, {a.x, y - .16f, a.y}, {a.x, y, a.y}, {c.x, y, c.y});
                float len = simd_distance(a, c);
                int posts = n < 40 ? int(len / 6.5f) : 0;
                m.paint({.62f, .63f, .63f}, Satin);
                P mid = b.rings[0][0];
                (void)mid;
                for (int k = 0; k <= posts && len > 2; ++k) {
                    P p = a + (c - a) * ((k + .04f) / (posts + .08f + 1e-3f));
                    float g = ground.surface(p.x, p.y);
                    m.frame({0, 0, 0});
                    if (y - g > 1.8f && y - g < 14 && !ground.onRoad(p.x, p.y)) m.tube({p.x, g, p.y}, {p.x, y - .16f, p.y}, .07f, .07f, 6);
                }
            }
    }
    // Distance the paving runs out in front of a wall before the kerb, up to a limit.
    float room(P p, P n, float most) const {
        for (float d = .4f; d < most; d += .2f)
            if (ground.onRoad(p.x + n.x * (d + .55f), p.y + n.y * (d + .55f))) return d;
        return most;
    }
    void awning(const Building &b, const Run &run, const std::vector<const Shop *> &shops) {
        const Style &s = styles[b.style];
        Dice dice(uint32_t(b.id) + 31u * run.parts[0].i);
        bool old = s.top > 0;
        float choice = dice();
        bool veranda = old && choice < .5f && b.groundH > 3.6f, bare = !old && choice > .86f;
        static const V boards[] = {{.10f, .11f, .12f}, {.16f, .17f, .18f}, {.86f, .85f, .82f}, {.42f, .09f, .07f}, {.07f, .19f, .33f}, {.10f, .27f, .19f}, {.62f, .60f, .55f}, {.78f, .72f, .60f}};
        V board = boards[dice.below(8)];
        float deep = veranda ? 2.9f : dice.range(2.1f, 2.8f), y = b.datum + b.groundH - .78f;
        float footing = 1e9f;
        for (auto &q : run.parts) footing = std::min({footing, ground.surface(q.a.x, q.a.y), ground.surface(q.b.x, q.b.y)});
        y = std::max(y, footing + 2.95f);
        Builder m(details);
        for (auto &q : run.parts) {
            if (q.len < .8f) continue;
            P d = (q.b - q.a) / q.len, n{d.y, -d.x}, mid = (q.a + q.b) / 2;
            float reach = std::min({room(q.a + d * .3f, n, deep), room(mid, n, deep), room(q.b - d * .3f, n, deep)});
            // The building's own flank may close off a narrow lane.
            if (reach < .9f || bare) reach = .22f;
            m.along({q.a.x, 0, q.a.y}, d); // local z points into the building, so the street is -z
            float L = q.len;
            if (veranda && reach > 1.6f) {
                // Bullnose iron on timber posts with a lace valance.
                m.paint({.80f, .80f, .77f}, Satin, Corrugated);
                V p0{0, y + .62f, 0}, p1{L, y + .62f, 0}, p2{L, y + .24f, -reach * .82f}, p3{0, y + .24f, -reach * .82f}, p4{L, y - .02f, -reach}, p5{0, y - .02f, -reach};
                m.quad(p1, p0, p3, p2);
                m.quad(p2, p3, p5, p4);
                m.paint({.88f, .86f, .80f}).quad({0, y + .2f, -reach * .8f}, {0, y + .56f, 0}, {L, y + .56f, 0}, {L, y + .2f, -reach * .8f});
                m.paint(board * .8f + V{.05f, .05f, .05f}, Satin);
                m.box(L / 2, y - .22f, -reach + .05f, L, .2f, .08f);
                int posts = std::max(1, int(roundf(L / 3.4f)));
                for (int k = 0; k <= posts; ++k) {
                    float x = .12f + (L - .24f) * k / posts;
                    P w = q.a + d * x + n * (reach - .06f);
                    m.tube({x, ground.surface(w.x, w.y) - .05f, -reach + .06f}, {x, y - .1f, -reach + .06f}, .065f, .05f, 8);
                }
                continue;
            }
            float thick = reach < .5f ? .5f : .34f;
            m.paint(board, Satin).box(L / 2, y, -reach / 2, L, thick, reach, "sb");
            if (reach > .5f) {
                m.paint({.83f, .83f, .81f}).quad({0, y, 0}, {0, y, -reach}, {L, y, -reach}, {L, y, 0});
                // Downlights set into the soffit.
                int lamps = std::max(1, int(L / 2.6f));
                for (int k = 0; k < lamps; ++k) {
                    float x = L * (k + .5f) / lamps;
                    m.paint({1, .93f, .80f}, Lamp).quad({x - .09f, y - .004f, -reach * .5f + .09f}, {x - .09f, y - .004f, -reach * .5f - .09f}, {x + .09f, y - .004f, -reach * .5f - .09f}, {x + .09f, y - .004f, -reach * .5f + .09f});
                }
                V glow = m.world({L / 2, y - .1f, -reach * .5f});
                lights.push_back(simd_float4{glow.x, glow.y, glow.z, std::min(1.4f, .35f + L * .05f)});
                m.paint({.35f, .36f, .37f}, Metal);
                for (float x = 1.2f; x < L - .6f && L > 3; x += 4.2f) m.tube({x, y + thick, -reach * .82f}, {x, y + thick + 1.35f, 0}, .018f, .018f, 5);
            }
            V right{-d.x, 0, -d.y}, out{n.x, 0, n.y};
            for (auto *shop : shops) {
                if (shop->wall != q.i) continue;
                V p = V{q.a.x, y + thick * .27f, q.a.y} + V{d.x, 0, d.y} * std::clamp(shop->at, 1.f, std::max(1.f, L - 1)) + out * (reach + .012f);
                float light = simd_dot(board, V{.3f, .6f, .1f});
                font.write(details, shop->name, p, right, {0, 1, 0}, thick * .52f, light > .4f ? V{.05f, .05f, .06f} : V{.95f, .94f, .90f}, .35f, .5f, std::min(L - .4f, 7.f));
            }
        }
    }
    void balconies(const Building &b, const Run &run) {
        const Style &s = styles[b.style];
        Dice dice(uint32_t(b.id) + 7);
        float deep = 1.25f + .55f * dice(), kindOf = dice();
        Builder m(details);
        float bays = std::max(1.f, roundf(run.len / s.bay)), bay = run.len / bays;
        for (auto &q : run.parts) {
            if (q.len < 3.2f) continue;
            P d = (q.b - q.a) / q.len, n{d.y, -d.x};
            if (ground.onRoad(q.a.x + n.x * deep, q.a.y + n.y * deep) && b.groundH < 4) continue;
            m.along({q.a.x, 0, q.a.y}, d);
            // Whole-width decks on some towers, paired bays on others.
            struct Span { float a, b; };
            std::vector<Span> spans;
            if (kindOf < .45f) spans.push_back({.3f, q.len - .3f});
            else for (float x = bay * .5f; x + bay * 1.7f < q.len; x += bay * 3) spans.push_back({x, x + bay * 1.8f});
            V deck = rgb(s.wallRGB, .92f);
            for (int f = b.h > 34 ? 1 : 0; f < b.levels; ++f) {
                float y = b.datum + b.groundH + f * b.floorH;
                if (y - b.datum < 2.4f) continue;
                for (auto &p : spans) {
                    float w = p.b - p.a, x = (p.a + p.b) / 2;
                    m.paint(deck, Matte, Render).box(x, y - .12f, -deep / 2, w, .2f, deep, "s");
                    float rail = y + .08f;
                    if (kindOf < .75f) {
                        m.paint({.62f, .74f, .74f}, GlassFinish);
                        m.quad({p.b, rail, -deep + .04f}, {p.a, rail, -deep + .04f}, {p.a, rail + .98f, -deep + .04f}, {p.b, rail + .98f, -deep + .04f});
                        m.quad({p.a, rail, -deep + .04f}, {p.a, rail, 0}, {p.a, rail + .98f, 0}, {p.a, rail + .98f, -deep + .04f});
                        m.quad({p.b, rail, 0}, {p.b, rail, -deep + .04f}, {p.b, rail + .98f, -deep + .04f}, {p.b, rail + .98f, 0});
                        m.paint({.66f, .67f, .67f}, Metal).box(x, rail + .98f, -deep + .04f, w, .05f, .05f, "b");
                    } else {
                        m.paint(deck * .96f, Matte, Render).box(x, rail, -deep + .06f, w, .92f, .12f, "b");
                    }
                }
            }
        }
    }
    void cornice(const Building &b, const Run &run) {
        const Style &s = styles[b.style];
        Builder m(details);
        V trim = rgb(s.wallRGB) * .5f + V{.42f, .41f, .37f};
        for (auto &q : run.parts) {
            if (q.len < 1) continue;
            P d = (q.b - q.a) / q.len;
            m.along({q.a.x, 0, q.a.y}, d).paint(trim, Matte, Render);
            float top = b.top - .55f, L = q.len;
            m.box(L / 2, top, -.17f, L + .3f, .16f, .34f, "s");
            m.box(L / 2, top - .14f, -.10f, L + .18f, .14f, .20f, "s");
            if (b.levels > 0) m.box(L / 2, b.datum + b.groundH - .06f, -.09f, L + .12f, .2f, .18f, "s");
            // Dentils, and a raised pediment over the middle of a longer front.
            if (L < 40)
                for (float x = .25f; x < L; x += .55f) m.box(x, top - .30f, -.08f, .22f, .16f, .16f, "st");
            if (L > 6 && L < 26 && b.r[2] > .35f) {
                float w = std::min(5.f, L * .4f), h = .9f + b.r[3] * .7f;
                m.box(L / 2, b.top - .02f, .08f, w, h, .34f);
                m.box(L / 2, b.top + h - .06f, .02f, w + .3f, .14f, .5f);
                for (float side : {-1.f, 1.f}) m.lathe(L / 2 + side * (w / 2 + .5f), .1f, {P{.16f, b.top}, P{.2f, b.top + .2f}, P{.11f, b.top + .32f}, P{.2f, b.top + .55f}, P{.12f, b.top + .75f}, P{0, b.top + .95f}}, 8);
            }
        }
    }
    void porch(const Building &b, const Run &run) {
        // A steel and glass canopy over the main doors of an office or hotel.
        const Segment *best = &run.parts[0];
        for (auto &q : run.parts) if (q.len > best->len) best = &q;
        if (best->len < 9) return;
        P d = (best->b - best->a) / best->len, n{d.y, -d.x}, mid = (best->a + best->b) / 2;
        float reach = room(mid, n, 3.4f);
        if (reach < 1.4f) return;
        Builder m(details);
        m.along({mid.x, 0, mid.y}, d);
        float w = std::min(12.f, best->len * .45f), y = b.datum + std::min(b.groundH - .7f, 4.3f);
        m.paint({.60f, .61f, .62f}, Metal).box(0, y, -reach / 2, w, .24f, reach, "sb");
        m.paint({.88f, .88f, .86f}).quad({-w / 2, y, 0}, {-w / 2, y, -reach}, {w / 2, y, -reach}, {w / 2, y, 0});
        m.paint({1, .94f, .84f}, Lamp);
        for (int k = 0; k < 4; ++k) {
            float x = w * ((k + .5f) / 4 - .5f);
            m.quad({x - .5f, y - .004f, -reach * .5f + .06f}, {x - .5f, y - .004f, -reach * .5f - .06f}, {x + .5f, y - .004f, -reach * .5f - .06f}, {x + .5f, y - .004f, -reach * .5f + .06f});
        }
        V g = m.world({0, y - .1f, -reach / 2});
        lights.push_back(simd_float4{g.x, g.y, g.z, 1.5f});
        if (!b.name.empty() && b.name.size() < 30)
            font.write(details, b.name, m.world({0, y + .07f, -reach - .012f}), V{-d.x, 0, -d.y}, {0, 1, 0}, .15f, {.95f, .95f, .93f}, .6f, .5f, w - .5f);
    }
    void plant(const Building &b) {
        // Lift overruns, chillers and screens on flat roofs.
        const auto &ring = b.rings[0];
        P lo = ring[0], hi = ring[0], c{0, 0};
        for (P p : ring) { lo = simd_min(lo, p); hi = simd_max(hi, p); c += p; }
        c /= float(ring.size());
        auto inside = [&](P p) {
            bool in = false;
            for (size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++)
                if ((ring[i].y > p.y) != (ring[j].y > p.y) && p.x < (ring[j].x - ring[i].x) * (p.y - ring[i].y) / (ring[j].y - ring[i].y) + ring[i].x) in = !in;
            return in;
        };
        P e = ring[1] - ring[0];
        float a = atan2f(e.y, e.x), extent = std::min(hi.x - lo.x, hi.y - lo.y);
        if (extent < 7) return;
        Dice dice(uint32_t(b.id) + 101);
        Builder m(b.h > 25 ? walls : details);
        float y = b.top - b.parapet * .8f;
        int count = b.h > 25 ? 3 : 2;
        for (int k = 0; k < count; ++k) {
            P p = k ? P{dice.range(lo.x, hi.x), dice.range(lo.y, hi.y)} : c;
            float w = (k ? dice.range(1.6f, 4) : std::clamp(extent * .32f, 2.5f, 13.f)), d = (k ? dice.range(1.4f, 3) : std::clamp(extent * .24f, 2.2f, 9.f));
            float h = k ? dice.range(1, 1.9f) : b.h > 25 ? dice.range(3, 5) : 2.4f;
            bool ok = true;
            for (float s : {-1.f, 1.f}) for (float t : {-1.f, 1.f}) ok &= inside(p + P{cosf(a), sinf(a)} * (s * (w / 2 + .5f)) + P{-sinf(a), cosf(a)} * (t * (d / 2 + .5f)));
            if (!ok) continue;
            m.frame({p.x, y, p.y}, a);
            if (k) m.paint({.74f, .75f, .74f}, Satin, Corrugated); else m.paint(rgb(styles[b.style].wallRGB, .72f), Matte, Render);
            m.box(0, 0, 0, w, h, d, "b");
        }
    }
};
} // namespace street
