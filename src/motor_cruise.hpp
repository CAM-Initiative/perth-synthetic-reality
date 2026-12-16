#pragma once
#include "motor_world.hpp"

namespace motor {
// The in-bounds part of the supplied westbound drive. Stations are measured
// along the mapped carriageways, not frames or seconds: braking for another
// driver must not advance the target around a corner.
struct Foreshore {
    std::vector<Point> line;
    int station = 0;
    double remainder = 0;
    float pedal = 0;

    // Nodes in portable/drive.gz in the order seen in the dashcam. Follow
    // the directed edges, including both sides of the Narrows underpass.
    static constexpr int nodes[] = {
        108,  109,  2115,                                           // Plain St
        1242, 2812, 511,  512,  2790, 2791, 1890, 1891, 1990, 1991, // Riverside Dr
        2811, 4,    5,    2271,                                     // Barrack St
        1376, 1377, 2940, 2468, 2469, 1701,                         // The Esplanade
        1931, 1865, 1967, 1934, 1988, 1989, 1996,                   // William St
        1997, 1702, 1992, 1993, 2601, 91,   92,                     // Birdiya Dr
        2803, 2605, 2606, 2845, 2846, 2847, 89                      // Mounts Bay Rd to map clip
    };
    struct Section {
        int metre;
        const char *street;
        float speed;
    };
    static constexpr Section sections[] = {{0, "Plain Street", 6},         {30, "Riverside Drive", 12.8f},
                                           {1557, "Barrack Street", 9.1f}, {1738, "The Esplanade", 10.5f},
                                           {2058, "William Street", 9.6f}, {2345, "Birdiya Drive", 15.1f},
                                           {3312, "Mounts Bay Road", 16.f}};
    static const Section &section(int s) {
        auto *part = sections;
        for (auto &entry : sections)
            if (s >= entry.metre)
                part = &entry;
        return *part;
    }
    // Signed metres left of the mapped centre. Lane changes start ahead
    // of the two left turns and end before the single-lane sections.
    static float offset(float s) {
        struct Lane {
            float s, d;
        };
        constexpr Lane key[] = {{0, -1.45f},   {24, -1.45f},  {48, 1.57f},   {852, 1.57f},  {879, 0},
                                {904, -.61f},  {922, -.16f},  {945, 1.57f},  {1512, 1.57f}, {1540, .7f},
                                {1560, 1.61f}, {1632, 1.61f}, {1675, 3.26f}, {1726, 3.26f}, {1745, 1.63f},
                                {2048, 1.63f}, {2068, 4.6f},  {2091, 4.6f},  {2120, 3.28f}, {2147, 3.5f},
                                {2200, 1.78f}, {2400, 1.7f},  {2447, 0},     {3015, 0},     {3053, 1.58f},
                                {3175, 1.58f}, {3210, 0},     {3535, 0},     {3580, 1.62f}};
        for (size_t i = 1; i < std::size(key); ++i) {
            auto a = key[i - 1], b = key[i];
            if (s <= b.s)
                return a.d + (b.d - a.d) * smooth((s - a.s) / (b.s - a.s));
        }
        return key[std::size(key) - 1].d;
    }

    void build(const World &world) {
        std::vector<World::Stop> road;
        for (size_t i = 0; i < std::size(nodes); ++i) {
            int node = nodes[i];
            auto &choices = world.exits.at(node);
            auto to = [&](const World::Exit &turn) {
                auto &r = world.roads[turn.road];
                return turn.dir == 1 && (i + 1 == std::size(nodes) ? r.b < 0 : r.b == nodes[i + 1]);
            };
            auto next = std::find_if(choices.begin(), choices.end(), to);
            if (next == choices.end())
                throw std::runtime_error("Disconnected foreshore route in portable/drive.gz");
            auto &r = world.roads[next->road];
            float base = road.empty() ? -12.f : road.back().distance;
            for (auto &stop : r.path)
                if (road.empty() || stop.distance > 0)
                    road.push_back({stop.p, base + stop.distance});
        }
        if (road.back().distance < 4872 || road.back().distance > 4875)
            throw std::runtime_error("Unexpected foreshore road geometry");
        auto centre = [&](float s) {
            auto b = std::lower_bound(road.begin() + 1, road.end(), s,
                                      [](auto &p, float x) { return p.distance < x; });
            auto &a = *(b - 1);
            return a.p + (b->p - a.p) * ((s - a.distance) / (b->distance - a.distance));
        };
        // Resample at one metre and round off survey kinks without
        // smoothing across the median. Leave room for the bonnet at the cut.
        std::vector<Point> track;
        for (int s = 0; s < road.back().distance - 4; s++) {
            Point f = simd_normalize(centre(s + 3) - centre(s - 3));
            track.push_back(centre(s) + left(f) * offset(s));
        }
        for (int i = 0; i < int(track.size()); ++i) {
            int radius = 6;
            for (int turn : {30, 1738, 2058})
                radius = std::max(radius, 18 - std::max(0, abs(i - turn) - 8));
            radius = std::min({radius, i, int(track.size()) - 1 - i});
            Point sum = {0, 0};
            for (int j = -radius; j <= radius; ++j)
                sum += track[i + j] * float(radius + 1 - abs(j));
            line.push_back(sum / float((radius + 1) * (radius + 1)));
        }
    }
    int end() const { return int(line.size()) - 1; }
    Point direction(int s) const {
        return simd_normalize(line[std::min(s + 2, end())] - line[std::max(0, s - 2)]);
    }
    void start(World &world) {
        if (line.empty())
            build(world);
        station = 0;
        remainder = 0;
        pedal = 0;
        Point f = direction(0);
        world.player = {line[0].x, line[0].y, atan2f(f.x, -f.y), 4.8f};
        world.seedTraffic();
    }

    // Run the traffic updates and steering at the same cadence on every
    // Mac. Variable frame steps used to leave conflicting turns deadlocked
    // near William St at some refresh rates. Manual driving stays immediate.
    bool advance(World &world, float dt) {
        constexpr double tick = 1. / 60;
        remainder += dt;
        while (remainder >= tick) {
            float steer = 0;
            if (!control(world, pedal, steer)) {
                world.player.speed = world.player.lateral = pedal = 0;
                return false;
            }
            world.step(float(tick), pedal, steer, false);
            remainder -= tick;
        }
        return true;
    }

  private:
    bool control(const World &world, float &throttle, float &steer) {
        auto &car = world.player;
        Point p = car.point(), f = forward(car.yaw);
        while (station < end() &&
               simd_distance_squared(p, line[station + 1]) < simd_distance_squared(p, line[station]))
            ++station;
        float remaining = end() - station;
        if (remaining < 1.5f && car.speed < .6f)
            return false;
        // Limit lateral acceleration on the approach, not just at the apex.
        float target = section(station).speed;
        for (int j = 0; j <= 60; j += 3) {
            int k = station + j;
            if (k + 5 >= end())
                break;
            float curve = simd_length(direction(k + 5) - direction(std::max(0, k - 5))) * .1f;
            float safe = std::min(section(k).speed, sqrtf(2.45f / std::max(curve, .001f)));
            target = std::min(target, sqrtf(safe * safe + 4.8f * std::max(0, j - 6)));
        }
        target = std::min(target, sqrtf(3.1f * remaining));
        // Watch the upcoming lane, including traffic around a bend. Ignore
        // the freeway deck above the car and the adjacent carriageway.
        for (auto &other : world.traffic) {
            if (other.edge < 0 || !World::sameLevel(car, other) ||
                simd_distance_squared(other.point(), p) > 2500)
                continue;
            float ahead = simd_dot(other.point() - p, f);
            if (ahead <= 0)
                continue;
            for (int j = 1; j <= 48 && station + j <= end(); j += 2) {
                if (simd_distance_squared(line[station + j], other.point()) > 6.25f)
                    continue;
                float gap = std::max(0.f, float(j) - 5.4f);
                float flow =
                    std::max(0.f, simd_dot(direction(station + j), forward(other.yaw)) * other.speed);
                target = std::min(target, std::min(gap / 1.05f, sqrtf(flow * flow + 7.f * gap)));
                break;
            }
        }
        float stop = Signals::gap(world.signals.heads(), p, f, car.speed);
        if (stop < 90)
            target = std::min(target, Signals::limit(stop));
        float aim = std::min(12.f, 3.55f + .50f * std::max(0.f, car.speed));
        int k = std::min(station + int(aim), end() - 1);
        Point delta = line[k] + (line[k + 1] - line[k]) * (aim - floorf(aim)) - p;
        float curvature = -2 * simd_dot(delta, left(f)) / std::max(2.f, simd_length_squared(delta));
        steer = atanf(2.7f * curvature) * (1 + car.speed / 10.f) / .55f;
        float accel = std::clamp((target - car.speed) * 1.55f, -5.5f, 2.65f) + .0033f * car.speed * car.speed;
        throttle = accel / (accel >= 0 ? 10.f : 14.f);
        // At walking speed neutral lets rolling resistance bring the car
        // to rest. Holding the reverse control would back it up.
        if (target == 0 && car.speed < .5f)
            throttle = 0;
        return true;
    }
};
} // namespace motor
