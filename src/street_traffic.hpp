#pragma once
#include "street_physics.hpp"
#include "street_signals.hpp"
#include <functional>
#include <memory>
#include <map>

namespace street {
// The fleet: machines by class. The meshes in street_vehicles.hpp follow the same order.
enum Class { Sedan, Crossover, Wagon, Ute, Van, Truck, BusClass, Bendy, Trailer, Classes };
inline const std::vector<Machine> &fleet() {
    static const std::vector<Machine> m = [] {
        std::vector<Machine> v(Classes);
        v[Sedan] = car(4.72f, 1.84f, 1.46f, 1520, 135000, 235, 2.78f, .335f, 1.58f);
        v[Crossover] = car(4.60f, 1.86f, 1.62f, 1640, 130000, 240, 2.69f, .355f, 1.60f);
        v[Wagon] = car(4.78f, 1.84f, 1.50f, 1590, 135000, 235, 2.78f, .335f, 1.58f);
        v[Ute] = car(5.36f, 1.90f, 1.80f, 2100, 150000, 480, 3.22f, .39f, 1.60f);
        v[Van] = car(5.25f, 1.96f, 2.02f, 2050, 120000, 400, 3.20f, .35f, 1.66f);
        v[Truck] = car(8.2f, 2.42f, 3.25f, 7800, 180000, 800, 4.5f, .47f, 1.98f);
        v[Truck].cg = 1.1f; v[Truck].grip = .82f; v[Truck].final = 5.2f; v[Truck].rate = 7800 * 18; v[Truck].boxes = {{{0, 1.35f, 0}, {1.21f, .95f, 4.1f}}, {{0, 2.7f, .8f}, {1.2f, .5f, 3.2f}}};
        v[BusClass] = coach(12.5f, 12500, 3.55f, 2.75f);
        v[Bendy] = coach(10.6f, 11500, 2.85f, 2.55f);
        v[Trailer] = coach(7.2f, 6000, 1.0f, 2.2f);
        v[Ute].grip = .94f; v[Van].grip = .92f;
        return v;
    }();
    return m;
}

// Something in the road that is not in the lane lists. patience: seconds before others steer round it.
struct Hazard { P at; P v; float half, length, yaw; int owner; float patience = 2; };

struct Agent {
    int id = 0, type = 0, paint = 0;
    // Where it is on the network: a link and lane, or a movement through a junction.
    int link = -1, lane = 0, turn = -1, next = -1;
    int lastLink = -1, lastLane = 0, lastTurn = -1;
    float s = 0, side = 0, v = 0, a = 0, wait = 0, dwell = 0;
    float round = 0, roundTo = 0; // passing something that stands in the lane: how far aside, and until where
    int roundLink = -1;
    float keen = 1, headway = 1.3f, blocked = 0, horn = 0;
    int signalling = 0; // -1 left, 1 right, 2 hazard lamps
    bool braking = false, wrecked = false;
    Vehicle body;
    Vehicle rear;       // the back half of an articulated bus
    bool joined = false;
    // Buses follow a fixed list of movements.
    int trip = -1;
    size_t leg = 0;
    float wreckedFor = 0;
    bool own = false;           // the player's car on autopilot
    const Machine &machine() const { return *body.machine; }
};

class Traffic {
  public:
    Network &net;
    Signals &signals;
    const Floor &floor;
    std::vector<std::unique_ptr<Agent>> agents;
    std::vector<Hazard> hazards;       // the player's car, people on the road, wrecks
    std::vector<int> walkers;          // people on each signalled crossing, by crossing index
    float reach = 430, density = 1;
    P viewer{0, 0}, look{0, -1};
    const Obstacles *things = nullptr;
    int limit = 260;

    Traffic(Network &n, Signals &s, const Floor &f) : net(n), signals(s), floor(f), dice(2026), onLink(n.links.size()), onTurn(n.turns.size()) {
        walkers.assign(n.crossings.size(), 0);
        for (size_t i = 0; i < n.crossings.size(); ++i) crossingsOf[n.crossings[i].link].push_back(int(i));
    }

    // Share of a day's traffic in each hour, from the shape of metropolitan counts.
    static float share(int weekday, bool holiday, float hour) {
        static const float work[] = {.006f, .004f, .003f, .004f, .010f, .028f, .058f, .079f, .080f, .062f, .056f, .057f, .060f, .060f, .066f, .076f, .080f, .082f, .058f, .038f, .028f, .022f, .017f, .011f};
        static const float rest[] = {.014f, .010f, .007f, .006f, .007f, .012f, .022f, .034f, .048f, .060f, .070f, .076f, .078f, .076f, .073f, .070f, .066f, .062f, .054f, .044f, .036f, .030f, .026f, .019f};
        bool off = holiday || weekday == 0 || weekday == 6;
        const float *t = off ? rest : work;
        int h = int(hour) % 24;
        float u = hour - floorf(hour);
        return (t[h] * (1 - u) + t[(h + 1) % 24] * u) * (holiday || weekday == 0 ? .70f : weekday == 6 ? .82f : 1);
    }
    void clear() { agents.clear(); }
    // Fill the streets around the viewer at once, as they would be at this hour.
    void populate() {
        for (size_t i = 0; i < net.links.size(); ++i) {
            const auto &l = net.links[i];
            if (!eligible(l)) continue;
            auto mid = net.on(l, l.length / 2, 0);
            if (simd_distance(P{mid.at.x, mid.at.z}, viewer) > reach) continue;
            float expect = l.flow * density / 3600 * l.length / std::max(5.f, l.limit / 3.6f * .62f);
            int n = int(expect) + (dice() < expect - floorf(expect));
            for (int k = 0; k < n && int(agents.size()) < limit; ++k) spawn(int(i), dice() * l.length, false);
        }
    }
    void update(float dt) {
        // Think at a steady rate and move every frame.
        clock += dt;
        since += dt;
        if (since > .05f) {
            float t = std::min(since, .12f);
            since = 0;
            index();
            for (auto &a : agents) if (!a->wrecked) think(*a, t);
            recycle();
            supply(t);
        }
        for (auto &a : agents) {
            if (a->wrecked) { settle(*a, dt); continue; }
            if (a->body.dynamic) { wreck(*a); continue; }
            move(*a, dt);
        }
    }
    Agent *add(int type, int link, int lane, float s) {
        auto a = std::make_unique<Agent>();
        a->id = ++serial;
        a->type = type;
        a->link = link;
        a->lane = std::clamp(lane, 0, net.links[size_t(link)].lanes - 1);
        a->s = s;
        a->keen = dice.range(.88f, 1.10f);
        a->headway = dice.range(1.0f, 1.7f);
        a->paint = int(dice() * 65536);
        a->body.machine = &fleet()[size_t(type)];
        a->body.id = a->id;
        a->body.wheels.assign(a->body.machine->hubs.size(), {});
        a->joined = type == Bendy;
        if (a->joined) { a->rear.machine = &fleet()[Trailer]; a->rear.id = -a->id; a->rear.wheels.assign(fleet()[Trailer].hubs.size(), {}); }
        agents.push_back(std::move(a));
        return agents.back().get();
    }
    // Pose of a point ds ahead of the vehicle's middle, across the joins between pieces.
    Network::Pose ahead(const Agent &a, float ds) const {
        float s = a.s + ds;
        if (a.turn >= 0) {
            const auto &t = net.turns[size_t(a.turn)];
            if (s < 0) { const auto &l = net.links[size_t(t.from)]; return net.on(l, l.length + s, net.laneOffset(l, t.la) + a.side); }
            if (s > t.length) { const auto &l = net.links[size_t(t.to)]; return net.on(l, s - t.length, net.laneOffset(l, t.lb) + a.side); }
            auto p = net.through(t, s);
            P n = leftOf(p.dir) * a.side;
            p.at.x += n.x; p.at.z += n.y;
            return p;
        }
        const auto &l = net.links[size_t(a.link)];
        float side = net.laneOffset(l, a.lane) + a.side;
        if (s > l.length && a.next >= 0) {
            const auto &t = net.turns[size_t(a.next)];
            float u = s - l.length;
            if (u < t.length) return net.through(t, u);
            const auto &m = net.links[size_t(t.to)];
            return net.on(m, u - t.length, net.laneOffset(m, t.lb));
        }
        if (s < 0 && a.lastTurn >= 0) {
            const auto &t = net.turns[size_t(a.lastTurn)];
            float u = t.length + s;
            if (u > 0) return net.through(t, u);
            const auto &m = net.links[size_t(t.from)];
            return net.on(m, m.length + u, net.laneOffset(m, t.la));
        }
        auto p = net.on(l, s, side);
        if (s < 0) { p.at.x += p.dir.x * s; p.at.z += p.dir.y * s; }
        if (s > l.length) { p.at.x += p.dir.x * (s - l.length); p.at.z += p.dir.y * (s - l.length); }
        return p;
    }
    // Force a new destination, for buses with a set route.
    std::function<int(Agent &)> choose;         // next movement for a bus, or -1
    std::function<float(Agent &, float)> hold;  // extra stopping distance ahead for a bus at its stop
    std::function<int(Agent &)> keepTo;         // lane a bus needs for its next stop, or -1
    bool sees(P p) const { return visible(p); }
    void settleIn(Agent &a) { pose(a, 1 / 60.f); }

  private:
    Dice dice;
    int serial = 0;
    double clock = 0;
    float since = 0, budget = 0;
    std::vector<std::vector<Agent *>> onLink, onTurn;
    std::vector<int> usedLinks, usedTurns;
    std::map<int, std::vector<int>> crossingsOf;

    static bool eligible(const Network::Link &l) { return !(l.flags & (Network::BusOnly | Network::Tunnel)) && l.length > 7; }
    void index() {
        for (int k : usedLinks) onLink[size_t(k)].clear();
        for (int k : usedTurns) onTurn[size_t(k)].clear();
        usedLinks.clear();
        usedTurns.clear();
        for (auto &a : agents) {
            if (a->wrecked) continue;
            if (a->turn >= 0) { if (onTurn[size_t(a->turn)].empty()) usedTurns.push_back(a->turn); onTurn[size_t(a->turn)].push_back(a.get()); }
            else { if (onLink[size_t(a->link)].empty()) usedLinks.push_back(a->link); onLink[size_t(a->link)].push_back(a.get()); }
        }
    }
    static float reachOf(const Agent &a) { return a.joined ? 9.2f : a.machine().length / 2; }
    struct Lead { float gap = 1e4f, v = 0; };
    // The nearest vehicle ahead in one lane of a link.
    Lead first(int link, int lane, float from, const Agent *self) const {
        Lead r;
        for (auto *b : onLink[size_t(link)]) {
            if (b == self || b->s <= from) continue;
            bool same = b->lane == lane || (fabsf(b->side) > .8f && abs(b->lane - lane) == 1 && (b->side > 0) == (b->lane > lane));
            if (!same) continue;
            float g = b->s - from - reachOf(*b) - (b->joined ? 5.2f : 0);
            if (g < r.gap) r = {g, b->v};
        }
        return r;
    }
    static float idm(float v, float want, float gap, float dv, float headway, float accel) {
        float brake = 2.3f, s = 2.1f + std::max(0.f, v * headway + v * dv / (2 * sqrtf(accel * brake)));
        float free = want > .1f ? powf(v / want, 4) : 1;
        return accel * (1 - free - (s / std::max(gap, .15f)) * (s / std::max(gap, .15f)));
    }
    void think(Agent &a, float dt) {
        const auto &l = net.links[size_t(a.link)];
        bool heavy = a.type >= Truck;
        float accel = heavy ? 1.05f : 1.9f * a.keen, nose = reachOf(a), want, remain, gap = 1e4f, lead = 0;
        auto see = [&](float g, float v) { if (g < gap) { gap = g; lead = v; } };
        if (a.next < 0 && a.turn < 0) pick(a);
        const Network::Turn *t = a.turn >= 0 ? &net.turns[size_t(a.turn)] : a.next >= 0 ? &net.turns[size_t(a.next)] : nullptr;
        float corner = t ? cornerSpeed(*t) : 4;
        if (a.turn >= 0) {
            want = std::min(corner, net.links[size_t(t->to)].limit / 3.6f * a.keen);
            remain = t->length - a.s;
            for (auto *b : onTurn[size_t(a.turn)]) if (b != &a && b->s > a.s) see(b->s - a.s - nose - reachOf(*b), b->v);
            Lead f = first(t->to, t->lb, -1, &a);
            see(remain + f.gap - nose, f.v);
            beyond(a, net.links[size_t(t->to)], remain, nose, see);
            // Give way to people who are already on the crossing being turned across.
            if (t->kind != Network::Through && remain > nose) {
                float d = people(t->to, true);
                if (d < 1e3f) see(remain + d - nose - 1.2f, 0);
            }
        } else {
            want = std::min(l.limit / 3.6f * (l.flags & Network::Service ? .55f : .97f) * a.keen, heavy ? 24.f : 40.f);
            // Slow for a bend in the street itself.
            auto p = net.on(l, a.s + 6 + a.v, 0), q = net.on(l, a.s, 0);
            float bend = 1 - simd_dot(p.dir, q.dir);
            if (bend > .02f) want = std::min(want, std::max(4.f, 3.4f / sqrtf(bend)));
            Lead f = first(a.link, a.lane, a.s, &a);
            see(f.gap - nose, f.v);
            remain = l.length - a.s;
            float line = l.stop - a.s - nose;
            if (t) {
                // Slow into the turn, look past it, and obey whatever controls the end of the street.
                if (corner < want) want = std::min(want, sqrtf(corner * corner + 2 * 1.7f * std::max(0.f, remain - 2)));
                for (auto *b : onTurn[size_t(a.next)]) see(remain + b->s - reachOf(*b) - nose, b->v);
                Lead g = first(t->to, t->lb, -1, &a);
                see(remain + t->length + g.gap - nose, g.v);
                beyond(a, net.links[size_t(t->to)], remain + t->length, nose, see);
                if (line > -2.5f && !clearToGo(a, l, *t, line)) see(std::max(.05f, line), 0);
                zip(a, *t, remain, see);
                if (a.trip < 0 && a.lane != t->la && remain < 9 + a.v * 1.2f && line > 0 && serves(l, a.lane)) {
                    // Wait a moment for a gap, then take a way out that this lane does have.
                    see(std::max(.3f, line), 0);
                    if (a.v < .5f && (a.wait += dt) > 2.5f) { a.wait = 0; pick(a, true); }
                }
            } else see(std::max(.05f, line), 0);
            // Mid-block crossings are signals part-way along.
            if (l.signal >= 0 && signals.list[size_t(l.signal)].midblock && line > -1 && !go(signals.at(l.signal, l.approach, Signals::Main), a.v, line)) see(std::max(.05f, line), 0);
        }
        if (a.trip >= 0 && hold) { float d = hold(a, dt); if (d < 1e3f) see(std::max(.02f, d), 0); }
        // Anything else in the way: the player, a wreck, somebody on foot.
        auto here = ahead(a, 0);
        P at{here.at.x, here.at.z};
        if (a.round != 0 && (a.link != a.roundLink || a.turn >= 0 || a.s > a.roundTo)) { a.round = 0; a.dwell = 2; }
        if (a.round != 0) want = std::min(want, 4.2f);
        bool pass = false;
        struct { float far, across, wide, deep, patience; } block{};
        for (auto &h : hazards) {
            if (h.owner == a.id) continue;
            P d = h.at - at;
            float far = simd_dot(d, here.dir);
            if (far < 0 || far > 42) continue;
            auto there = ahead(a, std::min(far, 40.f));
            P e = h.at - P{there.at.x, there.at.z};
            float turned = fabsf(sinf(h.yaw - yawOf(there.dir)));
            float wide = h.half * (1 - turned) + h.length / 2 * turned, deep = h.length / 2 * (1 - turned) + h.half * turned;
            // By the time it gets there it will have moved over, or back into its lane.
            float across = simd_dot(e, leftOf(there.dir)), space = far - nose - deep, swing = std::max(0.f, space) * .5f;
            float drift = std::clamp(a.round - a.side, -swing, swing), room = wide + a.machine().width / 2;
            if (fabsf(across - drift) > room + (a.round != 0 ? .2f : .30f)) continue;
            float moving = std::max(0.f, simd_dot(h.v, there.dir));
            bool standing = simd_length(h.v) < .4f;
            see(standing && a.round == 0 ? space - 4.2f : space, moving); // leave enough road to steer round it
            if (standing && space < 13) { pass = true; block = {far, across + a.side, wide, deep, h.patience}; }
        }
        gap = std::max(.05f, gap);
        float g = idm(a.v, want, gap, a.v - lead, a.headway, accel);
        a.a = std::clamp(g, -7.5f, accel);
        a.braking = a.a < -.6f || (a.v < .3f && gap < 6);
        a.blocked = a.v < .3f && gap < 7 ? a.blocked + dt : 0;
        if (pass && a.turn < 0 && a.round == 0 && a.blocked > block.patience + float(a.id % 3)) goRound(a, l, block.far, block.across, block.wide, block.deep, nose);
        if (a.turn < 0 && a.round == 0) changeLanes(a, l, t, gap, lead, want, dt);
        int turnWay = t ? t->kind == Network::LeftTurn ? -1 : t->kind == Network::RightTurn ? 1 : 0 : 0;
        a.signalling = a.turn >= 0 ? turnWay : remain < 45 + a.v * 2 && turnWay ? turnWay : a.round != 0 ? (a.round < 0 ? 1 : -1) : fabsf(a.side) > .5f ? (a.side > 0 ? -1 : 1) * (a.side * a.dwell > 0 ? 1 : 1) : 0;
    }
    // Some blocks are only a few cars long, so watch the next set of lights as well.
    template <class See> void beyond(const Agent &a, const Network::Link &l, float before, float nose, See see) const {
        if (l.signal < 0) return;
        float line = before + l.stop - nose;
        if (line < 70 && line > 0 && !go(signals.at(l.signal, l.approach, Signals::Main), a.v, line)) see(line, 0);
    }
    bool serves(const Network::Link &l, int lane) const {
        for (int t : l.out) if (net.turns[size_t(t)].la == lane && open(net.turns[size_t(t)])) return true;
        return false;
    }
    // Where two streams join without signals, whoever is closer goes first, like a zip.
    template <class See> void zip(const Agent &a, const Network::Turn &t, float remain, See see) const {
        if (remain > 90 || net.links[size_t(t.from)].signal >= 0) return;
        for (int k : t.conflicts) {
            const auto &o = net.turns[size_t(k)];
            if (o.to != t.to || o.lb != t.lb || net.links[size_t(o.from)].signal >= 0) continue;
            const auto &from = net.links[size_t(o.from)];
            if (from.yields && !net.links[size_t(t.from)].yields && !(from.flags & Network::Motorway)) continue;
            float mine = remain + t.length;
            for (auto *b : onTurn[size_t(k)]) { float d = o.length - b->s; if (d < mine) see(mine - d - reachOf(a) - reachOf(*b), b->v); }
            for (auto *b : onLink[size_t(o.from)]) {
                if (b->next != k) continue;
                float d = from.length - b->s + o.length;
                if (d < mine - .5f || (fabsf(d - mine) <= .5f && b->id < a.id)) see(std::max(.4f, mine - d - reachOf(a) - reachOf(*b)), b->v);
            }
        }
    }
    float cornerSpeed(const Network::Turn &t) const {
        if (t.kind == Network::Through) return fabsf(t.angle) < .3f ? 30 : 11;
        float radius = t.length / std::max(.4f, fabsf(t.angle));
        return std::clamp(sqrtf(2.4f * radius), t.kind == Network::Around ? 2.5f : 4.f, 14.f);
    }
    static bool go(float state, float v, float line) {
        if (state < .5f) return true;
        if (state < 1.5f) return v * v / (2 * 3.1f) > line; // too close to stop for an amber
        return false;
    }
    // Distance beyond the start (or before the end) of a link to somebody on its crossing.
    float people(int link, bool entering) const {
        auto it = crossingsOf.find(link);
        float best = 1e4f;
        if (it != crossingsOf.end())
            for (int c : it->second) if (walkers[size_t(c)] > 0) {
                float s = net.crossings[size_t(c)].s;
                best = std::min(best, entering ? s : net.links[size_t(link)].length - s);
            }
        return best < 22 ? best : 1e4f;
    }
    bool clearToGo(Agent &a, const Network::Link &l, const Network::Turn &t, float line) {
        bool signalled = l.signal >= 0 && !signals.list[size_t(l.signal)].midblock;
        float main = signalled ? signals.at(l.signal, l.approach, Signals::Main) : 0, arrow = signalled ? signals.at(l.signal, l.approach, Signals::Arrow) : 3;
        if (signalled && !go(main, a.v, line)) return false;
        if (line > -.5f && people(a.link, false) < 1e3f) return false; // somebody is still crossing in front
        // Keep the junction clear when the far side is full.
        for (auto *b : onLink[size_t(t.to)])
            if (b->lane == t.lb && b->s - reachOf(*b) < reachOf(a) * 2 + 1.5f && b->v < 1.2f && line > -.5f) return false;
        if (signalled && t.kind == Network::Through) return true;
        if (signalled && t.kind == Network::RightTurn && arrow < .5f) return true;
        bool yields = l.yields || t.kind == Network::RightTurn || t.kind == Network::Around || (t.kind == Network::LeftTurn && l.yields);
        if (!signalled && l.yields && line > 1.5f && a.v > 5 && !(l.flags & Network::Motorway)) return false; // slow down and look first
        if (!yields && !signalled) return true;
        a.wait = a.v < .5f ? a.wait + .05f : 0;
        float patience = std::clamp(4.6f - a.wait * .13f, .9f, 4.6f), cross = (t.length + reachOf(a)) / std::max(5.f, a.v + 2.5f);
        for (int k : t.conflicts) {
            const auto &o = net.turns[size_t(k)];
            const auto &from = net.links[size_t(o.from)];
            if (!signalled && o.to == t.to && o.lb == t.lb && (l.flags & Network::Motorway)) continue; // merges zip instead
            bool first = signalled ? o.kind == Network::Through || (o.kind == Network::LeftTurn && t.kind == Network::RightTurn) : (!from.yields && l.yields) || (from.yields == l.yields && o.kind == Network::Through && t.kind != Network::Through);
            if (!onTurn[size_t(k)].empty()) {
                for (auto *b : onTurn[size_t(k)]) if (b->s < o.length * .8f && (first || b->v > .5f || b->s > 2)) return false;
            }
            if (!first) continue;
            if (signalled && from.signal >= 0 && signals.at(from.signal, from.approach, Signals::Main) > 1.5f) continue;
            for (auto *b : onLink[size_t(o.from)]) {
                if (b->next != k) continue;
                float d = from.length - b->s;
                if (d < 4 && b->v < .4f) continue; // it is waiting too
                if (d / std::max(b->v, 3.f) < cross + patience - 1.6f) return false;
            }
        }
        for (auto &h : hazards) if (h.owner == 0) { // the player has the same rights as anybody
            P d = h.at - net.joints[size_t(t.joint)].at;
            float v = simd_length(h.v);
            if (v > 2 && simd_dot(d, h.v) < 0 && simd_length(d) / v < cross + 1.5f && simd_length(d) < 60) return false;
        }
        return true;
    }
    void pick(Agent &a, bool here = false) {
        a.next = -1;
        if (a.trip >= 0 && choose) { a.next = choose(a); return; }
        const auto &l = net.links[size_t(a.link)];
        // Close to the junction only the movements of this lane are still open.
        if (l.length - a.s < 45 || l.lanes == 1) here = true;
        bool served = false;
        for (int t : l.out) served |= net.turns[size_t(t)].la == a.lane && open(net.turns[size_t(t)]);
        here &= served;
        float total = 0;
        static thread_local std::vector<float> weight;
        weight.assign(l.out.size(), 0);
        for (size_t i = 0; i < l.out.size(); ++i) {
            const auto &t = net.turns[size_t(l.out[i])];
            const auto &to = net.links[size_t(t.to)];
            if (!open(t) || (t.kind == Network::Around && l.out.size() > 1) || (here && t.la != a.lane)) continue;
            float w = float(to.flow) + 30;
            if (t.kind == Network::Through) w *= 2.6f;
            if (to.flags & Network::Service) w *= .15f;
            if (t.la == a.lane) w *= 1.8f; else if (abs(t.la - a.lane) > 1 && l.length - a.s < 60) w *= .1f;
            if (net.links[size_t(t.to)].out.empty() && simd_distance(net.joints[size_t(to.b)].at, viewer) < reach * .8f) w *= .02f;
            total += weight[i] = w;
        }
        float at = dice() * total;
        for (size_t i = 0; i < l.out.size(); ++i) if (weight[i] > 0 && (at -= weight[i]) <= 0) { a.next = l.out[i]; return; }
        for (int t : l.out) if (open(net.turns[size_t(t)])) { a.next = t; return; }
    }
    // A movement leads somewhere if its street has a way on, or leaves the map far from the viewer.
    bool open(const Network::Turn &t) const {
        const auto &to = net.links[size_t(t.to)];
        if (!eligible(to)) return false;
        for (int k : to.out) if (eligible(net.links[size_t(net.turns[size_t(k)].to)])) return true;
        return simd_distance(net.joints[size_t(to.b)].at, viewer) > reach * .9f;
    }
    void changeLanes(Agent &a, const Network::Link &l, const Network::Turn *t, float gap, float lead, float want, float dt) {
        a.dwell = std::max(0.f, a.dwell - dt);
        if (l.lanes < 2 || fabsf(a.side) > .15f || a.dwell > 0 || a.v < .8f) return;
        float remain = l.stop - a.s;
        int target = a.lane;
        int kerb = a.trip >= 0 && keepTo ? keepTo(a) : -1, want_ = kerb >= 0 ? kerb : t ? t->la : a.lane;
        bool must = want_ != a.lane;
        if (must) target += want_ > a.lane ? 1 : -1;
        else if (gap < 26 && lead < want * .55f && remain > 90 && a.type < BusClass) {
            for (int k : {a.lane + 1, a.lane - 1}) {
                if (k < 0 || k >= l.lanes) continue;
                Lead f = first(a.link, k, a.s, &a);
                if (f.gap > gap + 14 || f.v > lead + 3) { target = k; break; }
            }
        }
        if (target == a.lane) return;
        for (auto *b : onLink[size_t(a.link)]) {
            if (b == &a || (b->lane != target)) continue;
            float d = b->s - a.s, room = reachOf(a) + reachOf(*b) + (must ? 1.6f : 4);
            float back = d < 0 ? std::max(0.f, (b->v - a.v)) * 1.6f : std::max(0.f, (a.v - b->v)) * 1.4f;
            if (fabsf(d) < room + back) return;
        }
        a.side = net.laneOffset(l, a.lane) - net.laneOffset(l, target);
        a.lane = target;
        a.dwell = 4;
    }
    // Steer past something that stands in the lane, between the kerbs, once there is nobody to meet.
    void goRound(Agent &a, const Network::Link &l, float far, float across, float wide, float deep, float nose) {
        float half = a.machine().width / 2, lane = net.laneOffset(l, a.lane), span = far + deep + nose + 2;
        if (a.s + span + 4 > l.length) return;
        // A queue at a red light is not an obstacle.
        if (l.signal >= 0 && l.stop - a.s < 110 && l.stop > a.s && signals.at(l.signal, l.approach, Signals::Main) > .5f) return;
        for (float way : {-1.f, 1.f}) { // on its right if possible
            float to = across + way * (wide + half + .5f), middle = lane + to;
            if (fabsf(middle) + half > l.width / 2 - .1f) continue;
            bool clear = true;
            for (auto *b : onLink[size_t(a.link)]) {
                float d = b->s - a.s, r = reachOf(*b);
                if (b == &a || fabsf(net.laneOffset(l, b->lane) + b->side - middle) > half + b->machine().width / 2 + .3f) continue;
                if (d + r > -nose - 2 - std::max(0.f, b->v - 2) * 2.4f && d - r < span) { clear = false; break; }
            }
            if (clear && l.twin >= 0 && middle - half < .2f) {
                const auto &m = net.links[size_t(l.twin)];
                for (auto *b : onLink[size_t(l.twin)]) {
                    float d = l.length - b->s - a.s;
                    if (d > -8 && d < span + 14 + (b->v + 2) * span / 3.4f && fabsf(net.laneOffset(m, b->lane) + b->side + middle) < half + b->machine().width / 2 + .3f) { clear = false; break; }
                }
            }
            if (!clear) continue;
            a.round = to;
            a.roundTo = a.s + span;
            a.roundLink = a.link;
            return;
        }
    }
    void move(Agent &a, float dt) {
        a.v = std::max(0.f, a.v + a.a * dt);
        if (a.v < .04f && a.a <= 0) a.v = 0;
        a.s += a.v * dt;
        // With too little road left to steer into, shuffle across instead of standing there for good.
        float ease = dt * (a.round != 0 ? std::max(a.v * .5f, a.blocked > 5 ? .3f : 0.f) : std::clamp(a.v * .16f, .25f, 1.5f));
        a.side += std::clamp(a.round - a.side, -ease, ease);
        if (a.turn < 0) {
            const auto &l = net.links[size_t(a.link)];
            if (a.s >= l.length) {
                if (a.next < 0) { a.s = l.length; a.v = 0; }
                else {
                    a.lastLink = a.link; a.lastLane = a.lane; a.s -= l.length; a.turn = a.next; a.next = -1;
                    const auto &t = net.turns[size_t(a.turn)];
                    a.side += net.laneOffset(l, a.lane) - net.laneOffset(l, t.la);
                    a.wait = 0;
                }
            }
        } else {
            const auto &t = net.turns[size_t(a.turn)];
            if (a.s >= t.length) {
                a.s -= t.length;
                a.link = t.to; a.lane = t.lb; a.lastTurn = a.turn; a.turn = -1; a.next = -1;
                ++a.leg;
            }
        }
        pose(a, dt);
    }
    void pose(Agent &a, float dt) {
        const Machine &m = a.machine();
        float f = -m.hubs.front().at.z, b = m.hubs.back().at.z;
        auto front = ahead(a, f), back = ahead(a, -b);
        P fp{front.at.x, front.at.z}, bp{back.at.x, back.at.z}, d = simd_normalize(fp - bp + P{1e-5f, 0});
        bool close = simd_distance_squared(fp, viewer) < 170 * 170;
        float yf = front.at.y, yb = back.at.y, tilt = 0;
        // The drawn road, unless a turn cuts across a gap between two bridges.
        auto road = [&](P at, float guide) {
            auto h = floor.under(at.x, at.y, guide + .3f);
            return h.found && h.y > guide - .8f ? h.y : guide;
        };
        if (close) {
            yf = road(fp, yf);
            yb = road(bp, yb);
            P n = leftOf(d) * (m.width * .4f);
            tilt = (road(fp + n, yf) - road(fp - n, yf)) / (m.width * .8f);
        }
        float base = f + b, yaw = yawOf(d), pitch = atanf((yf - yb) / base) + std::clamp(-a.a * .0045f, -.02f, .03f);
        P c = bp + d * b;
        V ground{c.x, yb + (yf - yb) * b / base, c.y};
        V old = a.body.p;
        bool fresh = simd_length_squared(a.body.v) == 0 && old.x == 0 && old.z == 0;
        a.body.q = Quat::pose(yaw, pitch, atanf(tilt));
        a.body.p = ground + a.body.q.turn(V{0, m.cg, 0});
        P h = heading(yaw);
        a.body.v = fresh ? V{h.x * a.v, 0, h.y * a.v} : V{h.x * a.v, (a.body.p.y - old.y) / std::max(dt, 1e-3f) * .2f, h.y * a.v};
        a.body.w = V{0, 0, 0};
        a.body.travelled += a.v * dt;
        // Wheels follow the path of the front axle.
        P steer = front.dir;
        a.body.wheelAngle = std::clamp(remainderf(yawOf(steer) - yaw, 2 * pi) * 1.15f, -.7f, .7f);
        for (size_t i = 0; i < a.body.wheels.size(); ++i) {
            a.body.wheels[i].angle = fmodf(a.body.wheels[i].angle + a.v * dt / m.hubs[i].radius, 2 * pi);
            a.body.wheels[i].spin = a.v / m.hubs[i].radius;
        }
        if (a.joined) {
            // The trailer hangs from the turntable and follows its own axle.
            const Machine &r = fleet()[Trailer];
            float joint = m.length / 2 + .15f, axle = joint + r.length / 2 + r.hubs.back().at.z;
            auto tail = ahead(a, -axle);
            P j = c - d * joint, e{tail.at.x, tail.at.z}, k = simd_normalize(j - e + P{1e-5f, 0});
            float yt = close ? road(e, tail.at.y) : tail.at.y, yj = ground.y - joint * (yf - yb) / base;
            float len = simd_distance(j, e);
            P mid = j - k * (r.length / 2);
            a.rear.q = Quat::pose(yawOf(k), atanf((yj - yt) / std::max(1.f, len)));
            a.rear.p = V{mid.x, yj + (yt - yj) * (r.length / 2) / std::max(1.f, len), mid.y} + a.rear.q.turn(V{0, r.cg, 0});
            a.rear.v = V{k.x * a.v, 0, k.y * a.v};
            a.rear.travelled = a.body.travelled;
            for (size_t i = 0; i < a.rear.wheels.size(); ++i) a.rear.wheels[i].angle = a.body.wheels.back().angle;
        }
    }
    // A collision has knocked it off its rails: physics owns it now and the driver brakes to a stop.
    void wreck(Agent &a) {
        a.wrecked = true;
        a.signalling = 2;
        a.trip = -1;
        a.body.manualBrake = true;
        for (size_t i = 0; i < a.body.wheels.size(); ++i) a.body.wheels[i].spin = a.v / a.machine().hubs[i].radius;
    }
    void settle(Agent &a, float dt) {
        a.wreckedFor += dt;
        a.body.brakeAsk = a.wreckedFor > .35f ? .8f : 0; // reaction time
        a.body.pedal = 0;
        a.braking = a.wreckedFor > .35f;
        a.v = simd_length(a.body.v);
        a.signalling = 2;
    }
    bool visible(P p) const {
        P d = p - viewer;
        float l = simd_length(d);
        if (l < 12) return true;
        if (simd_dot(d / l, look) < .25f) return l < 60;
        return !things || things->ray(viewer, d / l, l, 3) > l - 3 ? l < reach * .95f : false;
    }
    void recycle() {
        std::erase_if(agents, [&](const std::unique_ptr<Agent> &a) {
            P p{a->body.p.x, a->body.p.z};
            float d = simd_distance(p, viewer);
            if (a->trip >= 0 || a->own) return false; // the timetable retires its own buses
            if (d > reach + 90) return true;
            if (a->wrecked) return a->wreckedFor > 45 && a->v < .5f && !visible(p);
            const auto &l = net.links[size_t(a->link)];
            bool stuck = a->turn < 0 && a->next < 0 && l.length - a->s < reachOf(*a) + 4;
            return (stuck || a->blocked > 90) && (d > 90 || !visible(p));
        });
    }
    void supply(float dt) {
        // Keep the number of vehicles near what the counts imply for this hour.
        if ((budget += dt) < .2f) return;
        budget = 0;
        if (simd_distance(ringAt, viewer) > 50 || fabsf(ringDensity - density) > .1f * density) {
            ring.clear();
            expected = 0;
            ringAt = viewer;
            ringDensity = density;
            for (size_t i = 0; i < net.links.size(); ++i) {
                const auto &l = net.links[i];
                if (!eligible(l)) continue;
                auto mid = net.on(l, l.length / 2, 0);
                float d = simd_distance(P{mid.at.x, mid.at.z}, viewer);
                if (d > reach) continue;
                float n = l.flow * density / 3600 * l.length / std::max(5.f, l.limit / 3.6f * .62f);
                expected += n;
                if (d > reach * .42f) ring.push_back({int(i), n});
            }
        }
        int cars = 0;
        for (auto &a : agents) cars += a->trip < 0;
        for (int k = 0; k < 4 && cars < std::min(float(limit), expected); ++k, ++cars) {
            float total = 0;
            for (auto &r : ring) total += r.second;
            float at = dice() * total;
            for (auto &r : ring) if ((at -= r.second) <= 0) { spawn(r.first, dice() * net.links[size_t(r.first)].length, true); break; }
        }
    }
    std::vector<std::pair<int, float>> ring;
    P ringAt{1e9f, 0};
    float expected = 0, ringDensity = 0;

    void spawn(int link, float s, bool hidden) {
        const auto &l = net.links[size_t(link)];
        int lane = dice.below(l.lanes);
        auto q = net.on(l, s, net.laneOffset(l, lane));
        P p{q.at.x, q.at.z};
        if (hidden && visible(p)) return;
        for (auto &a : agents) if (simd_distance_squared(P{a->body.p.x, a->body.p.z}, p) < 11 * 11) return;
        for (auto &h : hazards) if (simd_distance_squared(h.at, p) < 12 * 12) return;
        float r = dice();
        int type = r < .33f ? Sedan : r < .62f ? Crossover : r < .74f ? Wagon : r < .87f ? Ute : r < .95f ? Van : l.rank >= 2 ? int(Truck) : int(Van);
        Agent *a = add(type, link, lane, s);
        a->v = std::min(l.limit / 3.6f * .6f, 11.f);
        pose(*a, .01f);
    }
};
} // namespace street
