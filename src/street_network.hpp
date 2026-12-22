#pragma once
#include "street_ground.hpp"
#include "street_floor.hpp"
#include <array>

namespace street {
inline P leftOf(P d) { return P{d.y, -d.x}; }
inline P heading(float yaw) { return P{sinf(yaw), -cosf(yaw)}; } // clockwise from north, as in motor_world.hpp
inline float yawOf(P d) { return atan2f(d.x, -d.y); }

// The lane network from streets/network.gz: directed links, the movements that join them, crossings,
// and the traffic signals that run them.
struct Network {
    enum LinkFlag { OneWay = 1, Bridge = 2, Tunnel = 4, Service = 8, BusOnly = 16, Motorway = 32 };
    enum Move { Through, LeftTurn, RightTurn, Around };
    struct Link {
        int a, b, lanes, limit, rank, flags, first, count, twin, name, offsets, flow, edge;
        float width, lane, length = 0;
        std::vector<int> out; // movements that leave from its end
        int signal = -1, approach = -1;
        float stop = 0;       // where vehicles wait, metres along the link
        bool yields = false;
    };
    struct Turn {
        int from, la, to, lb, kind, joint;
        P p0, t0, p1, t1;
        float angle, length = 0;
        std::vector<int> conflicts; // movements whose paths cross or merge with this one
    };
    struct Joint { P at; bool signal; std::vector<int> turns, in; };
    struct Crossing { P at; int link, joint; bool midblock; float s; int id, signal = -1, approach = -1; };
    struct Pose { V at; P dir; float grade; };

    std::vector<Link> links;
    std::vector<Turn> turns;
    std::vector<Joint> joints;
    std::vector<Crossing> crossings;
    std::vector<V> points;
    std::vector<float> along, offset;
    std::vector<std::string> names;
    // Bridges and what joins them to the ground. open: 1 no parapet on the left as far as the next point, 2 on the right.
    enum DeckKind { RoadDeck, RailDeck, FootDeck, Stairs, Barrier };
    // left and right: half widths, and how far each edge lies above the middle.
    struct Deck { std::vector<V> line; std::vector<float> left, right, leftUp, rightUp; std::vector<uint8_t> open; int kind; };
    std::vector<Deck> decks;

    Network(const Pack &p, const Ground &ground) {
        auto l = p.get<int32_t>("link");
        auto d = p.get<float>("dims"), q = p.get<float>("point"), o = p.get<float>("offset"), e = p.get<float>("ends");
        auto t = p.get<int32_t>("turn"), j = p.get<int32_t>("joint"), c = p.get<int32_t>("cross"), k = p.get<int32_t>("deck");
        auto at = p.get<float>("place"), ca = p.get<float>("crossat"), dl = p.get<float>("deckline");
        auto aloft = p.get<uint8_t>("aloft"), open = p.get<uint8_t>("deckside");
        offset.assign(o.data, o.data + o.size());
        points.resize(q.rows);
        along.resize(q.rows);
        for (size_t i = 0; i < q.rows; ++i) points[i] = V{q[i][0], q[i][1] + Ground::roadLift, q[i][2]};
        links.resize(l.rows);
        for (size_t i = 0; i < l.rows; ++i) {
            Link &r = links[i];
            const int32_t *v = l[i];
            r.a = v[0]; r.b = v[1]; r.lanes = v[2]; r.limit = v[3]; r.rank = v[4]; r.flags = v[5]; r.first = v[6]; r.count = v[7];
            r.twin = v[8]; r.name = v[9]; r.offsets = v[10]; r.flow = v[11]; r.edge = v[12];
            r.width = d[i][0]; r.lane = d[i][1];
            float s = 0;
            for (int n = 0; n < r.count; ++n) {
                V &a = points[size_t(r.first + n)];
                if (!(r.flags & (Bridge | Tunnel)) && !aloft.data[r.first + n] && ground.inside(a.x, a.z, 1)) a.y = ground.road(a.x, a.z);
                if (n) s += simd_distance(P{a.x, a.z}, P{points[size_t(r.first + n - 1)].x, points[size_t(r.first + n - 1)].z});
                along[size_t(r.first + n)] = s;
            }
            r.length = r.stop = s;
        }
        joints.resize(j.rows);
        for (size_t i = 0; i < j.rows; ++i) { joints[i].at = P{at[i][0], at[i][1]}; joints[i].signal = j[i][0]; }
        for (size_t i = 0; i < links.size(); ++i) joints[size_t(links[i].b)].in.push_back(int(i));
        turns.resize(t.rows);
        for (size_t i = 0; i < t.rows; ++i) {
            Turn &r = turns[i];
            r = {t[i][0], t[i][1], t[i][2], t[i][3], t[i][4], t[i][5], {e[i][0], e[i][1]}, {e[i][2], e[i][3]}, {e[i][4], e[i][5]}, {e[i][6], e[i][7]}, e[i][8]};
            P last = r.p0;
            for (int n = 1; n <= 12; ++n) { P w = bend(r, n / 12.f); r.length += simd_distance(last, w); last = w; }
            links[size_t(r.from)].out.push_back(int(i));
            joints[size_t(r.joint)].turns.push_back(int(i));
        }
        for (size_t i = 0; i < c.rows; ++i)
            if (c[i][0] >= 0) crossings.push_back({{ca[i][0], ca[i][1]}, c[i][0], c[i][1], c[i][2] != 0, ca[i][2], int(i)});
        for (size_t i = 0; i < k.rows; ++i) {
            Deck r;
            r.kind = k[i][2];
            for (int n = 0; n < k[i][1]; ++n) {
                const float *v = dl[size_t(k[i][0] + n)];
                r.line.push_back(V{v[0], v[1] + Ground::roadLift, v[2]});
                r.left.push_back(v[3]);
                r.right.push_back(v[4]);
                r.leftUp.push_back(v[5]);
                r.rightUp.push_back(v[6]);
                r.open.push_back(open.data[k[i][0] + n]);
            }
            decks.push_back(std::move(r));
        }
        size_t count = p.get<int32_t>("nameat").rows - 1;
        for (size_t i = 0; i < count; ++i) names.push_back(p.text("name", "nameat", i));
        conflicts();
    }
    static P bend(const Turn &t, float u) {
        float k = simd_distance(t.p0, t.p1) * (t.kind == Around ? 1.1f : .42f), v = 1 - u;
        P a = t.p0 + t.t0 * k, b = t.p1 - t.t1 * k;
        return t.p0 * (v * v * v) + a * (3 * v * v * u) + b * (3 * v * u * u) + t.p1 * (u * u * u);
    }
    float laneOffset(const Link &l, int lane) const { return offset[size_t(l.offsets + std::clamp(lane, 0, l.lanes - 1))]; }
    // side: metres left of the mapped line.
    Pose on(const Link &l, float s, float side) const {
        s = std::clamp(s, 0.f, l.length);
        int lo = l.first, hi = l.first + l.count - 1;
        while (hi - lo > 1) { int m = (lo + hi) / 2; (along[size_t(m)] <= s ? lo : hi) = m; }
        V a = points[size_t(lo)], b = points[size_t(hi)];
        float span = std::max(1e-3f, along[size_t(hi)] - along[size_t(lo)]), u = (s - along[size_t(lo)]) / span;
        P d = simd_normalize(P{b.x - a.x, b.z - a.z} + P{1e-6f, 0});
        // Ease the direction through each bend so vehicles do not snap round it.
        P e = d;
        if (u > .5f && hi + 1 < l.first + l.count) {
            V c = points[size_t(hi + 1)];
            e = simd_normalize(d * (1.5f - u) + simd_normalize(P{c.x - b.x, c.z - b.z} + P{1e-6f, 0}) * (u - .5f));
        } else if (u < .5f && lo > l.first) {
            V c = points[size_t(lo - 1)];
            e = simd_normalize(d * (.5f + u) + simd_normalize(P{a.x - c.x, a.z - c.z} + P{1e-6f, 0}) * (.5f - u));
        }
        V p = a + (b - a) * u;
        P n = leftOf(e);
        return {{p.x + n.x * side, p.y, p.z + n.y * side}, e, (b.y - a.y) / span};
    }
    Pose through(const Turn &t, float s) const {
        float u = std::clamp(s / std::max(.1f, t.length), 0.f, 1.f), e = .02f;
        P p = bend(t, u), q = bend(t, std::min(1.f, u + e)) - bend(t, std::max(0.f, u - e));
        const Link &a = links[size_t(t.from)], &b = links[size_t(t.to)];
        float y0 = points[size_t(a.first + a.count - 1)].y, y1 = points[size_t(b.first)].y;
        return {{p.x, y0 + (y1 - y0) * u, p.y}, simd_length(q) > 1e-4f ? simd_normalize(q) : t.t0, (y1 - y0) / std::max(1.f, t.length)};
    }

    // The link that passes closest to a point, going the way of yaw if one is given. Returns -1 when none
    // is within reach.
    struct Near { int link = -1; float s = 0, side = 0, far = 1e9f; };
    Near nearest(P at, float reach, const float *yaw = nullptr) const {
        Near best;
        float score = reach;
        P want = yaw ? heading(*yaw) : P{0, 0};
        for (size_t i = 0; i < links.size(); ++i) {
            const Link &l = links[i];
            // Skip links that cannot reach: every point is within half a length of the middle.
            V mid = points[size_t(l.first + l.count / 2)];
            if (fabsf(mid.x - at.x) > l.length + score || fabsf(mid.z - at.y) > l.length + score) continue;
            for (int k = l.first; k + 1 < l.first + l.count; ++k) {
                P a{points[size_t(k)].x, points[size_t(k)].z}, b{points[size_t(k + 1)].x, points[size_t(k + 1)].z}, e = b - a;
                float u = std::clamp(simd_dot(at - a, e) / std::max(1e-4f, simd_length_squared(e)), 0.f, 1.f);
                P q = a + e * u, d = simd_normalize(e + P{1e-6f, 0});
                float far = simd_distance(q, at), side = simd_dot(at - q, leftOf(d));
                // Measure from the lanes, not the mapped line, so each carriageway wins on its own side.
                float lanes = l.lanes ? std::min(fabsf(side - offset[size_t(l.offsets)]), fabsf(side - offset[size_t(l.offsets + l.lanes - 1)])) : far;
                float c = yaw ? std::max(far - l.width / 2, 0.f) + lanes * .4f + (1 - simd_dot(d, want)) * 9 : far;
                if (l.flags & Service) c += 1.5f;
                if (c < score) { score = c; best = {int(i), along[size_t(k)] + u * (along[size_t(k + 1)] - along[size_t(k)]), side, far}; }
            }
        }
        return best;
    }

  private:
    void conflicts() {
        // Sample each movement and mark pairs that pass within a car's width of each other.
        for (auto &j : joints) {
            if (j.turns.size() > 260) continue;
            std::vector<std::array<P, 9>> path(j.turns.size());
            for (size_t i = 0; i < j.turns.size(); ++i)
                for (int k = 0; k < 9; ++k) path[i][size_t(k)] = bend(turns[size_t(j.turns[i])], k / 8.f);
            for (size_t a = 0; a < path.size(); ++a)
                for (size_t b = a + 1; b < path.size(); ++b) {
                    Turn &p = turns[size_t(j.turns[a])], &q = turns[size_t(j.turns[b])];
                    if (p.from == q.from) continue;
                    bool hit = p.to == q.to && p.lb == q.lb;
                    for (int m = 0; m < 9 && !hit; ++m)
                        for (int n = 0; n < 9 && !hit; ++n) hit = simd_distance_squared(path[a][size_t(m)], path[b][size_t(n)]) < 2.3f * 2.3f;
                    if (hit) { p.conflicts.push_back(j.turns[b]); q.conflicts.push_back(j.turns[a]); }
                }
        }
    }
};
} // namespace street
