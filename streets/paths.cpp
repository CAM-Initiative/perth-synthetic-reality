// Writes the middle of every lane and turning path as x, height, z and the number of its line, for ground.py. The number is
// below zero where only buses go.
// clang++ -std=c++20 -O2 streets/paths.cpp -lz -o build/paths && build/paths build/streets/paths.f32
#include "../src/street_network.hpp"
#include <cstdio>

int main(int argc, char **argv) {
    using namespace street;
    if (argc != 2)
        return 2;
    const Pack ground{"streets/ground.gz"}, network{"streets/network.gz"};
    const Ground level{ground};
    const Network net{network, level};
    std::vector<float> out;
    float line = 0;
    bool buses = false;
    auto add = [&](const Network::Pose &q) { out.insert(out.end(), {q.at.x, q.at.y, q.at.z, buses ? -1 - line : line}); };
    for (auto &l : net.links) {
        if (l.flags & Network::Tunnel)
            continue;
        buses = l.flags & Network::BusOnly;
        for (int k = 0; k < l.lanes; ++k, ++line)
            for (float s = l.from; s < l.end + .99f; ++s)
                add(net.lane(l, std::min(s, l.end), k));
    }
    for (auto &t : net.turns) {
        if (net.links[size_t(t.from)].flags & net.links[size_t(t.to)].flags & Network::Tunnel)
            continue;
        buses = (net.links[size_t(t.from)].flags | net.links[size_t(t.to)].flags) & Network::BusOnly;
        for (float s = 0; s < t.length + .74f; s += .75f)
            add(net.through(t, std::min(s, t.length)));
        ++line;
    }
    FILE *f = fopen(argv[1], "wb");
    if (!f || fwrite(out.data(), 4, out.size(), f) != out.size() || fclose(f))
        return 1;
    printf("%zu lines, %zu places\n", size_t(line), out.size() / 4);
}
