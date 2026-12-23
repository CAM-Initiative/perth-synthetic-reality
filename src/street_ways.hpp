#pragma once
#include "street_network.hpp"
#include <queue>
#include <thread>
#include <unordered_map>

namespace street {
// Where vehicles drive: a point every metre along every lane and movement, to ask what stands in the way.
// Rear wheels cut a corner, so the path of the rear axle counts as well.
class Ways {
    struct Step { float x, y, z, dx, dz, grade, pace; };
    static constexpr float cell = 4;
    std::vector<Step> steps;
    std::vector<uint32_t> start;
    float x0 = 0, z0 = 0;
    int columns = 0, rows = 0;

  public:
    Ways() = default;
    Ways(const Network &net, const Ground &g) : x0(g.x0), z0(g.z0), columns(int((g.x1 - g.x0) / cell) + 1), rows(int((g.z1 - g.z0) / cell) + 1) {
        std::vector<Step> all;
        float pace = 0;
        auto add = [&](P p, float y, P d, float grade) { if (g.inside(p.x, p.y, 1)) all.push_back({p.x, y, p.y, d.x, d.y, grade, pace}); };
        auto put = [&](const Network::Pose &q) { add(P{q.at.x, q.at.z}, q.at.y, q.dir, q.grade); };
        for (auto &l : net.links)
            if (!(l.flags & Network::Tunnel)) {
                pace = float(l.limit) / 3.6f;
                for (int k = 0; k < l.lanes; ++k)
                    for (float s = l.from; s <= l.end; s += 1) put(net.lane(l, s, k));
            }
        const float base = 2.8f;
        for (auto &t : net.turns) {
            const auto &a = net.links[size_t(t.from)], &b = net.links[size_t(t.to)];
            if (t.kind == Network::Around || (a.flags | b.flags) & Network::Tunnel) continue;
            pace = t.kind == Network::Through ? float(std::min(a.limit, b.limit)) / 3.6f : 8.f;
            P rear{1e9f, 0};
            auto follow = [&](const Network::Pose &q) {
                P front{q.at.x, q.at.z};
                if (rear.x > 1e8f) rear = front - q.dir * base;
                P d = simd_normalize(front - rear + P{1e-6f, 0});
                rear = front - d * base;
                add(rear, q.at.y, d, q.grade);
            };
            for (float s = std::max(a.from, t.leave - 3); s < t.leave; s += 1) follow(net.lane(a, s, t.la));
            for (float s = 0; s < t.length; s += 1) { auto q = net.through(t, s); put(q); follow(q); }
            for (float s = t.into; s < std::min(b.end, t.into + 8); s += 1) follow(net.lane(b, s, t.lb));
        }
        auto cellOf = [&](const Step &s) { return size_t(int((s.z - z0) / cell)) * size_t(columns) + size_t(int((s.x - x0) / cell)); };
        start.assign(size_t(columns) * rows + 1, 0);
        for (auto &s : all) ++start[cellOf(s) + 1];
        for (size_t i = 1; i < start.size(); ++i) start[i] += start[i - 1];
        steps.resize(all.size());
        auto at = start;
        for (auto &s : all) steps[at[cellOf(s)]++] = s;
    }
    // How far beside the nearest of these lines a point lies, of those whose road is at a height from low to high.
    // Returns `reach` if none comes closer.
    float beside(P p, float low, float high, float reach) const {
        float best = reach;
        int i0 = std::max(0, int((p.x - reach - .6f - x0) / cell)), i1 = std::min(columns - 1, int((p.x + reach + .6f - x0) / cell));
        int j0 = std::max(0, int((p.y - reach - .6f - z0) / cell)), j1 = std::min(rows - 1, int((p.y + reach + .6f - z0) / cell));
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i) {
                const size_t c = size_t(j) * size_t(columns) + size_t(i);
                for (uint32_t k = start[c]; k < start[c + 1]; ++k) {
                    const Step &s = steps[k];
                    if (s.y < low || s.y > high) continue;
                    P e = p - P{s.x, s.z}, d{s.dx, s.dz};
                    if (fabsf(simd_dot(e, d)) < .55f) best = std::min(best, fabsf(simd_dot(e, leftOf(d))));
                }
            }
        return best;
    }
    // The line that passes closest: how far away it is, its height beside the point, its way, slope and speed, and
    // how far to its left the point lies.
    struct Line { float far = 1e9f, y = 0; P dir{0, 0}; float grade = 0, pace = 0, side = 0; };
    Line nearest(P p, float low, float high, float reach) const {
        Line best;
        best.far = reach;
        int i0 = std::max(0, int((p.x - reach - x0) / cell)), i1 = std::min(columns - 1, int((p.x + reach - x0) / cell));
        int j0 = std::max(0, int((p.y - reach - z0) / cell)), j1 = std::min(rows - 1, int((p.y + reach - z0) / cell));
        for (int j = j0; j <= j1; ++j)
            for (int i = i0; i <= i1; ++i) {
                const size_t c = size_t(j) * size_t(columns) + size_t(i);
                for (uint32_t k = start[c]; k < start[c + 1]; ++k) {
                    const Step &s = steps[k];
                    P e = p - P{s.x, s.z}, d{s.dx, s.dz};
                    float far = simd_length(e);
                    if (far >= best.far) continue;
                    float y = s.y + s.grade * simd_dot(e, d);
                    if (y >= low && y <= high) best = {far, y, d, s.grade, s.pace, simd_dot(e, leftOf(d))};
                }
            }
        return best;
    }
};

// Pieces of road meet at slightly different heights, as at the end of a bridge. A step would throw a car into the
// air, so this lays asphalt from kerb to kerb wherever a wheel would meet one, until it has become a gentle ramp.
class Levelling {
    static constexpr float step = .5f, lean = .07f, reach = .62f;
    static constexpr float off = -2e6f, hole = -1e6f; // no road there: something else, or nothing at all
    const Network &net;
    const Ground &ground;
    const Ways &ways;
    Floor &floor;

  public:
    Mesh wedges;
    float highest = 0;

    Levelling(const Network &n, const Ground &g, const Ways &w, Floor &f) : net(n), ground(g), ways(w), floor(f) {
        for (int pass = 0; pass < 2; ++pass) {
            // Drive every way in thought, on all cores, to find the steps.
            const int count = int(net.links.size() + net.turns.size()), cores = std::clamp(int(std::thread::hardware_concurrency()), 1, 12);
            std::vector<std::vector<V>> found(static_cast<size_t>(cores));
            std::vector<std::thread> crew;
            for (int k = 0; k < cores; ++k)
                crew.emplace_back([&, k] { for (int i = k; i < count; i += cores) each(i, [&](const std::vector<Row> &way) { look(way, pass, found[size_t(k)]); }); });
            for (auto &t : crew) t.join();
            nodes.clear();
            cells.clear();
            for (auto &list : found) for (V p : list) seed(p);
            spread();
            soften();
            const size_t before = wedges.size();
            pave();
            if (!pass) for (size_t i = 0; i < net.links.size(); ++i) span(net.links[i]);
            floor.add(wedges.data() + before, wedges.size() - before);
            floor.settle();
        }
        nodes.clear();
        cells.clear();
    }
    // Paint that a ramp has covered comes up to its surface.
    void lift(Vert *v, size_t count) const {
        for (size_t i = 0; i < count; ++i) {
            Vert &p = v[i];
            const int kind = int(p.kind + .5f);
            if ((kind != Paint && kind != 12) || !floor.covered(p.x, p.z)) continue;
            auto h = floor.under(p.x, p.z, p.y + .9f, 0);
            if (h.found && h.y > p.y - .012f) p.y = h.y + .012f;
        }
    }

  private:
    struct Row { V at; P left; };
    // The lanes of a street, or one movement through a junction with the last and first metres of its streets.
    template <class Do> void each(int i, Do fn) const {
        std::vector<Row> way;
        auto put = [&](const Network::Pose &q) { way.push_back({q.at, leftOf(q.dir)}); };
        if (i < int(net.links.size())) {
            const auto &l = net.links[size_t(i)];
            if (l.flags & Network::Tunnel) return;
            for (int k = 0; k < l.lanes; ++k) {
                way.clear();
                for (float s = l.from; s <= l.end; s += step) put(net.lane(l, s, k));
                fn(way);
            }
            return;
        }
        const auto &t = net.turns[size_t(i) - net.links.size()];
        const auto &a = net.links[size_t(t.from)], &b = net.links[size_t(t.to)];
        if (t.kind == Network::Around || (a.flags | b.flags) & Network::Tunnel) return;
        for (float s = std::max(a.from, t.leave - 2); s < t.leave - .2f; s += step) put(net.lane(a, s, t.la));
        for (float s = 0; s < t.length; s += step) put(net.through(t, s));
        for (float s = t.into; s < std::min(b.end, t.into + 2); s += step) put(net.lane(b, s, t.lb));
        fn(way);
    }
    float height(const Row &r, float side) const {
        P p = P{r.at.x, r.at.z} + r.left * side;
        auto h = floor.about(p.x, p.y, r.at.y, reach);
        return !h.found ? hole : h.road ? h.y : off;
    }
    // Steps along either wheel track, and across the lane.
    void look(const std::vector<Row> &way, bool again, std::vector<V> &found) const {
        float last[2] = {off, off};
        for (size_t i = 0; i < way.size(); ++i) {
            const Row &r = way[i];
            if (!ground.inside(r.at.x, r.at.z, 6) || (again && !floor.covered(r.at.x, r.at.z, true))) { last[0] = last[1] = off; continue; }
            auto note = [&](float side, float h) { found.push_back(V{r.at.x + r.left.x * side, h > hole ? h : r.at.y, r.at.z + r.left.y * side}); };
            for (int k = 0; k < 2; ++k) {
                const float side = k ? -.75f : .75f, h = height(r, side), b = last[k];
                if (h > hole && b > hole ? fabsf(h - b - (r.at.y - way[i - 1].at.y)) > .05f : h != off && b != off && (h > hole) != (b > hole)) note(side, h);
                last[k] = h;
            }
            if (i % 4) continue;
            float before = height(r, 1.8f);
            for (float side : {1.3f, .75f, .25f, -.25f, -.75f, -1.3f, -1.8f}) {
                const float h = height(r, side);
                if (h > hole && before > hole && fabsf(h - before) > .09f) note(side, h);
                before = h;
            }
        }
    }

    // Points of a half-metre grid on the road, each with what has to be laid on it.
    struct Node { int i, j; float road, fill; int next[4]; bool empty; P dir; float grade, fall, level, most; };
    std::vector<Node> nodes;
    std::unordered_map<uint64_t, std::vector<int>> cells;
    P place(int i, int j) const { return {float(i) * step, float(j) * step}; }
    // The grid point on the road at about a height, or -2 where there is no road.
    int node(int i, int j, float y) {
        auto &here = cells[uint64_t(uint32_t(i)) << 32 | uint32_t(j)];
        for (int k : here) if (fabsf(nodes[size_t(k)].level - y) < .95f) return nodes[size_t(k)].fill < 0 ? -2 : k;
        const P p = place(i, j);
        Node n{i, j, y, -1, {-1, -1, -1, -1}, false, {0, 0}, 0, lean, y, 0};
        if (ground.inside(p.x, p.y, 4)) {
            const auto w = ways.nearest(p, y - .95f, y + .95f, 3.2f);
            const bool near = w.far < 3.2f;
            auto h = floor.about(p.x, p.y, near ? w.y : y, reach);
            // A point can fall into the seam between two triangles.
            for (P d : {P{.03f, .01f}, P{-.02f, .03f}, P{-.01f, -.03f}}) if (near && !(h.found && h.road)) h = floor.about(p.x + d.x, p.y + d.y, w.y, reach);
            if (near && h.found && h.road) { n.road = h.y; n.fill = 0; }
            else if (!h.found && w.far < 1.8f) { n.road = w.y - reach; n.fill = 0; n.empty = true; }
            if (near) { n.dir = w.dir; n.grade = w.grade; n.fall = std::clamp(.75f / w.pace, .028f, .075f); n.level = w.y; }
            // No street lies much above its line, and beside the lanes the filling runs out.
            n.most = std::min(w.y + reach - n.road, std::max(0.f, 2.7f - w.far) * .32f);
            for (int k : here) if (n.fill == 0 && nodes[size_t(k)].fill >= 0 && fabsf(nodes[size_t(k)].road - n.road) < .02f) return k;
        }
        here.push_back(int(nodes.size()));
        nodes.push_back(n);
        return n.fill < 0 ? -2 : int(nodes.size()) - 1;
    }
    int beside(int k, int side) {
        static constexpr int di[] = {1, 0, -1, 0}, dj[] = {0, 1, 0, -1};
        if (nodes[size_t(k)].next[side] == -1) {
            const Node n = nodes[size_t(k)];
            const float y = n.empty ? n.level : n.road;
            const int o = node(n.i + di[side], n.j + dj[side], y + n.grade * simd_dot(P{float(di[side]), float(dj[side])}, n.dir) * step);
            nodes[size_t(k)].next[side] = o;
            if (o >= 0) nodes[size_t(o)].next[(side + 2) % 4] = k;
        }
        return nodes[size_t(k)].next[side];
    }
    std::priority_queue<std::pair<float, int>> queue;
    // What a point needs because of a neighbour: enough to meet it at a gentle slope. Where the street itself goes
    // downhill, the filling goes down with it.
    void fill(int from, int to) {
        const Node &a = nodes[size_t(from)];
        Node &b = nodes[size_t(to)];
        const P e = place(b.i, b.j) - place(a.i, a.j);
        const float along = simd_dot(e, b.dir), across = fabsf(simd_dot(e, leftOf(b.dir))), even = simd_length_squared(b.dir) > .5f ? fabsf(along) * b.fall + across * lean : step * lean;
        const float drop = a.road - b.road;
        const float need = std::min(b.most, a.fill + (drop > .02f + fabsf(b.grade * along) ? drop : std::min(drop, 0.f)) - even);
        if (need > b.fill + .002f) { b.fill = need; queue.push({need, to}); }
    }
    void seed(V p) {
        const int i = int(floorf(p.x / step)), j = int(floorf(p.z / step));
        for (int a = -1; a <= 2; ++a)
            for (int b = -1; b <= 2; ++b) {
                const int k = node(i + a, j + b, p.y);
                for (int side = 0; k >= 0 && side < 4; ++side) if (int o = beside(k, side); o >= 0) { fill(k, o); fill(o, k); }
            }
    }
    void spread() {
        while (!queue.empty()) {
            const auto [need, k] = queue.top();
            queue.pop();
            if (need < nodes[size_t(k)].fill - .001f) continue;
            for (int side = 0; side < 4; ++side) if (int o = beside(k, side); o >= 0) { fill(k, o); fill(o, k); }
        }
    }
    // Round off where the ramps begin and end.
    void soften() {
        std::vector<int> ring, all;
        for (size_t k = 0; k < nodes.size(); ++k) if (nodes[k].fill > .004f) ring.push_back(int(k));
        std::vector<uint8_t> in(nodes.size(), 0);
        for (int k : ring) in[size_t(k)] = 1;
        all = ring;
        for (int turn = 0; turn < 3; ++turn) {
            std::vector<int> more;
            for (int k : ring)
                for (int side = 0; side < 4; ++side)
                    if (int o = beside(k, side); o >= 0) { in.resize(nodes.size(), 0); if (!in[size_t(o)]) { in[size_t(o)] = 1; more.push_back(o); } }
            all.insert(all.end(), more.begin(), more.end());
            ring = std::move(more);
        }
        std::vector<float> now(all.size());
        for (int turn = 0; turn < 8; ++turn) {
            for (size_t q = 0; q < all.size(); ++q) {
                const Node &n = nodes[size_t(all[q])];
                float sum = 0;
                for (int side = 0; side < 2; ++side) { // both ways along each axis, so that slopes stay
                    const int a = n.next[side], b = n.next[side + 2];
                    if (a >= 0 && b >= 0) sum += nodes[size_t(a)].road + nodes[size_t(a)].fill + nodes[size_t(b)].road + nodes[size_t(b)].fill - 2 * (n.road + n.fill);
                }
                now[q] = std::clamp(n.fill + sum * .16f, 0.f, std::max(0.f, n.most));
            }
            for (size_t q = 0; q < all.size(); ++q) nodes[size_t(all[q])].fill = now[q];
        }
    }
    void face(V a, V b, V c, int kind) {
        V k = simd_cross(b - a, c - a);
        if (simd_length_squared(k) < 1e-10f) return;
        k = simd_normalize(k);
        if (kind == Earth && k.y < 0) k = -k;
        const float grey = kind == Earth ? 1 : .42f;
        for (V v : {a, b, c}) wedges.push_back({v.x, v.y, v.z, float(kind), k.x, k.y, k.z, kind == Earth ? 1 : code(Precast, Matte), v.x, v.z, 0, 0, grey, grey, grey, 0});
    }
    // Its side, where the road ends beside it.
    void wall(V p, V q, float deep) {
        const V low{0, -deep, 0};
        face(p, q, q + low, Solid);
        face(p, q + low, p + low, Solid);
    }
    // One patch of asphalt for every square of the grid that has anything to fill, cut off along the kerb.
    void pave() {
        constexpr float thin = .012f;
        for (size_t k = 0, count = nodes.size(); k < count; ++k) {
            if (nodes[k].fill <= thin) continue;
            highest = std::max(highest, nodes[k].empty ? 0.f : nodes[k].fill);
            for (int turn = 0; turn < 4; ++turn) {
                // The four corners from this one on, going round.
                int q[4] = {int(k), -2, -2, -2};
                q[1] = beside(q[0], turn);
                q[3] = beside(q[0], (turn + 1) % 4);
                q[2] = q[1] >= 0 ? beside(q[1], (turn + 1) % 4) : q[3] >= 0 ? beside(q[3], turn) : -2;
                // Each square belongs to its first corner that has something to fill.
                bool mine = true;
                for (int c = 1; c < 4; ++c) mine = mine && !(q[c] >= 0 && nodes[size_t(q[c])].fill > thin && q[c] < q[0]);
                if (!mine) continue;
                static constexpr int di[] = {1, 0, -1, 0}, dj[] = {0, 1, 0, -1};
                const Node &n = nodes[k];
                const int t = (turn + 1) % 4;
                const P at[4] = {place(n.i, n.j), place(n.i + di[turn], n.j + dj[turn]), place(n.i + di[turn] + di[t], n.j + dj[turn] + dj[t]), place(n.i + di[t], n.j + dj[t])};
                V shape[8];
                float deep[8];
                bool rim[8];
                int size = 0;
                auto top = [&](P p, const Node &c, float road, bool edge) {
                    shape[size] = V{p.x, road + c.fill + (c.fill > .004f ? .003f : -.004f), p.y};
                    deep[size] = c.empty ? .5f : c.fill;
                    rim[size++] = edge;
                };
                for (int c = 0; c < 4; ++c) {
                    const int a = q[c], b = q[(c + 1) % 4];
                    if (a >= 0) top(at[c], nodes[size_t(a)], nodes[size_t(a)].road, false);
                    if ((a >= 0) == (b >= 0)) continue;
                    // The kerb crosses this side of the square.
                    const Node &in = nodes[size_t(a >= 0 ? a : b)];
                    P from = at[a >= 0 ? c : (c + 1) % 4], to = at[a >= 0 ? (c + 1) % 4 : c];
                    float lo = 0, hi = 1, y = in.road;
                    for (int it = 0; it < 5 && !in.empty; ++it) {
                        const float u = (lo + hi) / 2;
                        const P p = from + (to - from) * u;
                        const auto h = floor.about(p.x, p.y, y, .3f);
                        if (h.found && h.road) { lo = u; y = h.y; } else hi = u;
                    }
                    top(from + (to - from) * lo, in, y, true);
                }
                for (int c = 1; c + 1 < size; ++c) face(shape[0], shape[c], shape[c + 1], Earth);
                for (int c = 0; c < size; ++c)
                    if (const int o = (c + 1) % size; rim[c] && rim[o] && std::max(deep[c], deep[o]) > .02f) wall(shape[c], shape[o], std::max(deep[c], deep[o]) + .06f);
            }
        }
    }
    // A lane over the gap between two decks: asphalt from one to the other.
    void span(const Network::Link &l) {
        if (!(l.flags & Network::Bridge) || l.flags & Network::Tunnel) return;
        for (int lane = 0; lane < l.lanes; ++lane) {
            constexpr int m = 11;
            const float half = 2.6f, wide = 2 * half / (m - 1);
            std::vector<std::array<V, m>> grid;
            float bare = 0;
            for (float s = l.from; s <= l.end; s += 1) {
                const auto q = net.lane(l, s, lane);
                const P n = leftOf(q.dir);
                std::array<float, m> h;
                for (int j = 0; j < m; ++j) {
                    const float side = half - wide * float(j);
                    const auto f = floor.about(q.at.x + n.x * side, q.at.z + n.y * side, q.at.y, reach);
                    h[size_t(j)] = f.found ? f.y : hole;
                }
                bare += h[m / 2] == hole;
                std::array<V, m> row;
                for (int j = 0; j < m; ++j) {
                    int a = j, b = j;
                    while (a >= 0 && h[size_t(a)] == hole) --a;
                    while (b < m && h[size_t(b)] == hole) ++b;
                    const float u = b > a ? float(j - a) / float(b - a) : 0;
                    const float y = a < 0 && b >= m ? q.at.y : a < 0 ? h[size_t(b)] : b >= m || a == b ? h[size_t(a)] : h[size_t(a)] * (1 - u) + h[size_t(b)] * u;
                    const float side = half - wide * float(j);
                    row[size_t(j)] = V{q.at.x + n.x * side, y + .004f, q.at.z + n.y * side};
                }
                grid.push_back(row);
            }
            if (bare < 14) continue;
            for (size_t i = 0; i + 1 < grid.size(); ++i)
                for (size_t j = 0; j + 1 < m; ++j) {
                    face(grid[i][j], grid[i][j + 1], grid[i + 1][j + 1], Earth);
                    face(grid[i][j], grid[i + 1][j + 1], grid[i + 1][j], Earth);
                }
        }
    }
};
} // namespace street
