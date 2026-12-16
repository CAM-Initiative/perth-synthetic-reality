// Inspect the sign silhouettes, lens channels and directions submitted to Metal.
#include "../src/motor_streets.hpp"
#include <cassert>
#include <cstdio>

using Mesh = std::vector<float>;

// Include backing plates and signs below signals. A white rectangle
// behind a ring extends beyond this radius even if the ring itself fits.
static void checkDisc(const Mesh &mesh, V centre, V right, float radius) {
    int rim = 0, red = 0;
    for (size_t i = 0; i < mesh.size(); i += 16) {
        V relative = V{mesh[i], mesh[i + 1], mesh[i + 2]} - centre;
        if (relative.y < -radius - .04f) // post or supplementary AREA panel
            continue;
        float r = simd_length(motor::Point{simd_dot(relative, right), relative.y});
        assert(r <= radius + .0002f);
        rim += r > radius - .0002f;
        red += mesh[i + 12] > .8f && mesh[i + 13] < .13f;
    }
    assert(rim && red);
}

static void checkSigns() {
    Mesh mesh;
    motor::Masonry sign{mesh, {0, 0, 0}, {0, 0, 1}};
    for (bool area : {false, true}) {
        motor::speedSign(sign, area ? @"40" : @"60", area);
        checkDisc(mesh, V{0, 2.55f, 0}, sign.right, .40f);
        mesh.clear();
    }
    motor::noLeftTurn(sign);
    checkDisc(mesh, V{0, drive::surface + .15f + 2.37f, 0}, sign.right, .287f);
    mesh.clear();
    driveSigns(mesh, [](V origin) { return origin.x > 750; });
    float a = drive::heading(805) * rad - .18f;
    V fixed{805, drive::surface + 2.64f, drive::center(805) + 1.073f * 4.95f};
    checkDisc(mesh, fixed, V{cos(a), 0, sin(a)}, .40f);
}

static void checkHeads() {
    motor::World world;
    world.load();
    motor::Streets streets;
    constexpr auto side = motor::Streets::resolution;
    streets.mask = motor::Streets::unzip("geo/street-cover.gz", side * side);
    assert(streets.mask.length == side * side);
    world.filterParking(static_cast<const uint8_t *>(streets.mask.bytes));
    Mesh mesh;
    streets.load(world, mesh);
    struct Head {
        motor::Point p;
        int group, lenses;
    };
    std::vector<Head> heads;
    for (size_t i = 0; i < mesh.size(); i += 16) {
        if (mesh[i + 3] != 42)
            continue;
        int code = int(mesh[i + 7]);
        assert(code && code == mesh[i + 7] && std::abs(code) <= 9);
        int lens = (std::abs(code) - 1) % 3;
        int group = (code < 0 ? -1 : 1) * ((std::abs(code) - 1) / 3 + 1);
        motor::Point p{mesh[i], mesh[i + 2]}, facing{mesh[i + 4], mesh[i + 6]};
        auto &lines = motor::Signals::lines;
        auto stop = std::find_if(std::begin(lines), std::end(lines), [=](auto &s) { return s.group == group; });
        assert(stop != std::end(lines));
        assert(simd_distance(p, stop->centre) < 50);
        assert(simd_dot(facing, stop->direction) < -.99f);
        float red = mesh[i + 12], green = mesh[i + 13];
        assert(lens == 0 ? green > red : lens == 1 ? red > green && green > .4f : red > .9f && green < .1f);
        auto head = std::find_if(heads.begin(), heads.end(), [=](auto &h) { return simd_distance(p, h.p) < .5f; });
        if (head == heads.end())
            heads.push_back({p, group, 1 << lens});
        else {
            assert(head->group == group);
            head->lenses |= 1 << lens;
        }
    }
    for (auto &h : heads)
        assert(h.lenses == 7);
    for (auto &stop : motor::Signals::lines) {
        int count = std::count_if(heads.begin(), heads.end(), [&](auto &h) { return h.group == stop.group; });
        assert(count >= (stop.group > 0 ? 2 : 1));
    }
    printf("%zu timed heads, all three lenses aligned to each approach. Circular signs passed.\n", heads.size());
}

int main() {
    @autoreleasepool {
        checkSigns();
        checkHeads();
    }
}
