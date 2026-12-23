#pragma once
#include "street_font.hpp"
#include "street_network.hpp"

namespace street {
// Fixed-time plans for every signal on the map. Opposing approaches run together, right turns filter
// or get an arrow, and people cross while the street beside them has green. Neighbouring signals share
// a cycle and are offset along the street, so platoons travel.
struct Signals {
    enum State { Green, Amber, Red, Dark };
    enum Head { Main, Arrow, Walk, Heads = 4 };
    struct Approach { int link; float yaw; int stage; bool arrow; float flow; };
    struct Signal { int joint; P at; std::vector<Approach> in; float cycle = 90, offset = 0; std::vector<float> green; int base = 0; bool midblock = false; };
    std::vector<Signal> list;
    std::vector<float> state; // Heads per approach, read by the traffic, the people and the shader
    std::vector<float> left;  // seconds until an amber head turns red, else 0
    static constexpr float amber = 3.6f, clear = 1.8f, arrowTime = 9;

    explicit Signals(Network &net, const Pack &pack) {
        for (size_t j = 0; j < net.joints.size(); ++j) {
            if (!net.joints[j].signal) continue;
            Signal s;
            s.joint = int(j);
            s.at = net.joints[j].at;
            for (int k : net.joints[j].in) {
                auto &l = net.links[size_t(k)];
                if (l.length < 6 && l.out.empty()) continue;
                s.in.push_back({k, yawOf(net.on(l, l.end, 0).dir), 0, false, float(l.flow)});
            }
            if (s.in.empty()) continue;
            plan(net, s);
            list.push_back(std::move(s));
        }
        auto mid = pack.get<int32_t>("mid");
        auto at = pack.get<float>("midat");
        for (size_t i = 0; i < mid.rows; ++i) {
            if (mid[i][1] < 0) continue;
            auto &l = net.links[size_t(mid[i][1])];
            float s = std::clamp(at[i][0], 0.f, l.length);
            auto pose = net.on(l, s, 0);
            P where{pose.at.x, pose.at.z};
            Signal *q = nullptr;
            for (auto &t : list) if (t.midblock && simd_distance(t.at, where) < 9) q = &t;
            if (!q) {
                list.emplace_back();
                q = &list.back();
                q->at = where; q->joint = -1; q->midblock = true; q->green = {46, 14}; q->cycle = 60 + 2 * (amber + clear);
            }
            q->in.push_back({mid[i][1], yawOf(pose.dir), 0, false, float(l.flow)});
            if (l.signal < 0) l.stop = std::max(.5f, s - 2.4f);
        }
        int base = 0;
        for (size_t i = 0; i < list.size(); ++i) {
            Signal &s = list[i];
            s.base = base;
            base += int(s.in.size()) * Heads;
            for (size_t k = 0; k < s.in.size(); ++k) {
                auto &l = net.links[size_t(s.in[k].link)];
                if (s.midblock && l.signal >= 0) continue;
                l.signal = int(i);
                l.approach = int(k);
                if (!s.midblock) l.stop = std::max((l.from + l.end) / 2, l.end - 1.2f);
            }
            // A wave runs along the terraces at about 45 km/h.
            s.offset = fmodf(fabsf(s.at.x * .93f + s.at.y * .37f) / 12.5f + float(i % 3) * 2, s.cycle);
        }
        state.assign(size_t(base), Red);
        left.assign(size_t(base), 0);
        // Crossings take the signal of the junction or mid-block post they stand at.
        for (auto &c : net.crossings) {
            float best = 32;
            for (size_t i = 0; i < list.size(); ++i) {
                float d = simd_distance(list[i].at, c.at);
                if (d > best || (list[i].joint >= 0 && c.joint >= 0 && list[i].joint != c.joint)) continue;
                for (size_t k = 0; k < list[i].in.size(); ++k) {
                    int in = list[i].in[k].link;
                    if (in == c.link || net.links[size_t(in)].twin == c.link || net.links[size_t(in)].edge == net.links[size_t(c.link)].edge) { best = d; c.signal = int(i); c.approach = int(k); }
                }
                if (c.signal != int(i) && d < 26 && list[i].joint == c.joint && c.joint >= 0) {
                    // One-way exits have no approach of their own. Take the one most nearly parallel.
                    auto pose = net.on(net.links[size_t(c.link)], c.s, 0);
                    float most = .5f;
                    for (size_t k = 0; k < list[i].in.size(); ++k) {
                        float along = fabsf(simd_dot(heading(list[i].in[k].yaw), pose.dir));
                        if (along > most) { most = along; best = d; c.signal = int(i); c.approach = int(k); }
                    }
                }
            }
        }
        // Vehicles stop short of the people who cross in front of them.
        for (auto &c : net.crossings) {
            auto &l = net.links[size_t(c.link)];
            if (c.signal < 0 || l.signal != c.signal || list[size_t(c.signal)].midblock || c.s < l.length / 2 || c.s < l.end - 18) continue;
            l.stop = std::clamp(c.s - 2.9f, std::min(l.stop, l.from + (l.end - l.from) * .3f), l.stop);
        }
        // At junctions without signals the smaller street gives way.
        for (auto &j : net.joints) {
            if (j.signal || j.in.size() < 2) continue;
            int top = 0;
            for (int k : j.in) top = std::max(top, net.links[size_t(k)].rank);
            for (int k : j.in) net.links[size_t(k)].yields = net.links[size_t(k)].rank < top;
        }
        // Whoever waits does so clear of the traffic that passes in front.
        for (auto &l : net.links) {
            if ((!l.yields || (l.flags & Network::Motorway)) && (l.signal < 0 || list[size_t(l.signal)].midblock)) continue;
            std::vector<P> others;
            for (int t : l.out)
                for (auto &c : net.turns[size_t(t)].conflicts) {
                    const auto &o = net.turns[size_t(c.turn)];
                    for (float s = 0; s <= o.length; s += 1.5f) { auto q = net.through(o, s); others.push_back(P{q.at.x, q.at.z}); }
                    const auto &m = net.links[size_t(o.from)];
                    for (float s = o.leave; s > std::max(m.from, o.leave - 14); s -= 1.5f) { auto q = net.lane(m, s, o.la); others.push_back(P{q.at.x, q.at.z}); }
                }
            auto room = [&](float s) {
                float near = 1e9f;
                for (int k = 0; k < l.lanes; ++k) { auto q = net.lane(l, s, k); for (P p : others) near = std::min(near, simd_distance_squared(p, P{q.at.x, q.at.z})); }
                return sqrtf(near);
            };
            float least = std::max(std::min(l.stop, l.from + 3), l.stop - 9), s = l.stop;
            while (s > least && room(s) < 2.2f) s -= .5f;
            if (room(s) > room(l.stop)) l.stop = s;
        }
    }
    void update(double clock) {
        for (auto &s : list) {
            float t = float(fmod(clock + s.offset, s.cycle));
            int stage = 0;
            while (stage + 1 < int(s.green.size()) && t >= s.green[size_t(stage)] + amber + clear) t -= s.green[size_t(stage++)] + amber + clear;
            float g = s.green[size_t(stage)];
            State run = t < g ? Green : t < g + amber ? Amber : Red;
            for (size_t k = 0; k < s.in.size(); ++k) {
                float *h = &state[size_t(s.base) + k * Heads];
                bool mine = s.in[k].stage == stage;
                h[Main] = mine ? run : Red;
                left[size_t(s.base) + k * Heads] = mine && run == Amber ? g + amber - t : 0;
                h[Arrow] = s.in[k].arrow ? (mine && t < arrowTime ? Green : mine && t < arrowTime + amber ? Amber : Dark) : Dark;
                // People cross this leg while its own traffic is held, with time to finish.
                bool walk = !mine && t > .5f && t < g - 9 && g > 11;
                h[Walk] = walk ? Green : !mine && t < g ? Amber : Red;
            }
        }
    }
    float at(int signal, int approach, Head head) const { return state[size_t(list[size_t(signal)].base + approach * Heads + head)]; }
    // Can a vehicle doing v metres a second, with its front `line` metres before the line, drive on?
    bool pass(int signal, int approach, float v, float line) const {
        float s = at(signal, approach, Main), need = v * v / (2 * std::max(.3f, line));
        if (s < .5f) return true;
        // On amber stop if that is comfortable. Otherwise go if there is time, and never brake as hard as in an emergency.
        if (s < 1.5f) return need > 2.6f && (line < v * (left[size_t(list[size_t(signal)].base + approach * Heads)] + .4f) || need > 5);
        return need > 6.5f && line < 3;
    }

  private:
    void plan(Network &net, Signal &s) {
        // Stage 0 holds the busiest approach and everything roughly parallel to it.
        size_t lead = 0;
        for (size_t k = 1; k < s.in.size(); ++k) if (s.in[k].flow > s.in[lead].flow) lead = k;
        std::vector<float> axis{s.in[lead].yaw};
        for (auto &a : s.in) {
            int best = -1;
            for (size_t k = 0; k < axis.size(); ++k)
                if (fabsf(sinf(a.yaw - axis[k])) < .62f) { best = int(k); break; }
            if (best < 0) { best = int(axis.size()); axis.push_back(a.yaw); }
            a.stage = best;
        }
        std::vector<float> flow(axis.size(), 0);
        for (auto &a : s.in) {
            auto &l = net.links[size_t(a.link)];
            flow[size_t(a.stage)] = std::max(flow[size_t(a.stage)], a.flow / l.lanes);
            bool right = false, opposed = false;
            for (int t : l.out) right |= net.turns[size_t(t)].kind == Network::RightTurn;
            for (auto &b : s.in) opposed |= b.stage == a.stage && cosf(a.yaw - b.yaw) < -.5f;
            a.arrow = right && opposed && l.lanes > 1 && a.flow > 4500;
        }
        float total = 0;
        for (float f : flow) total += sqrtf(f + 200);
        float lost = (amber + clear) * axis.size(), cycle = axis.size() > 2 ? 110 : 90;
        for (float f : flow) s.green.push_back(std::max(15.f, (cycle - lost) * sqrtf(f + 200) / total));
        s.cycle = lost;
        for (float g : s.green) s.cycle += g;
        // Equal cycles keep the offsets meaningful.
        s.green[0] += cycle - s.cycle > -20 ? cycle - s.cycle : 0;
        s.cycle = lost;
        for (float g : s.green) s.cycle += g;
    }
};
} // namespace street
