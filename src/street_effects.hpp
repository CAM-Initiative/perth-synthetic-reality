#pragma once
#include "street_life.hpp"
#include <map>
#include <array>

namespace street {
// What hard driving leaves behind: rubber on the road, sparks, broken glass, smoke, and posts knocked flat.
class Effects {
  public:
    enum { Rubber = 61, Spark = 62 };
    static constexpr size_t most = 2400;  // strips of rubber kept on the road
    Mesh rubber{most * 6, Vert{}};        // a ring, oldest overwritten
    size_t first = 0, fresh = 0;          // strips changed since the renderer last looked
    Mesh pieces;                          // sparks and fragments, rebuilt for every frame
    struct Puff { V at, v; float radius, density, age, life; };
    std::vector<Puff> puffs;

    void update(Life &life, float dt) {
        const auto &floor = life.scene.floor;
        track(0, life.car, floor);
        smoke(life.car, floor, dt);
        if (life.car.health < .55f && life.car.engineOn) steam(life.car, dt);
        for (auto &a : life.traffic.agents) if (a->body.dynamic && !a->own) { track(a->id, a->body, floor); smoke(a->body, floor, dt); }
        for (auto &c : life.physics.crashes) burst(c, floor);
        for (auto &q : bits) {
            if ((q.age += dt) > q.life || q.still) continue;
            q.v.y -= 9.81f * dt;
            q.v *= 1 - std::min(1.f, dt * (q.spark ? 1.4f : .5f));
            q.p += q.v * dt;
            if (q.v.y < 0) {
                float g = floor.height(q.p.x, q.p.z, q.p.y + .4f);
                if (q.p.y < g + .012f) {
                    q.p.y = g + .012f;
                    q.v = V{q.v.x * .55f, -q.v.y * .32f, q.v.z * .55f};
                    if (!q.spark && simd_length_squared(q.v) < .06f) q.still = true;
                }
            }
        }
        std::erase_if(bits, [](const Bit &q) { return q.age > q.life; });
        for (auto &q : puffs) {
            q.age += dt;
            q.at += q.v * dt;
            q.v *= 1 - std::min(1.f, dt * 1.6f);
            q.radius += dt * (.9f + .5f / (.3f + q.age));
        }
        std::erase_if(puffs, [](const Puff &q) { return q.age > q.life; });
    }
    // Turn sparks to face the viewer. Called once for each frame drawn.
    void shape(V eye) {
        pieces.clear();
        for (auto &q : bits) {
            if (simd_distance_squared(q.p, eye) > 70 * 70) continue;
            float fade = 1 - q.age / q.life;
            if (q.spark) {
                V tail = q.v * .018f, side = simd_normalize(simd_cross(tail + V{0, 1e-4f, 0}, q.p - eye) + V{1e-6f, 0, 0}) * .0045f;
                V c{1, .62f * fade + .2f, .18f * fade};
                quad(q.p - side, q.p + side, q.p + side - tail, q.p - side - tail, V{0, 1, 0}, Spark, 14 * fade * fade, c);
            } else {
                float a = q.still ? q.turn : q.turn + q.age * 11, tilt = q.still ? .05f : a * .7f;
                V x = V{cosf(a) * cosf(tilt), sinf(tilt), sinf(a) * cosf(tilt)} * q.size, z = V{-sinf(a), .04f, cosf(a)} * q.size * .7f;
                quad(q.p - x - z, q.p + x - z * .3f, q.p + x * .4f + z, q.p - x * .8f + z * .6f, simd_normalize(simd_cross(z, x)), Solid, code(Bare, q.glass ? GlassFinish : Satin), q.colour);
            }
        }
    }
    void clear() { bits.clear(); puffs.clear(); trails.clear(); }

  private:
    struct Bit { V p, v, colour; float age, life, size, turn; bool spark, glass, still; };
    std::vector<Bit> bits;
    struct Trail { V a, b; float strength; bool on; };
    std::map<int, std::array<Trail, 8>> trails;
    Dice dice{99};
    float puffing = 0, steaming = 0;

    void quad(V a, V b, V c, V d, V n, float kind, float param, V colour) {
        for (V p : {a, b, c, a, c, d}) pieces.push_back({p.x, p.y, p.z, kind, n.x, n.y, n.z, param, p.x, p.z, 0, 0, colour.x, colour.y, colour.z, 0});
    }
    // A strip of rubber for each sliding wheel.
    void track(int id, const Vehicle &c, const Floor &floor) {
        if (!c.dynamic || c.wheels.size() > 8) return;
        auto &mine = trails[id];
        for (size_t i = 0; i < c.wheels.size(); ++i) {
            const Wheel &w = c.wheels[i];
            Trail &t = mine[i];
            float strength = w.grounded && w.surface == 0 ? std::clamp((w.skid - .12f) * 1.1f, 0.f, 1.f) : 0;
            if (strength <= 0) { t.on = false; continue; }
            V at = c.world(c.machine->hubs[i].at), wide = c.q.turn(V{1, 0, 0}) * (c.machine->mass > 5000 ? .22f : .095f);
            V a = at - wide, b = at + wide;
            a.y = floor.height(a.x, a.z, at.y + .2f) + .017f;
            b.y = floor.height(b.x, b.z, at.y + .2f) + .017f;
            if (t.on) {
                V step = (a + b - t.a - t.b) / 2;
                float l = simd_length(step);
                if (l < .16f) continue;
                if (l < 3) lay(t, a, b, strength);
            }
            t = {a, b, strength, true};
        }
    }
    void lay(const Trail &t, V a, V b, float strength) {
        size_t at = (first + fresh) % most;
        if (fresh < most) ++fresh; else first = (first + 1) % most;
        const V p[] = {t.a, t.b, b, t.a, b, a};
        const float s[] = {t.strength, t.strength, strength, t.strength, strength, strength}, u[] = {-1, 1, 1, -1, 1, -1};
        for (int k = 0; k < 6; ++k) rubber[at * 6 + size_t(k)] = {p[k].x, p[k].y, p[k].z, Rubber, 0, 1, 0, s[k], u[k], 0, 0, 0, .03f, .03f, .032f, 0};
    }
    void puff(V at, V v, float radius, float density, float life) {
        if (puffs.size() >= 8) puffs.erase(puffs.begin());
        puffs.push_back({at, v, radius, density, 0, life});
    }
    void smoke(const Vehicle &c, const Floor &floor, float dt) {
        float worst = 0;
        V at{0, 0, 0};
        for (size_t i = 0; i < c.wheels.size(); ++i)
            if (c.wheels[i].grounded && c.wheels[i].surface == 0 && c.wheels[i].skid > worst) { worst = c.wheels[i].skid; at = c.world(c.machine->hubs[i].at); }
        if (worst < .75f || (puffing += dt) < .11f) return;
        puffing = 0;
        at.y = floor.height(at.x, at.z, at.y + .2f) + .22f;
        puff(at, c.v * .25f + V{0, .35f, 0}, .30f, std::min(.55f, .22f * worst), 1.3f);
    }
    void steam(const Vehicle &c, float dt) {
        if ((steaming += dt) < .22f) return;
        steaming = 0;
        puff(c.world(V{(dice() - .5f) * .6f, .95f, -1.55f}), c.v * .7f + V{0, 1.1f, 0}, .16f, .30f * (1 - c.health), 1.5f);
    }
    void burst(const Crash &c, const Floor &) {
        int sparks = std::min(46, int((c.force - 2.2f) * 5)), shards = std::min(40, int((c.force - 5) * 5));
        auto fling = [&](float speed) { float a = dice() * 2 * pi, u = dice() * .9f + .1f; return V{cosf(a) * sqrtf(1 - u * u), u, sinf(a) * sqrtf(1 - u * u)} * speed * (.35f + dice()); };
        for (int i = 0; i < sparks && bits.size() < 420; ++i) bits.push_back({c.at, fling(2 + c.force * .5f), V{1, .6f, .2f}, 0, .25f + dice() * .55f, 0, 0, true, false, false});
        for (int i = 0; i < shards && bits.size() < 420; ++i) {
            bool glass = dice() < .7f;
            V tint = glass ? V{.55f, .62f, .62f} : V{.16f, .16f, .17f} * (.6f + dice());
            bits.push_back({c.at + V{0, .25f, 0}, fling(1.2f + c.force * .32f), tint, 0, 25 + dice() * 20, glass ? .010f + dice() * .014f : .02f + dice() * .05f, dice() * 6, false, glass, false});
        }
        if (c.force > 4.5f) puff(c.at + V{0, .3f, 0}, V{0, .4f, 0}, .5f, std::min(.35f, c.force * .025f), 1.2f);
    }
};

// Posts that have been hit fall away from the car. Their vertices are turned about the foot in place.
struct Fallen {
    std::vector<Vert> rest;
    std::vector<std::pair<size_t, size_t>> spans; // first vertex and count in the city's buffer
    V foot, along;      // where it stood, and the way it falls
    float angle = 0, spin = 0, slide = 0, speed = 0, high = 4;
    bool still = false;
    // One step of a toppling rod. Writes the new shape over the old.
    void step(float dt, Vert *all) {
        if (still) return;
        spin += 14.7f / high * sinf(std::max(angle, .06f)) * dt;
        angle += spin * dt;
        constexpr float flat = 1.535f;
        if (angle > flat) { angle = flat; spin *= -.22f; if (fabsf(spin) < .12f) still = true; }
        slide += speed * dt;
        speed *= expf(-dt * 3.2f);
        V up{0, 1, 0}, axis = simd_cross(up, along);
        float c = cosf(angle), s = sinf(angle);
        auto turn = [&](V v) { return v * c + simd_cross(axis, v) * s + axis * (simd_dot(axis, v) * (1 - c)); };
        size_t i = 0;
        for (auto [first, count] : spans)
            for (size_t k = 0; k < count; ++k, ++i) {
                Vert v = rest[i];
                V p = foot + along * slide + turn(V{v.x, v.y, v.z} - foot), n = turn(V{v.nx, v.ny, v.nz});
                p.y = std::max(p.y, foot.y + .02f);
                v.x = p.x; v.y = p.y; v.z = p.z; v.nx = n.x; v.ny = n.y; v.nz = n.z;
                // The supply is cut: lamps and lenses go dark.
                if (int(v.kind + .5f) == Lens || (int(v.kind + .5f) == Solid && int(v.param + .5f) / 32 == Lamp)) { v.kind = Solid; v.param = code(Bare, GlassFinish); v.r = v.g = v.b = .22f; }
                all[first + k] = v;
            }
    }
};
} // namespace street
