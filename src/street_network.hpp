#pragma once
#include "street_ground.hpp"
#include "street_floor.hpp"
#include <array>
#include <unordered_map>

namespace street {
inline P leftOf(P d) { return P{d.y, -d.x}; }
inline P heading(float yaw) { return P{sinf(yaw), -cosf(yaw)}; } // clockwise from north, as in motor_world.hpp
inline float yawOf(P d) { return atan2f(d.x, -d.y); }

// The lane network from streets/network.gz: directed links, the movements that join them, crossings,
// and the traffic signals that run them.
struct Network {
    enum LinkFlag { OneWay = 1, Bridge = 2, Tunnel = 4, Service = 8, BusOnly = 16, Motorway = 32, Bore = 64 }; // Tunnel: a car park's; Bore: the freeway's
    enum Move { Through, LeftTurn, RightTurn, Around };
    struct Link {
        int a, b, lanes, limit, rank, flags, first, count, twin, name, offsets, flow, edge;
        float width, lane, length = 0;
        float from = 0, end = 0; // the part between its junctions, metres along
        int room = -1;           // where its row in `verge` starts
        std::vector<int> out;    // movements that leave from its end
        int signal = -1, approach = -1;
        float stop = 0;       // where vehicles wait, metres along the link
        bool yields = false;
    };
    struct Turn {
        int from, la, to, lb, kind, joint;
        P p0, t0, p1, t1;
        float angle, length = 0;
        float leave = 0, into = 0; // metres along the old link where the path begins, and along the new one where it ends
        float h0 = 0, h1 = 0;   // how far the path holds its first and last direction
        float y0 = 0, y1 = 0;   // height at either end
        std::array<float, 17> rise{}; // height of the ground over the straight line between the ends, at even steps
        float shift = 0;        // how far left of the path's end its new lane begins
        float radius = 1e3f;    // of its tightest four metres
        bool tight = false;     // a car would end up on the kerb, as on the way back round the end of a median
        std::array<float, 17> along{}; // metres from the start at even steps of the curve
        // Another movement whose path crosses or joins this one: from where to where along this path, and along the other.
        struct Conflict { int turn; float near, past, from, to; };
        std::vector<Conflict> conflicts;
    };
    struct Joint { P at; bool signal; std::vector<int> turns, in, exits; };
    struct Crossing { P at; int link, joint; bool midblock; float s; int id, signal = -1, approach = -1; };
    struct Pose { V at; P dir; float grade; };

    std::vector<Link> links;
    std::vector<Turn> turns;
    std::vector<Joint> joints;
    std::vector<Crossing> crossings;
    std::vector<V> points;
    std::vector<float> along, offset, ease; // ease: metres before and after a point in which its bend is rounded
    std::vector<float> verge;   // the furthest right that lanes may lie every few metres where the other carriageway comes close
    static constexpr float spacing = 3;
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
        auto trim = p.get<float>("trim");
        offset.assign(o.data, o.data + o.size());
        points.resize(q.rows);
        along.resize(q.rows);
        ease.assign(q.rows, 0);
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
            r.length = s;
            for (int n = r.first + 1; n + 1 < r.first + r.count; ++n)
                ease[size_t(n)] = std::min(5.f, std::min(along[size_t(n)] - along[size_t(n - 1)], along[size_t(n + 1)] - along[size_t(n)]) / 2);
            // Streets that carry on into each other still get a few metres to bend in.
            float room = std::min(3.f, s * .25f);
            r.from = std::max(trim[i][0], room);
            r.end = s - std::max(trim[i][1], room);
            r.stop = r.end;
        }
        joints.resize(j.rows);
        for (size_t i = 0; i < j.rows; ++i) { joints[i].at = P{at[i][0], at[i][1]}; joints[i].signal = j[i][0]; }
        for (size_t i = 0; i < links.size(); ++i) { joints[size_t(links[i].b)].in.push_back(int(i)); joints[size_t(links[i].a)].exits.push_back(int(i)); }
        for (auto &r : joints) part(r);
        keepSides();
        turns.resize(t.rows);
        for (size_t i = 0; i < t.rows; ++i) {
            Turn &r = turns[i];
            r = {t[i][0], t[i][1], t[i][2], t[i][3], t[i][4], t[i][5], {e[i][0], e[i][1]}, {e[i][2], e[i][3]}, {e[i][4], e[i][5]}, {e[i][6], e[i][7]}, e[i][8]};
            shape(r);
            // Follow the ground between the ends, unless a bridge carries them over it.
            float g0 = ground.road(r.p0.x, r.p0.y), g1 = ground.road(r.p1.x, r.p1.y);
            if (ground.inside(r.p0.x, r.p0.y, 8) && ground.inside(r.p1.x, r.p1.y, 8) && fabsf(g0 - r.y0) < .4f && fabsf(g1 - r.y1) < .4f)
                for (size_t n = 1; n + 1 < r.rise.size(); ++n) {
                    P w = bend(r, float(n) / float(r.rise.size() - 1));
                    float u = r.along[n] / std::max(.01f, r.length);
                    r.rise[n] = ground.road(w.x, w.y) - g0 - (g1 - g0) * u;
                }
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
        float v = 1 - u;
        P a = t.p0 + t.t0 * t.h0, b = t.p1 - t.t1 * t.h1;
        return t.p0 * (v * v * v) + a * (3 * v * v * u) + b * (3 * v * u * u) + t.p1 * (u * u * u);
    }
    float laneOffset(const Link &l, int lane) const { return offset[size_t(l.offsets + std::clamp(lane, 0, l.lanes - 1))]; }
    static P way(V a, V b) { return simd_normalize(P{b.x - a.x, b.z - a.z} + P{1e-6f, 0}); }
    // A place s metres along a link and side metres left of the mapped line. Bends are rounded off.
    Pose on(const Link &l, float s, float side) const {
        s = std::clamp(s, 0.f, l.length);
        int lo = l.first, hi = l.first + l.count - 1;
        while (hi - lo > 1) { int m = (lo + hi) / 2; (along[size_t(m)] <= s ? lo : hi) = m; }
        V a = points[size_t(lo)], b = points[size_t(hi)];
        float span = std::max(1e-3f, along[size_t(hi)] - along[size_t(lo)]), u = (s - along[size_t(lo)]) / span;
        P d = way(a, b), at{a.x + (b.x - a.x) * u, a.z + (b.z - a.z) * u};
        auto round = [&](int k, P in, P out) {
            float c = ease[size_t(k)], w = (s - along[size_t(k)]) / (2 * c) + .5f;
            at = P{points[size_t(k)].x, points[size_t(k)].z} - in * (c * (1 - w) * (1 - w)) + out * (c * w * w);
            d = simd_normalize(in * (1 - w) + out * w + P{1e-6f, 0});
        };
        if (hi + 1 < l.first + l.count && along[size_t(hi)] - s < ease[size_t(hi)]) round(hi, d, way(b, points[size_t(hi + 1)]));
        else if (lo > l.first && s - along[size_t(lo)] < ease[size_t(lo)]) round(lo, way(points[size_t(lo - 1)], a), d);
        at += leftOf(d) * side;
        return {{at.x, a.y + (b.y - a.y) * u, at.y}, d, (b.y - a.y) / span};
    }
    // A place s metres into a movement.
    Pose through(const Turn &t, float s) const {
        s = std::clamp(s, 0.f, t.length);
        const int steps = int(t.along.size()) - 1;
        int k = 0;
        while (k + 1 < steps && t.along[size_t(k + 1)] < s) ++k;
        float u = std::min(1.f, (float(k) + (s - t.along[size_t(k)]) / std::max(1e-4f, t.along[size_t(k + 1)] - t.along[size_t(k)])) / float(steps)), v = 1 - u;
        P p = bend(t, u), d = t.t0 * (t.h0 * v * v) + (t.p1 - t.t1 * t.h1 - t.p0 - t.t0 * t.h0) * (2 * u * v) + t.t1 * (t.h1 * u * u);
        float w = t.length > .01f ? s / t.length : 0, h = std::min(u * float(steps) - float(k), 1.f), a = t.rise[size_t(k)], b = t.rise[size_t(k + 1)];
        return {{p.x, t.y0 + (t.y1 - t.y0) * w + a + (b - a) * h, p.y}, simd_length_squared(d) > 1e-8f ? simd_normalize(d) : t.t0,
                (t.y1 - t.y0) / std::max(1.f, t.length) + (b - a) / std::max(.2f, t.along[size_t(k + 1)] - t.along[size_t(k)])};
    }

    // The link that passes closest to a point, going the way of yaw if one is given, and at about its height if that is
    // given. Returns -1 when none is within reach.
    struct Near { int link = -1; float s = 0, side = 0, far = 1e9f; };
    Near nearest(P at, float reach, const float *yaw = nullptr, const float *height = nullptr) const {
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
                if (height && fabsf(points[size_t(k)].y + (points[size_t(k + 1)].y - points[size_t(k)].y) * u - *height) > 4) continue;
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

    // The middle of a lane.
    // How far left of the mapped line a lane runs at a place. Where the other carriageway comes close they all move over.
    float laneAt(const Link &l, float s, int k) const {
        const float usual = laneOffset(l, k);
        if (l.room < 0) return usual;
        const float over = limit(l, s) + float(l.lanes - 1 - std::clamp(k, 0, l.lanes - 1)) * 2.6f, kerb = l.width / 2 - 1.2f;
        return std::max(usual, std::min(over, kerb));
    }
    Pose lane(const Link &l, float s, int k) const { return on(l, s, laneAt(l, s, k)); }
    // How far right of the mapped line a lane may lie at a place.
    float limit(const Link &l, float s) const {
        if (l.room < 0) return -99;
        const float u = std::clamp(s, 0.f, l.length) / spacing;
        const size_t k = size_t(l.room) + size_t(u);
        return verge[k] + (verge[k + 1] - verge[k]) * (u - floorf(u));
    }

  private:
    // Distance from a point to a link's mapped line, on which side of the link the point lies, and where along the points.
    float apart(P at, const Link &l, float &side, int *piece = nullptr) const {
        float best = 1e9f;
        for (int k = l.first; k + 1 < l.first + l.count; ++k) {
            P a{points[size_t(k)].x, points[size_t(k)].z}, e = P{points[size_t(k + 1)].x, points[size_t(k + 1)].z} - a;
            float u = std::clamp(simd_dot(at - a, e) / std::max(1e-4f, simd_length_squared(e)), 0.f, 1.f), d = simd_distance(a + e * u, at);
            if (d < best) { best = d; side = simd_dot(at - a - e * u, leftOf(simd_normalize(e + P{1e-6f, 0}))); if (piece) *piece = k; }
        }
        return best;
    }
    // The two directions of a divided road keep to their own side wherever the map draws them close together.
    void keepSides() {
        constexpr float size = 14; // from middle to middle, with four lanes each
        auto key = [](P p, int i, int j) { return uint64_t(uint32_t(int(floorf(p.x / size)) + i)) << 32 | uint32_t(int(floorf(p.y / size)) + j); };
        std::unordered_map<uint64_t, std::vector<int>> cells;
        for (size_t i = 0; i < links.size(); ++i) {
            const Link &l = links[i];
            if (!(l.flags & OneWay) || (l.flags & Tunnel)) continue;
            for (float s = 0; s < l.length; s += size / 2) {
                const auto q = on(l, s, 0);
                auto &here = cells[key(P{q.at.x, q.at.z}, 0, 0)];
                if (here.empty() || here.back() != int(i)) here.push_back(int(i));
            }
        }
        std::vector<int> others;
        std::vector<float> room;
        for (Link &l : links) {
            if (!(l.flags & OneWay) || (l.flags & Tunnel)) continue;
            room.assign(size_t(l.length / spacing) + 2, -99);
            bool close = false;
            for (size_t n = 0; n < room.size(); ++n) {
                const auto q = on(l, float(n) * spacing, 0);
                const P at{q.at.x, q.at.z};
                others.clear();
                for (int i = -1; i < 2; ++i)
                    for (int j = -1; j < 2; ++j)
                        if (auto it = cells.find(key(at, i, j)); it != cells.end()) others.insert(others.end(), it->second.begin(), it->second.end());
                std::sort(others.begin(), others.end());
                others.erase(std::unique(others.begin(), others.end()), others.end());
                for (int k : others) {
                    const Link &o = links[size_t(k)];
                    if (o.edge == l.edge) continue;
                    float where = 0;
                    int m = o.first;
                    const float far = apart(at, o, where, &m);
                    if (far > size || where > .5f || fabsf(points[size_t(m)].y - q.at.y) > 2) continue; // or it runs on the right, or above
                    if (simd_dot(q.dir, way(points[size_t(m)], points[size_t(m + 1)])) > -.6f) continue;
                    room[n] = std::max(room[n], 1.35f - far / 2);
                    close = true;
                }
            }
            if (!close) continue;
            // They move over and back again on a long slant.
            for (size_t n = 1; n < room.size(); ++n) room[n] = std::max(room[n], room[n - 1] - .08f * spacing);
            for (size_t n = room.size() - 1; n > 0; --n) room[n - 1] = std::max(room[n - 1], room[n] - .08f * spacing);
            l.room = int(verge.size());
            verge.insert(verge.end(), room.begin(), room.end());
        }
    }
    // Where roads meet at a narrow angle the map draws them into one line. Let each run beside the other instead.
    void part(Joint &j) {
        auto side = [&](const Link &l, bool end) { return on(l, end ? l.length : 0, 0).dir; };
        // Slip roads join, and leave, beside the lanes of the road they belong to.
        for (bool end : {true, false})
            for (int i : end ? j.in : j.exits)
                for (int k : end ? j.in : j.exits) {
                    Link &a = links[size_t(i)];
                    const Link &b = links[size_t(k)];
                    if (i == k || a.edge == b.edge || simd_dot(side(a, end), side(b, end)) < .8f) continue;
                    if (a.rank > b.rank || (a.rank == b.rank && (a.lanes > b.lanes || (a.lanes == b.lanes && i < k)))) continue;
                    float most = std::min(90.f, (a.end - a.from) * .75f), best = 0, cut = end ? a.end : a.from;
                    for (float d = 0; d < most; d += 1.5f) {
                        float s = end ? a.end - d : a.from + d, near = 1e9f, where = 0;
                        for (int n = 0; n < a.lanes; ++n) {
                            auto q = on(a, s, laneOffset(a, n));
                            apart(P{q.at.x, q.at.z}, b, where);
                            for (int m = 0; m < b.lanes; ++m) near = std::min(near, fabsf(where - laneOffset(b, m)));
                        }
                        if (near > best + .05f) { best = near; cut = s; }
                        if (near > 2.9f) break;
                    }
                    (end ? a.end : a.from) = cut;
                    a.stop = a.end;
                }
    }
    // Lay the path of a movement from one lane to the next, as wide as the kerbs allow and no tighter than it has to be.
    void shape(Turn &t) {
        const Link &a = links[size_t(t.from)], &b = links[size_t(t.to)];
        auto cross = [](P p, P q) { return p.x * q.y - p.y * q.x; };
        const float early = std::min(3.2f, (a.end - a.from) * .3f), late = std::min(7.f, (b.end - b.from) * .4f);
        t.leave = a.end;
        t.into = b.from;
        float p = 0, q = 0, bent = 0; // legs from either end to where the two lanes meet
        P d;
        auto lay = [&] {
            Pose in = lane(a, t.leave, t.la), out = lane(b, t.into, t.lb);
            t.p0 = P{in.at.x, in.at.z}; t.t0 = in.dir; t.y0 = in.at.y;
            t.p1 = P{out.at.x, out.at.z}; t.t1 = out.dir; t.y1 = out.at.y;
            d = t.p1 - t.p0;
            bent = cross(t.t0, t.t1);
            if (fabsf(bent) > .25f) { p = cross(d, t.t1) / bent; q = cross(t.t0, d) / bent; }
        };
        lay();
        bool corner = t.kind != Around && fabsf(bent) > .25f;
        for (int k = 0; k < 2 && corner; ++k) {
            // Round a kerb on the left as a car does, and take a right turn as wide as there is room for.
            float angle = acosf(std::clamp(simd_dot(t.t0, t.t1), -1.f, 1.f)), half = tanf(std::min(angle, 2.6f) / 2);
            float most = std::min(p, q) / half;
            float radius = t.kind == Through ? std::clamp(most, 9.f, 80.f) : bent < 0 ? 6.8f + 9 * std::clamp((1.3f - angle) / .8f, 0.f, 1.f) : std::clamp(most, 7.5f, 14.f), leg = radius * half;
            t.leave = std::clamp(t.leave + p - leg, a.end - early, a.length);
            t.into = std::clamp(t.into - q + leg, 0.f, b.from + late);
            lay();
            corner = fabsf(bent) > .25f;
        }
        if (t.kind == Through && !corner) {
            P mid = simd_normalize(t.t0 + t.t1 + P{1e-6f, 0});
            float aside = simd_dot(d, leftOf(mid)), run = simd_dot(d, mid), want = 3 + 1.5f * std::min(4.f, fabsf(aside));
            if (run < want) { // lanes that overlap: join further on
                float more = std::min(want - run, (b.end - t.into) * .5f);
                t.into += more;
                t.leave -= std::min(want - run - more, early);
                lay();
                mid = simd_normalize(t.t0 + t.t1 + P{1e-6f, 0});
                aside = simd_dot(d, leftOf(mid)); run = simd_dot(d, mid);
            }
            // Where the next lane lies further to one side than cars can drift in this distance, the path runs on
            // beside it and they move across later.
            float v = std::max(5.f, std::min(a.limit, b.limit) / 3.6f), most = .2f * run * run / (v * v);
            if (fabsf(aside) < 4.5f) {
                t.shift = aside - std::clamp(aside, -most, most);
                t.p1 -= leftOf(mid) * t.shift;
                d = t.p1 - t.p0;
            }
        }
        // Hold each direction for the share of its leg that turns most gently. Returns the tightest curvature.
        auto hold = [&] {
            t.h0 = t.h1 = simd_length(d) * (t.kind == Around ? 1.1f : .39f);
            float turned = acosf(std::clamp(simd_dot(t.t0, t.t1), -1.f, 1.f));
            if (simd_length(d) < 3 * turned || simd_dot(d, t.t0 + t.t1) < 0) return 2 + turned; // no way to turn on the spot
            float best = sharpest(t);
            if (t.kind == Around || fabsf(bent) < .25f || p < .8f || q < .8f) return best;
            Turn w = t;
            for (float i : {.45f, .56f, .7f, .85f, 1.f})
                for (float j : {.45f, .56f, .7f, .85f, 1.f}) {
                    w.h0 = p * i; w.h1 = q * j;
                    float k = sharpest(w);
                    if (k < best) { best = k; t.h0 = w.h0; t.h1 = w.h1; }
                }
            return best;
        };
        if (hold() > .19f && t.kind != Around) {
            // Too tight for a car. In junctions of several roads the lanes may meet better further in or out.
            const float from = t.leave, to = t.into, shift = t.shift;
            float best = 1e9f, leave = from, into = to;
            t.shift = 0;
            for (int i = -1; i < 9; ++i)
                for (int j = 0; j < 9; ++j) {
                    t.leave = i < 0 ? from : a.end - early + (a.length - a.end + early) * float(i) / 8;
                    t.into = i < 0 ? to : (b.from + late) * float(j) / 8;
                    lay();
                    float k = hold(), cost = std::max(k, .13f) + (fabsf(t.leave - a.end) + fabsf(t.into - b.from)) * .0008f;
                    if (cost < best) { best = cost; leave = t.leave; into = t.into; }
                }
            t.leave = leave; t.into = into;
            t.shift = leave == from && into == to ? shift : 0;
            lay();
            if (t.shift != 0) { t.p1 -= leftOf(simd_normalize(t.t0 + t.t1 + P{1e-6f, 0})) * t.shift; d = t.p1 - t.p0; }
            hold();
        }
        P last = t.p0;
        for (size_t n = 1; n < t.along.size(); ++n) { P w = bend(t, float(n) / float(t.along.size() - 1)); t.along[n] = t.along[n - 1] + simd_distance(last, w); last = w; }
        t.length = t.along.back();
        for (float s = 0; s < t.length; s += 1) {
            P in = through(t, s).dir, out = through(t, s + 4).dir;
            t.radius = std::min(t.radius, std::max(1.f, std::min(4.f, t.length - s)) / std::max(.004f, acosf(std::clamp(simd_dot(in, out), -1.f, 1.f))));
        }
        t.tight = t.radius < 5 && swing(t) > 1.6f;
    }
    // How far from the path a car gets that follows it at walking pace with its wheels on full lock.
    float swing(const Turn &t) const {
        constexpr float base = 3.2f, lock = .62f, step = .15f; // the longest of them
        P front = t.p0;
        float yaw = yawOf(t.t0), wheel = 0, wide = 0;
        for (float s = 0; s < t.length + 7; s += step) { // and into the next street
            const auto here = through(t, std::min(t.length, s));
            const P line = here.dir, ahead = through(t, std::min(t.length, s + 1.2f)).dir, at = P{here.at.x, here.at.z} + line * std::max(0.f, s - t.length);
            const float aside = simd_dot(front - at, leftOf(line));
            const float want = std::clamp(remainderf(yawOf(ahead) + atan2f(1.2f * aside, 3) - yaw, 2 * pi), -lock, lock);
            wheel += std::clamp(want - wheel, -.05f, .05f);
            front += heading(yaw + wheel) * step;
            yaw += step * sinf(wheel) / base;
            wide = std::max(wide, fabsf(aside));
        }
        return wide;
    }
    // The tightest curvature of a path, one over the radius.
    static float sharpest(const Turn &t) {
        P a = t.t0 * t.h0, b = t.p1 - t.t1 * t.h1 - t.p0 - a, c = t.t1 * t.h1;
        float most = 0;
        for (int i = 0; i <= 12; ++i) {
            float u = i / 12.f, v = 1 - u;
            P d = a * (3 * v * v) + b * (6 * u * v) + c * (3 * u * u), e = (b - a) * (6 * v) + (c - b) * (6 * u);
            float l = simd_length(d);
            most = std::max(most, fabsf(d.x * e.y - d.y * e.x) / std::max(1e-6f, l * l * l));
        }
        return most;
    }
    void conflicts() {
        // Sample each movement and mark pairs that pass within a car's width of each other, and where.
        constexpr int steps = 14;
        for (auto &j : joints) {
            if (j.turns.size() > 260) continue;
            std::vector<std::array<P, steps + 1>> path(j.turns.size());
            for (size_t i = 0; i < j.turns.size(); ++i) {
                const Turn &t = turns[size_t(j.turns[i])];
                for (int k = 0; k <= steps; ++k) { auto q = through(t, t.length * float(k) / steps); path[i][size_t(k)] = P{q.at.x, q.at.z}; }
            }
            for (size_t a = 0; a < path.size(); ++a)
                for (size_t b = a + 1; b < path.size(); ++b) {
                    Turn &p = turns[size_t(j.turns[a])], &q = turns[size_t(j.turns[b])];
                    if (p.from == q.from && (p.to != q.to || p.lb != q.lb)) continue;
                    int m0 = 99, m1 = -1, n0 = 99, n1 = -1;
                    for (int m = 0; m <= steps; ++m)
                        for (int n = 0; n <= steps; ++n)
                            if (simd_distance_squared(path[a][size_t(m)], path[b][size_t(n)]) < 2.3f * 2.3f) { m0 = std::min(m0, m); m1 = std::max(m1, m); n0 = std::min(n0, n); n1 = std::max(n1, n); }
                    if (m1 < 0 && p.to == q.to && p.lb == q.lb) { m0 = m1 = n0 = n1 = steps; }
                    if (m1 < 0) continue;
                    float u = p.length / steps, v = q.length / steps;
                    p.conflicts.push_back({j.turns[b], m0 * u, m1 * u, n0 * v, n1 * v});
                    q.conflicts.push_back({j.turns[a], n0 * v, n1 * v, m0 * u, m1 * u});
                }
        }
    }
};
} // namespace street
