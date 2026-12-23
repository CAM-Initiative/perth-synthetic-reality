#pragma once
#include "street_play.hpp"
#include <array>
#include <map>

namespace street {
// The sound of the street around the listener, mixed on top of the player's own engine: passing cars
// and buses, footsteps, doors, the ticking push buttons at crossings, collisions, birds and wind.
// Everything is synthesised here, so there are no recordings to credit.
class Mixer {
  public:
    static constexpr int rate = 48000;

    // Adds frames of interleaved stereo to out.
    void add(const Play &play, float *out, int frames, bool paused) {
        const Life &life = play.life;
        Camera ear = play.camera();
        const V at = ear.position, right = ear.right();
        const float dt = float(frames) / rate;
        V moved = heard ? (at - last) / std::max(dt, 1e-3f) : V{0, 0, 0};
        if (simd_length(moved) > 90) moved = V{0, 0, 0};
        last = at;
        heard = true;
        const bool shut = play.mode == Play::Riding || (play.mode == Play::Driving && play.cockpit);
        const float outside = shut ? .30f : 1;
        listen(play, at, right, moved, outside, dt);
        const float deep = life.scene.tunnel.dark(at); // in the tunnel: no birds, and everything echoes
        const float openAir = (shut ? .25f : 1) * (1 - .9f * deep), height = std::max(0.f, at.y - 25);
        const float town = openAir * .030f * std::min(1.f, .35f + life.traffic.density) / (1 + height * .006f);
        const float breeze = (play.mode == Play::Flying ? .020f + std::min(.06f, simd_length(moved) * .0011f + height * .00004f) : .008f) * openAir;
        const bool green = (life.scene.ground.coverAt(at.x, at.z) & 31) == Ground::Grass || nearPark(life, at);
        const float birds = openAir * (green ? .9f : .25f) * (1 - life.night) / (1 + height * .05f), insects = openAir * (green ? .012f : .004f) * life.night / (1 + height * .05f);

        for (int i = 0; i < frames; ++i) {
            volume = std::clamp(volume + (paused ? -.002f : .0004f), 0.f, 1.f);
            if (volume == 0) break;
            float l = 0, r = 0;
            for (auto &q : voices) {
                if (q.gain < 1e-5f && q.want < 1e-5f) continue;
                q.gain += (q.want - q.gain) * .0006f;
                q.pan += (q.panTo - q.pan) * .0008f;
                q.hz += (q.hzTo - q.hz) * .0008f;
                q.roll += (q.rollTo - q.roll) * .0006f;
                float a = q.motor.advance(q.hz), n = noise();
                float engine = q.heavy ? .42f * sinf(a) + .30f * sinf(2 * a + .4f) + .20f * sinf(3 * a + 1) + .55f * q.body.sample(n) * (.7f + .3f * sinf(a))
                                       : .20f * sinf(a) + .10f * sinf(2 * a + .7f) + .05f * sinf(4 * a) + .16f * q.body.sample(n);
                // Air and distance take the top off tyre roar.
                q.soft += .21f * ((engine * q.load + q.tyre.sample(n) * q.roll) * .42f - q.soft);
                q.softer += .21f * (q.soft - q.softer);
                float s = (q.soft * .4f + q.softer * .6f) * q.gain;
                l += s * (1 - q.pan) ; r += s * (1 + q.pan);
            }
            for (auto &q : hits) {
                if (q.t < 0) { q.t += 1.f / rate; continue; }
                float s = q.sample(noise(), rate);
                l += s * (1 - q.pan); r += s * (1 + q.pan);
                q.t += 1.f / rate;
            }
            float n = noise(), g = gust.sample(noise());
            calm += .16f * (town * (.8f * rumble.sample(n) + .22f * hiss.sample(n)) + breeze * (1 + .5f * g) * air.sample(n) - calm);
            float hum = calm;
            if (insects > 1e-4f) { // crickets: bursts of three chirps
                cricket += 1.f / rate;
                float c = fmodf(cricket, .62f), p = fmodf(c, .042f);
                if (c < .126f) hum += insects * sinf(trill.advance(4350)) * sinf(pi * std::min(1.f, p / .032f));
            }
            l += hum + .25f * town * sway.sample(noise()); r += hum + .25f * town * sway2.sample(noise());
            float *o = out + 2 * i;
            echo += (deep - echo) * .0001f;
            if (echo > .001f) {
                const float roar = (shut ? .020f : .045f) * echo * (.8f * rumble.sample(noise()) + .3f * hiss.sample(noise()));
                l += roar; r += roar;
                hall.add((l + r) * .5f + (o[0] + o[1]) * .30f * (shut ? .6f : 1), echo * (shut ? .22f : .38f), l, r);
            }
            o[0] += volume * .85f * tanhf(l); o[1] += volume * .85f * tanhf(r);
            for (int k = 0; k < 2; ++k) if (fabsf(o[k]) > .7f) o[k] = copysignf(.7f + .3f * tanhf((fabsf(o[k]) - .7f) / .3f), o[k]);
        }
        std::erase_if(hits, [](const Hit &q) { return q.t > q.life; });
        // Birds call at random, and more often in the parks.
        if (!paused && birds > .02f && (nextBird -= dt) < 0) { nextBird = (.7f + 3.6f * dice()) / std::max(.2f, birds); call(birds); }
    }

  private:
    struct Phase {
        float value = 0;
        float advance(float hz) { value += hz * (2 * pi / rate); if (value > 2 * pi) value -= 2 * pi; return value; }
    };
    struct Band { // the difference of two low passes, scaled to even loudness
        float lo = 0, hi = 0, a, b, gain;
        Band(float low, float high) : a(1 - expf(-2 * pi * low / rate)), b(1 - expf(-2 * pi * high / rate)), gain(sqrtf(3 / (a / (2 - a) + b / (2 - b) - 2 * a * b / (a + b - a * b)))) {}
        float sample(float x) { lo += a * (x - lo); hi += b * (x - hi); return (hi - lo) * gain; }
    };
    struct Voice {
        int id = 0;
        bool heavy = false;
        float gain = 0, want = 0, pan = 0, panTo = 0, hz = 60, hzTo = 60, roll = 0, rollTo = 0, load = 1, soft = 0, softer = 0;
        Phase motor;
        Band body{90, 420}, tyre{380, 1350};
    };
    // A short sound with its own envelope: noise in a band, a falling tone, or both.
    struct Hit {
        float t = 0, life = .1f, gain = 0, pan = 0;
        float low = 200, high = 2000, noisy = 1, decay = 20;  // the noise
        float tone = 0, toneTo = 0, toneGain = 0, toneDecay = 20; // the tone, sliding from one pitch to the other
        float beat = 0;                                       // tremolo, in hertz
        float n0 = 0, n1 = 0, phase = 0;
        float sample(float white, float rate_) {
            float fade = std::min(1.f, (life - t) * 200);
            n0 += (1 - expf(-2 * pi * low / rate_)) * (white - n0);
            n1 += (1 - expf(-2 * pi * high / rate_)) * (white - n1);
            float u = std::min(1.f, t / life), s = noisy * (n1 - n0) * 2.2f * expf(-t * decay);
            if (toneGain > 0) { phase += 2 * pi * (tone + (toneTo - tone) * u) / rate_; if (phase > 2 * pi) phase -= 2 * pi; s += toneGain * sinf(phase) * expf(-t * toneDecay); }
            if (beat > 0) s *= .5f + .5f * sinf(2 * pi * beat * t);
            return s * gain * fade * std::min(1.f, t * 900);
        }
    };
    // What the walls of the tunnel send back: four loops of different lengths that lose their highs on the way round.
    struct Hall {
        static constexpr int size[4] = {1693, 2281, 3049, 3847};
        std::vector<float> line[4];
        float soft[4] = {};
        int at[4] = {};
        void add(float in, float wet, float &l, float &r) {
            for (int k = 0; k < 4; ++k) {
                if (line[k].empty()) line[k].assign(size_t(size[k]), 0.f);
                float &cell = line[k][size_t(at[k])];
                const float back = cell;
                soft[k] += .34f * (back - soft[k]);
                cell = in * .5f + soft[k] * .80f;
                at[k] = (at[k] + 1) % size[k];
                (k % 2 ? l : r) += back * wet;
            }
        }
    } hall;
    float echo = 0;
    std::array<Voice, 9> voices;
    std::vector<Hit> hits;
    Band rumble{34, 150}, hiss{300, 1100}, air{170, 760}, gust{.3f, 1.6f}, sway{60, 260}, sway2{60, 260};
    Phase trill;
    float volume = 0, cricket = 0, nextBird = 2, stride = 0, ticking = 0, nextHorn = 0, squeal = 0, downWas = 0, calm = 0;
    double heardTo = 0;         // events up to here have been played
    float doorWas[2] = {0, 0};
    std::map<int, float> leafWas;
    int walkWas = -1;
    V last{0, 0, 0};
    bool heard = false, airborne = false;
    Dice dice{4242};
    uint32_t seed = 90021;
    float noise() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return float(seed >> 8) * (1.f / 8388608.f) - 1.f; }

    void sound(Hit h) { if (hits.size() < 40) hits.push_back(h); }
    static bool nearPark(const Life &life, V at) {
        int green = 0;
        for (int k = 0; k < 8; ++k) green += (life.scene.ground.coverAt(at.x + 25 * cosf(k * pi / 4), at.z + 25 * sinf(k * pi / 4)) & 31) == Ground::Grass;
        return green > 3;
    }
    void listen(const Play &play, V at, V right, V moved, float outside, float dt) {
        const Life &life = play.life;
        auto place = [&](V p, float reach, float &pan) { // loudness and side of a source
            V d = p - at;
            float r = simd_length(d);
            pan = std::clamp(simd_dot(d, right) / std::max(r, 1.f), -1.f, 1.f) * .75f;
            return r > reach ? 0.f : outside * (1 - r / reach) * 4 / (3 + r);
        };
        // The loudest vehicles keep their voices from block to block.
        struct Source { int id; float gain, pan, hz, roll, load; bool heavy; };
        std::vector<Source> list;
        const auto &tunnel = life.scene.tunnel;
        const bool under = tunnel.at(at).inside;
        for (auto &a : life.traffic.agents) {
            if (a->own || a->id == play.bus) continue;
            float pan, g = place(a->body.p, 85, pan);
            if (g <= 0) continue;
            if (tunnel.at(a->body.p).inside != under) g *= .15f; // the city above the tunnel is hardly heard in it
            V d = a->body.p - at;
            float closing = simd_dot(moved - a->body.v, d) / std::max(1.f, simd_length(d)), v = std::max(0.f, a->v), shift = 1 + std::clamp(closing, -60.f, 60.f) / 343;
            bool heavy = a->type >= Truck;
            list.push_back({a->id, g * (heavy ? 1.5f : .8f), pan, (heavy ? 31 + 2.1f * v + 7 * std::max(0.f, a->a) : 34 + 3.4f * v + 6 * std::max(0.f, a->a)) * shift, .10f + .055f * v, .45f + .35f * std::min(1.f, std::max(0.f, a->a) / 2) + (heavy ? .25f : 0), heavy});
        }
        if (play.mode == Play::Riding) // the bus itself, all around
            if (auto *a = play.agent(play.bus)) list.push_back({a->id, .55f, 0, 31 + 2.1f * a->v + 9 * std::max(0.f, a->a), .06f + .02f * a->v, .7f, true});
        if (play.mode == Play::Walking && life.car.engineOn) { float pan, g = place(life.car.p, 60, pan); list.push_back({-7, g, pan, 38, 0, .5f, false}); }
        std::sort(list.begin(), list.end(), [](const Source &a, const Source &b) { return a.gain > b.gain; });
        if (list.size() > voices.size()) list.resize(voices.size());
        for (auto &q : voices) {
            auto s = std::find_if(list.begin(), list.end(), [&](const Source &s) { return s.id == q.id; });
            if (s == list.end()) { q.want = 0; continue; }
            set(q, s->gain, s->pan, s->hz, s->roll, s->load);
            list.erase(s);
        }
        for (auto &s : list)
            for (auto &q : voices)
                if (q.want == 0 && q.gain < .004f) {
                    q.id = s.id; q.heavy = s.heavy; q.pan = s.pan; q.hz = s.hz; q.roll = s.roll;
                    set(q, s.gain, s.pan, s.hz, s.roll, s.load);
                    break;
                }
        // Collisions.
        for (auto &[when, c] : play.events) {
            if (when <= heardTo) continue;
            float pan, g = std::max(place(c.at, 160, pan), c.a == 0 || c.b == 0 ? .8f : 0) * std::min(1.4f, c.force * .11f);
            wreck(g, pan, c.force);
        }
        heardTo = play.clock;
        // Tyres letting go.
        float slide = 0;
        for (auto &w : life.car.wheels) if (w.grounded && w.surface == 0) slide = std::max(slide, std::min(1.f, w.skid));
        if ((squeal -= dt) < 0 && slide > .25f && !cruisingQuietly(play)) squeal = .085f, sound({0, .12f, .16f * slide * (outside + .25f), 0, 700, 1500, .5f, 6, 760 + 160 * slide, 720, .55f, 5});
        // The car's doors.
        for (int k = 0; k < 2; ++k) {
            float d = life.doors[k], pan, g = std::max(.5f, place(life.car.p, 30, pan));
            if (d > .02f && doorWas[k] <= .02f) sound({0, .07f, .5f * g, 0, 500, 2600, 1, 60, 210, 150, .5f, 45});
            if (d <= .02f && doorWas[k] > .02f) sound({0, .28f, 1.1f * g, 0, 90, 900, .9f, 30, 92, 62, 1.1f, 17});
            doorWas[k] = d;
        }
        // Bus doors: a warning beep, then the air.
        for (auto &[key, r] : life.transit.runs) {
            (void)key;
            auto *a = r.agent ? play.agent(r.agent) : nullptr;
            if (!a) continue;
            float &was = leafWas[r.agent], pan, g = place(a->body.p, 45, pan);
            if (a->id == play.bus) g = .5f;
            if ((r.door > .03f) != (was > .03f) && g > 0) sound({0, .75f, .55f * g, pan, 1800, 9000, 1, 5});
            if (r.door < was && was > .97f && g > 0) for (int k = 0; k < 3; ++k) sound({-.22f * k, .12f, .22f * g, pan, 100, 200, 0, 1, 1310, 1310, 1, 2});
            was = r.door;
        }
        // Footsteps follow the gait. A landing is two feet at once.
        if (play.mode == Play::Walking || play.mode == Play::Entering) {
            const auto &me = play.me;
            float each = me.pace > 2.6f ? 1.25f : .74f, step = floorf(me.gait / each);
            bool soft = (life.scene.ground.coverAt(me.p.x, me.p.z) & 31) == Ground::Grass;
            if (me.grounded && step != stride && me.pace > .3f) sound({0, .10f, (soft ? .10f : .15f) * (me.pace > 2.6f ? 1.7f : 1.f), (fmodf(step, 2) > 0 ? .12f : -.12f), soft ? 900.f : 420.f, soft ? 5200.f : 2100.f, 1, soft ? 34.f : 52.f, 128, 78, soft ? .15f : .6f, 60});
            if (me.grounded && airborne) sound({0, .16f, .32f, 0, 200, 1500, 1, 34, 105, 60, .8f, 32});
            if (me.down > downWas + .2f) sound({0, .3f, .9f, 0, 90, 700, 1, 22, 82, 50, 1, 18});
            downWas = me.down;
            stride = step;
            airborne = !me.grounded;
        }
        crossing(play, place, dt);
        // A driver held up by the player leans on the horn.
        if ((nextHorn -= dt) < 0)
            for (auto &a : life.traffic.agents)
                if (a->blocked > 4 && a->type < BusClass && a->wait < 1 && simd_distance(a->body.p, at) < 26) {
                    float pan, g = place(a->body.p, 60, pan);
                    sound({0, .42f, .30f * g, pan, 300, 900, .05f, 1, 415, 415, .7f, .5f});
                    sound({0, .42f, .30f * g, pan, 300, 900, .05f, 1, 523, 523, .7f, .5f});
                    nextHorn = 2.5f + 4 * dice();
                    break;
                }
    }
    static void set(Voice &q, float gain, float pan, float hz, float roll, float load) { q.want = gain; q.panTo = pan; q.hzTo = hz; q.rollTo = roll; q.load = load; }
    static bool cruisingQuietly(const Play &play) { return play.mode != Play::Driving || play.cruising(); }
    void wreck(float g, float pan, float force) {
        if (g < .01f) return;
        sound({0, .42f, 1.3f * g, pan, 40, 260, 1, 14, 74, 38, 1.2f, 13});       // the thump
        sound({0, .55f, .9f * g, pan, 500, 3400, 1, 9});                          // panels folding
        for (int k = 0; k < std::min(5, int(force * .6f)); ++k) sound({-.03f - .11f * dice(), .10f, .45f * g, pan, 700, 4200, 1, 40, 380 + 500 * dice(), 260, .4f, 34});
        if (force > 6) for (int k = 0; k < 9; ++k) sound({-.05f - .5f * dice(), .22f, .10f * g, pan + .2f * (dice() - .5f), 4000, 12000, .4f, 26, 3300 + 4200 * dice(), 3100, 1, 22}); // glass
    }
    // Push buttons at signalled crossings: a slow knock while people wait, then a chirp and quick ticks.
    template <class Place> void crossing(const Play &p, Place place, float dt) {
        const auto &life = p.life;
        const Network::Crossing *best = nullptr;
        float near = 24;
        for (auto &c : life.scene.network.crossings) {
            if (c.signal < 0) continue;
            float d = simd_distance(c.at, P{p.camera().position.x, p.camera().position.z});
            if (d < near) { near = d; best = &c; }
        }
        ticking -= dt;
        if (!best || p.mode == Play::Flying) { walkWas = -1; return; }
        const auto &l = life.scene.network.links[size_t(best->link)];
        auto at = life.scene.network.on(l, best->s, l.width / 2 + .6f).at;
        float pan, g = place(V{at.x, at.y + 1, at.z}, 26, pan);
        int walk = int(life.scene.signals.at(best->signal, best->approach, Signals::Walk) + .5f) == Signals::Green;
        if (walk && walkWas == 0) sound({0, .16f, .30f * g, pan, 100, 200, 0, 1, 2250, 420, 1, 9});
        float gap = walk ? .115f : 1.35f;
        while (ticking <= 0) {
            sound({-std::max(0.f, ticking + dt), .045f, (walk ? .26f : .20f) * g, pan, 600, 2400, .5f, 110, walk ? 1050.f : 640.f, walk ? 820.f : 520.f, 1, 95});
            ticking += gap;
        }
        ticking = std::min(ticking, gap);
        walkWas = walk;
    }
    void call(float level) {
        float pan = (dice() - .5f) * 1.5f, g = level * (.03f + .07f * dice());
        if (dice() < .5f) { // lorikeets: short, high and rasping
            int n = 2 + dice.below(4);
            float hz = 3300 + 1500 * dice();
            for (int k = 0; k < n; ++k) sound({-.13f * k, .10f, g, pan, 3000, 8000, .5f, 12, hz, hz * (1.2f + .2f * dice()), 1, 8, 62});
        } else { // a magpie's sliding notes
            float hz = 720 + 500 * dice(), when = 0;
            for (int k = 0, n = 3 + dice.below(4); k < n; ++k) {
                float to = hz * (.75f + .7f * dice()), long_ = .12f + .16f * dice();
                sound({-when, long_, g * .9f, pan, 500, 900, .03f, 1, hz, to, 1, 3});
                sound({-when, long_, g * .35f, pan, 500, 900, 0, 1, hz * 2.02f, to * 1.98f, 1, 4, 34});
                when += long_ * .8f;
                hz = to;
            }
        }
    }
};
} // namespace street
