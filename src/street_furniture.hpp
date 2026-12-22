#pragma once
#include "street_signals.hpp"

namespace street {
// Bridges, road markings, signal posts, street lights and name plates, all placed from the lane network.
struct Furniture {
    const Ground &ground;
    const Network &net;
    const Signals &signals;
    const Font &font;
    Floor &floor;
    Obstacles &things;
    std::vector<simd_float4> lights;

    // Decks go down first, so that the floor knows about them.
    void decks(Mesh &out) const {
        for (auto &d : net.decks) {
            if (d.line.size() < 2) continue;
            Builder m(out);
            float since = 0;
            size_t n = d.line.size();
            std::vector<P> side(n);
            for (size_t i = 0; i < n; ++i) {
                V a = d.line[i ? i - 1 : 0], b = d.line[std::min(n - 1, i + 1)];
                P t = P{b.x - a.x, b.z - a.z};
                side[i] = leftOf(simd_normalize(t + P{1e-5f, 0}));
            }
            for (size_t i = 0; i + 1 < n; ++i) {
                float w = d.width[i] / 2 + (d.kind == 0 ? .55f : .2f), thick = d.kind == 0 ? .95f : d.kind == 1 ? 1.1f : .45f;
                auto at = [&](size_t k, float s, float up) { V p = d.line[k]; return V{p.x + side[k].x * s, p.y + up, p.z + side[k].y * s}; };
                float lift = d.kind == 0 ? .02f : .10f;
                P mid{(d.line[i].x + d.line[i + 1].x) / 2, (d.line[i].z + d.line[i + 1].z) / 2};
                float clearance = d.line[i].y - ground.base(mid.x, mid.y);
                m.frame({0, 0, 0});
                // Top, as earth so that tyres and markings treat it like any other street.
                m.kind = Earth; m.param = d.kind == 0 ? 1 : d.kind == 1 ? 8 : 7; m.colour = {1, 1, 1};
                V a = at(i, w, lift), b = at(i, -w, lift), c = at(i + 1, -w, lift), e = at(i + 1, w, lift);
                m.quad(a, e, c, b);
                if (clearance < .8f) continue;
                m.paint({.74f, .73f, .70f}, Matte, Precast);
                m.quad(at(i, w, -thick), at(i, -w, -thick), at(i + 1, -w, -thick), at(i + 1, w, -thick));
                m.quad(at(i, w, -thick), at(i + 1, w, -thick), e, a);
                m.quad(at(i + 1, -w, -thick), at(i, -w, -thick), b, c);
                float rail = d.kind == 0 ? .85f : 1.15f;
                for (float s : {1.f, -1.f}) {
                    V o0 = at(i, s * w, lift), o1 = at(i + 1, s * w, lift), i0 = at(i, s * (w - .28f), lift), i1 = at(i + 1, s * (w - .28f), lift), up{0, rail, 0};
                    if (d.kind != 2) {
                        m.paint({.80f, .79f, .76f}, Matte, Precast);
                        if (s > 0) { m.quad(o0, o1, o1 + up, o0 + up); m.quad(i1, i0, i0 + up, i1 + up); m.quad(o0 + up, o1 + up, i1 + up, i0 + up); }
                        else { m.quad(o1, o0, o0 + up, o1 + up); m.quad(i0, i1, i1 + up, i0 + up); m.quad(o1 + up, o0 + up, i0 + up, i1 + up); }
                    } else {
                        m.paint({.55f, .57f, .58f}, Metal);
                        m.tube(o0 + up, o1 + up, .03f, .03f, 5);
                        m.tube(o0 + up * .5f, o1 + up * .5f, .015f, .015f, 4);
                        m.tube(o0, o0 + up, .02f, .02f, 4);
                    }
                    things.walls.push_back({{o0.x, o0.z}, {o1.x, o1.z}, o0.y - .3f, o0.y + rail});
                }
                since += simd_distance(P{a.x, a.z}, P{e.x, e.z});
                if (clearance > 3.6f && since > 22 && !ground.onRoad(mid.x, mid.y)) {
                    since = 0;
                    float g = ground.paving(mid.x, mid.y) - .3f, y = d.line[i].y - thick;
                    m.paint({.70f, .69f, .66f}, Matte, Precast);
                    int columns = d.kind == 2 ? 1 : w > 6 ? 3 : 2;
                    for (int k = 0; k < columns; ++k) {
                        float s = columns == 1 ? 0 : (float(k) / (columns - 1) * 2 - 1) * w * .62f;
                        V p = at(i, s, 0);
                        if (ground.onRoad(p.x, p.z)) continue;
                        float r = d.kind == 2 ? .25f : .48f;
                        m.tube({p.x, g, p.z}, {p.x, y, p.z}, r, r, 12);
                        things.posts.push_back({{p.x, p.z}, r, g, y, 0});
                    }
                    if (columns > 1) {
                        P t{-side[i].y, side[i].x};
                        m.along({mid.x, 0, mid.y}, t);
                        m.box(0, y - .7f, 0, 1.1f, .72f, w * 1.6f);
                    }
                }
            }
        }
    }

    template <class Skip> void markings(Mesh &out, Skip skip) const {
        V white{.93f, .93f, .90f};
        for (size_t id = 0; id < net.links.size(); ++id) {
            const auto &l = net.links[id];
            if ((l.flags & (Network::Tunnel | Network::Service)) || l.length < 6) continue;
            const float step = l.flags & Network::Motorway ? 6.f : 2.f;
            auto line = [&](float side, float from, float to, float wide, float on, float gap, float worn) {
                from = std::max(from, 0.f);
                to = std::min(to, l.length);
                for (float s = from; s < to; s += on + gap) {
                    float end = std::min(to, s + on);
                    if (gap <= 0) end = std::min(to, s + 6.f);
                    for (float a = s; a < end - .02f; a += step) segment(out, l, side, a, std::min(end, a + step), wide, white, worn, skip);
                    if (gap <= 0) s = end - on;
                }
            };
            float stop = l.stop, left = net.laneOffset(l, 0) + l.lane / 2, right = net.laneOffset(l, l.lanes - 1) - l.lane / 2;
            bool major = l.rank >= 2, freeway = l.flags & Network::Motorway;
            for (int k = 0; k + 1 < l.lanes; ++k) {
                float side = (net.laneOffset(l, k) + net.laneOffset(l, k + 1)) / 2, solid = l.signal >= 0 ? std::min(26.f, l.length * .4f) : 0;
                line(side, .5f, stop - solid - 1, freeway ? .13f : .10f, 3, 9, .34f);
                if (solid > 0) line(side, stop - solid, stop - .3f, .10f, 1, 0, .30f);
            }
            bool twoWay = l.twin >= 0 && !(l.flags & Network::OneWay);
            if (twoWay && int(id) < l.twin && (major || l.width > 7.2f)) {
                float solid = l.signal >= 0 ? std::min(28.f, l.length * .45f) : 0;
                if (l.rank >= 4) { line(.10f, .4f, l.length - .4f, .09f, 1, 0, .28f); line(-.10f, .4f, l.length - .4f, .09f, 1, 0, .28f); }
                else { line(0, .5f, stop - solid - 1, .10f, 3, 6, .34f); if (solid > 0) line(0, stop - solid, stop, .10f, 1, 0, .30f); }
            }
            if (freeway) { line(left + .05f, 0, l.length, .13f, 1, 0, .24f); line(right - .05f, 0, l.length, .13f, 1, 0, .24f); }
            // Stop and holding lines.
            if (l.signal >= 0) across(out, l, stop - .2f, left - .1f, right + .1f, .32f, 99, 0, white, .22f, skip);
            else if (l.yields && l.rank >= 1 && l.length > 14) across(out, l, l.length - .35f, left - .1f, right + .1f, .30f, .6f, .6f, white, .30f, skip);
            if (l.signal >= 0 && l.length > 24 && l.rank >= 2)
                for (int k = 0; k < l.lanes; ++k) {
                    bool move[3] = {};
                    for (int t : l.out) if (net.turns[size_t(t)].la == k && net.turns[size_t(t)].kind < 3) move[net.turns[size_t(t)].kind] = true;
                    bool mixed = false;
                    for (int j = 0; j < l.lanes; ++j) mixed |= j != k;
                    if (mixed && (move[1] || move[2] || l.lanes > 2))
                        for (float back : {9.f, 32.f}) if (stop - back > 6) arrow(out, l, net.laneOffset(l, k), stop - back, move, white, skip);
                }
        }
        // Two lines mark where people cross at signals.
        for (auto &c : net.crossings) {
            if (c.signal < 0) continue;
            const auto &l = net.links[size_t(c.link)];
            float half = l.width / 2 - .25f;
            for (float d : {-1.55f, 1.55f}) across(out, l, c.s + d, half, -half, .14f, 99, 0, white, .26f, skip);
        }
    }

    // Lamps along streets that have none on the map, in the median or behind the kerb.
    template <class Skip> void streetLights(Mesh &out, const std::vector<P> &known, Skip skip) {
        auto close = [&](P p, float r) {
            for (P q : known) if (simd_distance_squared(p, q) < r * r) return true;
            for (auto &q : lights) if (simd_distance_squared(p, P{q.x, q.z}) < r * r) return true;
            return false;
        };
        for (size_t id = 0; id < net.links.size(); ++id) {
            const auto &l = net.links[id];
            if ((l.flags & (Network::Tunnel | Network::Service)) || l.length < 22 || l.rank < 1) continue;
            if (l.twin >= 0 && int(id) > l.twin) continue;
            bool freeway = l.flags & Network::Motorway, grand = l.rank >= 3;
            // The 40 km/h streets of the centre are lit for people on foot.
            float gap = freeway ? 52 : l.limit <= 40 ? 26 : grand ? 36 : 44, side = l.width / 2 + (freeway ? 1.8f : .75f);
            float s = std::min(12.f, l.length * .3f);
            for (int k = 0; s < l.length - 6; s += gap, ++k) {
                float where = (k % 2 && l.width > 9 && !freeway) || (l.flags & Network::OneWay && l.lanes < 3 && k % 2) ? -side : side;
                auto q = net.on(l, s, where);
                P p{q.at.x, q.at.z}, toRoad = leftOf(q.dir) * (where > 0 ? -1.f : 1.f);
                if (skip(p.x, p.y) || close(p, gap * .55f) || (l.flags & Network::Bridge) || !clearSpot(p, .35f)) continue;
                lamp(out, p, toRoad, freeway ? 12.f : grand ? 9.6f : 7.6f, freeway ? 2.6f : 1.9f);
            }
        }
    }
    void lamp(Mesh &out, P p, P toRoad, float high, float arm) {
        float g = floor.height(p.x, p.y, ground.paving(p.x, p.y) + .3f);
        const size_t from = out.size();
        Builder m(out);
        m.along({p.x, g, p.y}, toRoad).paint({.70f, .72f, .73f}, Metal);
        m.tube({0, -.1f, 0}, {0, high * .55f, 0}, .095f, .07f, 9);
        m.tube({0, high * .55f, 0}, {0, high - .3f, 0}, .07f, .055f, 9);
        m.tube({0, high - .3f, 0}, {arm * .45f, high + .1f, 0}, .045f, .04f, 7);
        m.tube({arm * .45f, high + .1f, 0}, {arm, high + .12f, 0}, .04f, .035f, 7);
        m.paint({.42f, .44f, .45f}, Satin).box(arm + .18f, high + .06f, 0, .62f, .09f, .26f);
        m.paint({1, .90f, .74f}, Lamp).quad({arm - .06f, high + .055f, .09f}, {arm - .06f, high + .055f, -.09f}, {arm + .42f, high + .055f, -.09f}, {arm + .42f, high + .055f, .09f});
        V b = m.world({arm + .18f, high, 0});
        lights.push_back(simd_float4{b.x, b.y, b.z, 1.f});
        things.posts.push_back({p, .10f, g - 1, g + high, 1});
        belongs(p, 1, from, out);
    }

    // Posts, lanterns, target boards, push buttons and walk signals.
    template <class Skip> void signalPosts(Mesh &out, Skip skip) {
        std::vector<P> made;
        for (auto &s : signals.list)
            for (size_t k = 0; k < s.in.size(); ++k) {
                const auto &l = net.links[size_t(s.in[k].link)];
                int state = s.base + int(k) * Signals::Heads;
                float left = net.laneOffset(l, 0) + l.lane / 2, right = net.laneOffset(l, l.lanes - 1) - l.lane / 2, stop = s.midblock ? l.stop : l.stop;
                P dir = net.on(l, stop, 0).dir;
                bool big = l.lanes >= 3 || l.rank >= 5, arrow = s.in[k].arrow;
                auto near = net.on(l, stop + .5f, left + .75f), off = net.on(l, stop + .5f, right - .8f);
                post(out, P{near.at.x, near.at.z}, dir, state, false, big ? 4.6f : 0, made, skip);
                bool median = ground.coverAt(off.at.x, off.at.z) & Ground::OnRoad ? false : true;
                if (median) post(out, P{off.at.x, off.at.z}, dir, state, arrow, 0, made, skip);
                // Beyond the junction, where drivers look while they wait.
                for (int t : l.out) {
                    const auto &q = net.turns[size_t(t)];
                    if (q.kind != Network::Through) continue;
                    const auto &to = net.links[size_t(q.to)];
                    auto far = net.on(to, .8f, net.laneOffset(to, 0) + to.lane / 2 + .75f);
                    if (simd_distance(P{far.at.x, far.at.z}, P{near.at.x, near.at.z}) > 6) post(out, P{far.at.x, far.at.z}, dir, state, arrow && !median, 0, made, skip);
                    break;
                }
            }
        for (auto &c : net.crossings) {
            if (c.signal < 0) continue;
            const auto &l = net.links[size_t(c.link)];
            int state = signals.list[size_t(c.signal)].base + c.approach * Signals::Heads + Signals::Walk;
            for (float e : {1.f, -1.f}) {
                auto q = net.on(l, c.s + 1.9f, e * (l.width / 2 + .55f));
                P p{q.at.x, q.at.z}, look = leftOf(q.dir) * -e;
                if (skip(p.x, p.y)) continue;
                walkLight(out, p, look, state, made);
            }
        }
    }
    // Street names on short posts at the corners of the larger junctions.
    template <class Skip> void namePlates(Mesh &out, Skip skip) {
        std::vector<P> done;
        for (auto &l : net.links) {
            if (l.rank < 1 || l.length < 30 || (l.flags & (Network::Motorway | Network::Service | Network::Bridge)) || net.names[size_t(l.name)].empty()) continue;
            auto q = net.on(l, 4.5f, net.laneOffset(l, 0) + l.lane / 2 + 1.1f);
            P p{q.at.x, q.at.z};
            if (skip(p.x, p.y) || !clearSpot(p, .3f)) continue;
            bool near = false;
            for (P d : done) near |= simd_distance_squared(p, d) < 14 * 14;
            if (near) continue;
            done.push_back(p);
            float g = floor.height(p.x, p.y, ground.paving(p.x, p.y) + .3f);
            const size_t from = out.size();
            Builder m(out);
            m.along({p.x, g, p.y}, q.dir).paint({.68f, .70f, .71f}, Metal).tube({0, -.1f, 0}, {0, 2.95f, 0}, .032f, .032f, 7);
            const std::string &name = net.names[size_t(l.name)];
            float w = std::clamp(font.measure(name) * .105f + .14f, .5f, 1.5f);
            m.paint({.05f, .24f, .17f}, Satin).box(w / 2 + .03f, 2.72f, 0, w, .2f, .02f);
            V f{q.dir.x, 0, q.dir.y}, n{-q.dir.y, 0, q.dir.x};
            V c = m.world({w / 2 + .03f, 2.77f, 0});
            font.write(out, name, c + n * .0125f, f, {0, 1, 0}, .10f, {.95f, .95f, .93f}, 0, .5f, w - .08f);
            font.write(out, name, c - n * .0125f, -f, {0, 1, 0}, .10f, {.95f, .95f, .93f}, 0, .5f, w - .08f);
            things.posts.push_back({p, .05f, g - 1, g + 2.9f, 1});
            belongs(p, 2, from, out);
        }
    }

  private:
    // Remember which vertices fall when the post nearest p is knocked down.
    void belongs(P p, int sheet, size_t from, const Mesh &out) {
        for (size_t i = things.posts.size(); i-- > 0;)
            if (things.posts[i].kind == 1 && simd_distance_squared(things.posts[i].at, p) < 1.2f * 1.2f) {
                if (out.size() > from) things.pieces.push_back({int(i), sheet, from, out.size() - from});
                return;
            }
    }
    bool clearSpot(P p, float r) const {
        if (ground.onRoad(p.x, p.y) || ground.onRoad(p.x + r, p.y) || ground.onRoad(p.x - r, p.y) || ground.onRoad(p.x, p.y + r) || ground.onRoad(p.x, p.y - r)) return false;
        return (ground.coverAt(p.x, p.y) & 31) != Ground::Void;
    }
    template <class Skip>
    void segment(Mesh &out, const Network::Link &l, float side, float a, float b, float wide, V colour, float worn, Skip skip) const {
        auto p = net.on(l, a, side), q = net.on(l, b, side);
        if (skip(p.at.x, p.at.z)) return;
        P n = leftOf(p.dir) * (wide / 2), m = leftOf(q.dir) * (wide / 2);
        patch(out, {p.at.x + n.x, p.at.z + n.y}, {q.at.x + m.x, q.at.z + m.y}, {q.at.x - m.x, q.at.z - m.y}, {p.at.x - n.x, p.at.z - n.y}, p.at.y, q.at.y, colour, worn);
    }
    template <class Skip>
    void across(Mesh &out, const Network::Link &l, float s, float from, float to, float thick, float on, float gap, V colour, float worn, Skip skip) const {
        for (float w = from; w > to; w -= on + gap) {
            float end = std::max(to, w - on);
            for (float a = w; a > end + .02f; a -= 1.5f) {
                float b = std::max(end, a - 1.5f);
                auto p = net.on(l, s - thick / 2, 0), q = net.on(l, s + thick / 2, 0);
                P n = leftOf(p.dir), p0{p.at.x, p.at.z}, q0{q.at.x, q.at.z};
                if (skip(p0.x + n.x * a, p0.y + n.y * a)) continue;
                patch(out, p0 + n * a, q0 + n * a, q0 + n * b, p0 + n * b, p.at.y, q.at.y, colour, worn);
            }
        }
    }
    void patch(Mesh &out, P a, P b, P c, P d, float ya, float yb, V colour, float worn) const {
        auto put = [&](P p, float y) {
            auto h = floor.under(p.x, p.y, y, .35f);
            float top = h.found && h.y > y - .5f ? h.y : y;
            V n = h.found ? h.normal : V{0, 1, 0};
            out.push_back({p.x, top + .012f, p.y, Paint, n.x, n.y, n.z, worn, p.x, p.y, 0, 0, colour.x, colour.y, colour.z, 0});
        };
        put(a, ya); put(b, yb); put(c, yb);
        put(a, ya); put(c, yb); put(d, ya);
    }
    template <class Skip> void arrow(Mesh &out, const Network::Link &l, float side, float s, const bool *move, V colour, Skip skip) const {
        // Local metres: x to the left, y forward. Stem, then a head for each movement.
        auto put = [&](P a, P b, P c, P d) {
            auto w = [&](P q) { auto p = net.on(l, s + q.y, side + q.x); return P{p.at.x, p.at.z}; };
            auto o = net.on(l, s, side);
            if (skip(o.at.x, o.at.z)) return;
            patch(out, w(a), w(b), w(c), w(d), o.at.y, o.at.y, colour, .26f);
        };
        bool ahead = move[0];
        put(P{.075f, -2.2f}, P{.075f, ahead ? 1.1f : .5f}, P{-.075f, ahead ? 1.1f : .5f}, P{-.075f, -2.2f});
        if (ahead) put(P{.34f, 1.1f}, P{0, 2.5f}, P{0, 2.5f}, P{-.34f, 1.1f});
        for (int k = 1; k < 3; ++k)
            if (move[k]) {
                float e = k == 1 ? 1.f : -1.f;
                P a{0, .5f}, b{0, .35f}, c{e * .55f, .75f}, d{e * .55f, .9f}, tip{e * 1.05f, 1.0f}, p{e * .52f, 1.25f}, q{e * .62f, .42f};
                if (e > 0) { put(d, a, b, c); put(p, tip, tip, q); } else { put(a, d, c, b); put(q, tip, tip, p); }
            }
    }
    static bool used(std::vector<P> &made, P p) {
        for (P q : made) if (simd_distance_squared(p, q) < 1.1f * 1.1f) return true;
        made.push_back(p);
        return false;
    }
    template <class Skip> void post(Mesh &out, P p, P travel, int state, bool arrow, float arm, std::vector<P> &made, Skip skip) {
        if (skip(p.x, p.y) || ground.onRoad(p.x, p.y)) return;
        float g = floor.height(p.x, p.y, ground.paving(p.x, p.y) + .3f);
        const size_t from = out.size();
        Builder m(out);
        P right = -leftOf(travel); // seen from the approach
        m.along({p.x, g, p.y}, right); // local x: the driver's right, local z: away from the driver... facing -travel
        bool shared = used(made, p);
        if (!shared) {
            m.paint({.66f, .68f, .69f}, Metal).tube({0, -.1f, 0}, {0, arm > 0 ? 6.1f : 4.35f, 0}, .062f, .05f, 9);
            m.paint({.60f, .62f, .63f}, Satin).box(0, -.02f, 0, .34f, .05f, .34f);
            things.posts.push_back({p, .075f, g - 1, g + 4.3f, 1});
        }
        float turn = shared ? .32f : 0;
        lantern(m, travel, turn, 2.75f, state + Signals::Main, 0, 3);
        if (arrow) lantern(m, travel, turn + .42f, 2.75f, state + Signals::Arrow, 3, 3);
        if (arm > 0 && !shared) {
            m.paint({.66f, .68f, .69f}, Metal);
            m.tube({0, 5.6f, 0}, {arm, 6.05f, 0}, .055f, .04f, 8);
            m.tube({0, 6.1f, 0}, {arm * .5f, 5.86f, 0}, .02f, .02f, 5);
            lantern(m, travel, arm - .25f, 5.05f, state + Signals::Main, 0, 3);
        }
        belongs(p, 1, from, out);
    }
    // A column of lenses in a black housing with hoods and a target board, facing against the travel direction.
    void lantern(Builder &m, P travel, float x, float y, int state, int aspect, int count) const {
        // Local +z of the frame points along the travel direction, so faces look towards -z.
        constexpr float pitch = .30f, r = .10f;
        float h = pitch * count, front = -.16f;
        m.paint({.045f, .047f, .05f}, Satin);
        m.box(x, y - .12f, front + .11f, .46f, h + .24f, .012f);
        m.box(x, y - .02f, front + .19f, .28f, h + .04f, .15f);
        m.paint({.90f, .90f, .88f}, Matte);
        for (float e : {-1.f, 1.f}) m.quad({x + e * .215f + .009f, y - .11f, front + .103f}, {x + e * .215f - .009f, y - .11f, front + .103f}, {x + e * .215f - .009f, y + h + .11f, front + .103f}, {x + e * .215f + .009f, y + h + .11f, front + .103f});
        for (int k = 0; k < count; ++k) {
            float cy = y + pitch * (count - k - .5f); // red on top
            m.kind = Lens; m.param = float(state * 16 + aspect + k); m.colour = {1, 1, 1}; m.aux = 0;
            auto put = [&](float dx, float dy) { m.vertex({x + dx * r, cy + dy * r, front + .098f}, {0, 0, -1}, dx, dy); };
            put(1, -1); put(-1, -1); put(-1, 1); put(1, -1); put(-1, 1); put(1, 1);
            // The hood: a half cylinder over the lens.
            m.paint({.04f, .042f, .045f}, Satin);
            for (int i = 0; i < 7; ++i) {
                float a = pi * (i / 7.f * 1.3f - .15f), b = pi * ((i + 1) / 7.f * 1.3f - .15f), q = r + .012f;
                V p0{x + cosf(a) * q, cy + sinf(a) * q, front + .10f}, p1{x + cosf(b) * q, cy + sinf(b) * q, front + .10f}, z{0, 0, -.17f};
                m.quad(p0, p1, p1 + z, p0 + z);
                m.quad(p1, p0, p0 + z, p1 + z);
            }
        }
    }
    void walkLight(Mesh &out, P p, P look, int state, std::vector<P> &made) {
        float g = floor.height(p.x, p.y, ground.paving(p.x, p.y) + .3f);
        if (ground.onRoad(p.x, p.y)) return;
        const size_t from = out.size();
        Builder m(out);
        P travel = -look; // the lantern faces people on the far side
        m.along({p.x, g, p.y}, -leftOf(travel));
        if (!used(made, p)) {
            m.paint({.66f, .68f, .69f}, Metal).tube({0, -.1f, 0}, {0, 3.1f, 0}, .055f, .055f, 8);
            things.posts.push_back({p, .07f, g - 1, g + 3, 1});
        }
        constexpr float y = 2.2f, front = -.14f;
        m.paint({.045f, .047f, .05f}, Satin).box(0, y, front + .1f, .30f, .60f, .16f);
        for (int k = 0; k < 2; ++k) {
            float cy = y + .15f + .3f * (1 - k);
            m.kind = Lens; m.param = float(state * 16 + 6 + k); m.colour = {1, 1, 1};
            auto put = [&](float dx, float dy) { m.vertex({dx * .115f, cy + dy * .115f, front + .018f}, {0, 0, -1}, dx, dy); };
            put(1, -1); put(-1, -1); put(-1, 1); put(1, -1); put(-1, 1); put(1, 1);
        }
        // Push-button box with its raised arrow.
        m.paint({.93f, .72f, .10f}, Satin).box(0, .92f, -.075f, .10f, .20f, .05f);
        m.paint({.75f, .76f, .77f}, Metal).box(0, .96f, -.105f, .045f, .045f, .02f);
        belongs(p, 1, from, out);
    }
};
} // namespace street
