// Physics, signals, traffic, buses, people and the way in and out of the car, without a window.
#include "../src/street_play.hpp"
#include "../src/street_sound.hpp"
#include "../src/street_trees.hpp"
#include <cassert>
#include <cstdio>

using namespace street;

static constexpr double day = 1797868800.; // 22 December 2026, midnight in Perth
static constexpr float step = 1 / 240.f;

// A level or sloping test track with nothing on it.
struct Track {
    Mesh mesh;
    Floor floor;
    Obstacles things;
    Physics physics;
    explicit Track(float slope = 0) {
        auto put = [&](float x, float z) { mesh.push_back({x, slope * -z, z, Earth, 0, 1, 0, 1}); };
        for (float x = -800; x < 800; x += 100)
            for (float z = -800; z < 800; z += 100) { put(x, z); put(x + 100, z + 100); put(x + 100, z); put(x, z); put(x, z + 100); put(x + 100, z + 100); }
        floor.build(mesh.data(), mesh.size(), -800, -800, 800, 800, [](const Vert *) { return true; });
        physics.floor = &floor;
        physics.things = &things;
    }
    void run(std::vector<Vehicle *> all, float seconds) { for (float t = 0; t < seconds; t += step) physics.step(all); }
};

static void checkPhysics() {
    const Machine sedan = car(4.62f, 1.84f, 1.46f, 1520, 135000, 235, 2.72f, .335f, 1.58f);
    auto moving = [](Vehicle &c, float v) { c.wake(); c.v = c.forward() * v; for (auto &w : c.wheels) w.spin = v / .335f; };
    {
        Track t;
        t.things.finish(-800, -800, 800, 800);
        Vehicle c;
        c.place(sedan, {0, 0, 700}, 0);
        c.wake();
        t.run({&c}, 1);
        assert(simd_length(c.v) < .02f && fabsf(c.q.roll()) < .01f);
        c.pedal = 1;
        float to100 = 0;
        for (; c.speed() < 27.78f && to100 < 20; to100 += step) t.run({&c}, step / 2);
        assert(to100 > 7 && to100 < 11);
        V from = c.p;
        c.pedal = -1;
        for (float s = 0; c.speed() > .3f && s < 10; s += step) t.run({&c}, step / 2);
        float stopping = simd_distance(from, c.p);
        assert(stopping > 34 && stopping < 50 && fabsf(c.p.x) < 1);
        printf("0-100 km/h in %.1f s, 100-0 in %.1f m\n", to100, stopping);
    }
    {
        Track hill(.12f);
        hill.things.finish(-800, -800, 800, 800);
        Vehicle c;
        c.place(sedan, {0, 0, 0}, 0, atanf(.12f));
        c.wake();
        hill.run({&c}, 10);
        assert(simd_length(P{c.p.x, c.p.z}) < .3f); // parked cars stay put on a one-in-eight street
    }
    {
        Track t;
        t.things.walls.push_back({{-10, -50}, {10, -50}, -1, 10});
        t.things.posts.push_back({{30, -50}, .1f, -1, 5, 1});
        t.things.finish(-800, -800, 800, 800);
        Vehicle wall, post;
        wall.place(sedan, {0, 0, -20}, 0);
        moving(wall, 13.9f);
        t.run({&wall}, 3);
        assert(wall.p.z > -50 && simd_length(wall.v) < 1 && !wall.dents.empty() && wall.health < .95f);
        assert(wall.q.turn(V{0, 1, 0}).y > .9f && !t.physics.crashes.empty());
        post.place(sedan, {30, 0, -20}, 0);
        moving(post, 13.9f);
        t.run({&post}, 3);
        assert(t.things.posts[0].kind < 0 && post.speed() > 4 && post.speed() < 13.f); // it gave way
        assert(!post.dents.empty());
        // A car that meets a bus broadside barely moves it.
        const Machine coach_ = coach(12.5f, 12500, 3.6f, 2.7f);
        Vehicle a, bus;
        a.place(sedan, {200, 0, 0}, 0);
        moving(a, 15);
        bus.place(coach_, {200, 0, -20}, pi / 2);
        bus.wake();
        t.run({&a, &bus}, 3);
        assert(simd_length(a.v) < 6 && simd_length(bus.v) < 2 && bus.q.turn(V{0, 1, 0}).y > .97f);
    }
}

static void checkMesh(const char *name, const Mesh &m) {
    assert(!m.empty() && m.size() % 3 == 0);
    size_t bad = 0;
    for (auto &v : m) {
        float n = v.nx * v.nx + v.ny * v.ny + v.nz * v.nz;
        bad += !(fabsf(v.x) < 4500 && fabsf(v.z) < 4500 && v.y > -30 && v.y < 420 && fabsf(n - 1) < .02f && std::isfinite(v.u) && std::isfinite(v.v));
    }
    printf("%-8s %zu triangles, %zu bad vertices\n", name, m.size() / 3, bad);
    assert(!bad);
}

static void checkSignals(Scene &s) {
    size_t junctions = 0, midblock = 0;
    for (auto &q : s.signals.list) (q.midblock ? midblock : junctions)++;
    assert(junctions > 160 && midblock > 35);
    for (double t = 0; t < 400; t += .37) {
        s.signals.update(t);
        for (auto &q : s.signals.list)
            for (size_t a = 0; a < q.in.size(); ++a)
                for (size_t b = a + 1; b < q.in.size(); ++b)
                    if (q.in[a].stage != q.in[b].stage)
                        assert(s.signals.state[size_t(q.base) + a * 4] > 1.5f || s.signals.state[size_t(q.base) + b * 4] > 1.5f);
    }
    printf("%zu signalised junctions and %zu crossings, no conflicting greens\n", junctions, midblock);
}

static void checkTraffic(Scene &s) {
    for (P where : {P{100, -700}, P{-300, 1400}, P{-1100, -900}}) {
        Traffic t(s.network, s.signals, s.floor);
        t.viewer = where;
        t.density = Traffic::share(2, false, 8.2f);
        t.populate();
        std::map<int, std::pair<int, int>> before;
        int entered = 0, onRed = 0, samples = 0;
        double speed = 0;
        for (int i = 0; i < 30 * 150; ++i) {
            s.signals.update(8 * 3600 + i / 30.);
            before.clear();
            for (auto &a : t.agents) before[a->id] = {a->turn, a->link};
            t.update(1 / 30.f);
            for (auto &a : t.agents) {
                auto it = before.find(a->id);
                if (it == before.end() || it->second.first >= 0 || a->turn < 0) continue;
                ++entered;
                auto &l = s.network.links[size_t(it->second.second)];
                onRed += l.signal >= 0 && !s.signals.list[size_t(l.signal)].midblock && s.signals.at(l.signal, l.approach, Signals::Main) > 1.5f && s.signals.at(l.signal, l.approach, Signals::Arrow) > 1.5f;
            }
            if (i % 30 == 0) for (auto &a : t.agents) { speed += a->v; ++samples; }
        }
        int stuck = 0;
        for (auto &a : t.agents) stuck += a->blocked > 60;
        float mean = float(speed / samples * 3.6);
        printf("traffic at %.0f, %.0f: %zu vehicles, %.0f km/h, %d of %d ran a red, %d stuck\n", where.x, where.y, t.agents.size(), mean, onRed, entered, stuck);
        assert(t.agents.size() > 60 && mean > 8 && mean < 45 && entered > 300 && onRed <= entered / 200 && stuck <= 6);
    }
}

// Leave a car standing in a lane: the others wait, then steer round it without touching.
static void checkBlockage(Scene &s) {
    auto &n = s.network;
    for (bool twoWay : {false, true}) {
        size_t best = n.links.size();
        for (size_t i = 0; i < n.links.size(); ++i)
            if (n.links[i].length > 90 && (twoWay ? n.links[i].twin >= 0 && n.links[i].lanes == 1 && n.links[i].width > 8 && n.links[i].flow > 200 : n.names[size_t(n.links[i].name)] == "St Georges Terrace") && (best == n.links.size() || n.links[i].length > n.links[best].length)) best = i;
        assert(best < n.links.size());
        const auto &l = n.links[best];
        float mid = l.length * .45f, lane = n.laneOffset(l, 0);
        auto q = n.on(l, mid, lane);
        Traffic t(n, s.signals, s.floor);
        t.viewer = P{q.at.x, q.at.z};
        t.density = 1;
        t.populate();
        std::erase_if(t.agents, [&](auto &a) { return a->link == int(best) && fabsf(a->s - mid) < 20; });
        std::map<int, float> place;
        int passed = 0, touched = 0;
        for (int i = 0; i < 30 * 180; ++i) {
            s.signals.update(9 * 3600 + i / 30.);
            t.hazards = {{P{q.at.x, q.at.z}, P{0, 0}, .92f, 4.6f, yawOf(q.dir), 0}};
            t.update(1 / 30.f);
            for (auto &a : t.agents) {
                if (a->link != int(best) || a->turn >= 0) continue;
                auto it = place.find(a->id);
                if (it != place.end() && it->second < mid && a->s >= mid) passed += a->lane == 0 || fabsf(a->side) > .5f || a->round != 0;
                place[a->id] = a->s;
                float along = fabsf(a->s - mid), aside = fabsf(n.laneOffset(l, a->lane) + a->side - lane);
                touched += along < 2.3f + a->machine().length / 2 - .2f && aside < .92f + a->machine().width / 2 - .05f;
            }
        }
        printf("%s blocked by a standing car: %d went round it in 3 minutes, %d touches\n", n.names[size_t(l.name)].c_str(), passed, touched);
        assert(passed >= 3 && !touched);
    }
}

static void checkTimetable(Scene &s) {
    auto running = [&](double hour, P where) {
        Life l(s);
        l.setClock(day + hour * 3600);
        l.traffic.viewer = where;
        l.transit.restart();
        l.transit.update(0);
        return l.transit.runs.size();
    };
    size_t morning = running(8.2, P{0, -700}), night = running(3.4, P{0, -700});
    printf("buses near William Street: %zu at 8:12 am, %zu at 3:24 am\n", morning, night);
    assert(morning > 12 && night < 4);
}

static void checkPeople(Scene &s) {
    Life l(s);
    auto count = [&](double hour, float seconds) {
        P where{233, -833};
        double t = day + hour * 3600;
        l.setClock(t);
        l.traffic.viewer = l.crowd.viewer = where;
        l.traffic.clear();
        l.transit.runs.clear();
        l.transit.restart();
        l.traffic.populate();
        l.crowd.clear();
        l.crowd.populate();
        int fallen = 0, inside = 0;
        for (int i = 0; i < int(seconds * 60); ++i) {
            l.setClock(t + i / 60.);
            l.transit.update(1 / 60.f);
            l.traffic.update(1 / 60.f);
            l.crowd.update(1 / 60.f);
        }
        for (auto &p : l.crowd.people) {
            fallen += p->state == Person::Fallen;
            s.obstacles.near(P{p->p.x, p->p.z}, .3f, [&](const Obstacles::Wall &w, int) {
                P e = w.b - w.a, q{p->p.x, p->p.z};
                float u = std::clamp(simd_dot(q - w.a, e) / std::max(1e-5f, simd_length_squared(e)), 0.f, 1.f);
                inside += p->p.y + .5f < w.high && p->p.y + 1.6f > w.low && simd_distance(q, w.a + e * u) < .10f;
            }, [&](const Obstacles::Post &, int) {});
        }
        assert(!fallen && inside < 6);
        return l.crowd.people.size();
    };
    size_t noon = count(12.5, 20), dawn = count(5.5, 5);
    printf("people around Murray and William streets: %zu at 12:30 pm, %zu at 5:30 am\n", noon, dawn);
    assert(noon > 100 && dawn < noon);
}

static void checkPlay(Scene &s) {
    Play p(s);
    p.life.setClock(day + 10.5 * 3600);
    auto &n = s.network;
    size_t best = 0;
    for (size_t i = 0; i < n.links.size(); ++i)
        if (n.names[size_t(n.links[i].name)] == "St Georges Terrace" && n.links[i].length > n.links[best].length * (best ? 1 : 0)) best = i;
    auto q = n.on(n.links[best], 20, n.laneOffset(n.links[best], 0));
    p.begin(q.at, yawOf(q.dir));
    p.life.traffic.agents.clear();
    Play::Input in;
    auto run = [&](float seconds, auto done) { for (float t = 0; t < seconds && !done(); t += 1 / 60.f) p.tick(1 / 60.f, in); };
    auto never = [] { return false; };
    in.pedal = .6f;
    run(3, never);
    assert(p.life.car.speed() > 6);
    in.pedal = 0;
    p.act(); // brakes to a halt, opens the door and steps out
    run(12, [&] { return p.mode == Play::Walking; });
    assert(p.mode == Play::Walking && p.life.car.speed() < .2f);
    V out = p.me.p;
    in.ahead = 1;
    run(4, never);
    float walked = simd_distance(P{out.x, out.z}, P{p.me.p.x, p.me.p.z});
    assert(walked > 3 && walked < 9 && fabsf(p.me.p.y - out.y) < 1.5f);
    run(20, [&] {
        P d = P{p.life.car.p.x, p.life.car.p.z} - P{p.me.p.x, p.me.p.z};
        p.yaw = yawOf(d) * Play::turn;
        return p.offer() == Play::GetIn;
    });
    assert(p.offer() == Play::GetIn);
    in.ahead = 0;
    p.act();
    run(6, [&] { return p.mode == Play::Driving; });
    assert(p.mode == Play::Driving);
    p.takeOff();
    run(3, never);
    assert(p.aerial() && p.camera().position.y > p.life.car.p.y + 20);
    p.comeDown();
    p.tick(1 / 60.f, in);
    assert(p.mode == Play::Driving);
    // Wait beside a bus stop, then board, ride and step off.
    p.life.setClock(day + 8.1 * 3600);
    p.begin(q.at, yawOf(q.dir));
    double t = day + 8.1 * 3600;
    bool aboard = false;
    for (int k = 0; k < 60 * 120 && !aboard; ++k) {
        p.life.setClock(t += 1 / 60.);
        p.tick(1 / 60.f, in);
        for (auto &a : p.life.traffic.agents) {
            if (a->trip < 0) continue;
            auto *r = p.life.transit.runOf(a->id);
            if (!r || !r->open || r->door < .95f) continue;
            V at = a->body.world(V{-2.3f, 0, -a->machine().length / 2 + 1.3f});
            p.mode = Play::Walking;
            p.me.p = V{at.x, s.floor.height(at.x, at.z, a->body.origin().y + 1), at.z};
            p.me.v = V{0, 0, 0};
            if (p.offer() == Play::Board) { p.act(); aboard = p.mode == Play::Riding; break; }
        }
    }
    assert(aboard);
    V start = p.camera().position;
    bool left = false;
    for (int k = 0; k < 30 * 900 && !left; ++k) { // out of the bus station and through the lights to a later stop
        p.life.setClock(t += 1 / 30.);
        p.tick(1 / 30.f, in);
        if (k > 300 && p.offer() == Play::StepOff && simd_distance(p.camera().position, start) > 80) { p.act(); left = p.mode == Play::Walking; }
    }
    assert(left);
    printf("drove, walked %.1f m in 4 s, got back in, took off, rode a bus %.0f m\n", walked, simd_distance(p.me.p, start));
    // The mixer stays within range whatever is going on.
    Mixer mixer;
    std::vector<float> sound(2 * 4800);
    float peak = 0;
    for (int k = 0; k < 40; ++k) {
        std::fill(sound.begin(), sound.end(), 0.f);
        for (int i = 0; i < 6; ++i) p.tick(1 / 60.f, in);
        mixer.add(p, sound.data(), 4800, false);
        for (float v : sound) { assert(std::isfinite(v)); peak = std::max(peak, fabsf(v)); }
    }
    assert(peak > .002f && peak < 1.5f);
}

// Both stairs of the DNA Tower can be climbed by keeping to the middle of the treads.
static void checkTower(Scene &s) {
    auto b = std::find_if(s.buildings.begin(), s.buildings.end(), [](const Building &q) { return q.id == Landmarks::lookout; });
    assert(b != s.buildings.end());
    P c{0, 0};
    for (P p : b->rings[0]) c += p / float(b->rings[0].size());
    float lawn = s.floor.height(c.x + 4, c.y - 4, b->base + 1), best = 0;
    std::vector<Vehicle *> nobody;
    int climbs = 0;
    for (float from = 0; from < 2 * pi; from += .2f) {
        Walker w;
        w.p = V{c.x + cosf(from) * 1.65f, lawn, c.y + sinf(from) * 1.65f};
        float high = 0;
        for (int k = 0; k < 60 * 60; ++k) {
            P d = P{w.p.x, w.p.z} - c;
            float r = std::max(simd_length(d), .01f);
            Walker::Want want;
            want.go = simd_normalize(P{-d.y, d.x} / r - d / r * std::clamp((r - 1.65f) * 2, -.7f, .7f));
            w.step(s.floor, s.obstacles, nobody, want, 1 / 60.f);
            high = std::max(high, w.p.y - lawn);
        }
        climbs += high > 11;
        best = std::max(best, high);
    }
    printf("climbed the DNA Tower to %.1f m, from %d of 32 places at its foot\n", best, climbs);
    assert(best > 14 && best < 15.2f); // above the lawn, which falls away from the foot
}

int main() {
    checkPhysics();
    Scene s;
    Mesh solid, marks, fine;
    s.build(solid, marks, fine, {});
    s.survey(solid.data(), solid.size());
    checkMesh("solid", solid);
    checkMesh("marks", marks);
    checkMesh("fine", fine);
    checkSignals(s);
    checkTraffic(s);
    checkBlockage(s);
    checkTimetable(s);
    checkPeople(s);
    checkTower(s);
    checkPlay(s);
    puts("Street layer passed.");
}
