// Native mesh checks. Compile without fast-math to test for non-finite values.
#include "../src/motor_streets.hpp"
#include <cassert>
#include <cstdio>
#include <set>

int main() {
    @autoreleasepool {
        motor::World world;
        world.load();
        bool first = true;
        puts("{");
        auto check = [&](const char *name, auto build, bool paving = false) {
            std::vector<float> v, again;
            build(v);
            build(again);
            assert(!v.empty() && v.size() % 48 == 0 && v == again);
            std::set<int> materials;
            auto xyz = [&](size_t i) -> V { return {v[i], v[i + 1], v[i + 2]}; };
            int bad = 0, blocked = 0;
            for (size_t i = 0; i < v.size(); i += 16) {
                for (int k = 0; k < 16; k++)
                    assert(std::isfinite(v[i + k]));
                assert(fabsf(simd_length(xyz(i + 4)) - 1) < .001f);
                materials.insert(int(v[i + 3]));
                if (i % 48 == 0 &&
                    simd_length_squared(simd_cross(xyz(i + 16) - xyz(i), xyz(i + 32) - xyz(i))) < 1.e-16f)
                    ++bad;
                V p = xyz(i);
                // Permit the paving and paint at road level, but no low obstacles.
                float height = p.y - world.height(p.x, p.z);
                if ((p.y < 5.5f || (height > .21f && height < 3.f)) && (!paving || height > .21f) &&
                    world.onRoad(p.x, p.z, .05f))
                    ++blocked;
            }
            printf("%s \"%s\": {\"triangles\": %zu, \"materials\": %zu, \"bytes\": %zu, \"degenerates\": %d, "
                   "\"onRoad\": %d, \"deterministic\": true, \"unitNormals\": true, \"finite\": true}",
                   first ? "" : ",\n", name, v.size() / 48, materials.size(), v.size() * sizeof(float), bad,
                   blocked);
            fflush(stdout);
            first = false;
            assert(!bad && !blocked);
        };
        check("perthStation", [&](auto &v) { motor::perthStation(v, world); });
        check("jettyFerry", [&](auto &v) { motor::jettyFerry(v); });
        check("civicTerrace", [&](auto &v) { motor::civicTerrace(v, world); });
        check("bells", [&](auto &v) { motor::swanBells(v, world); });
        check("ritz", [&](auto &v) { motor::ritzQuay(v, world); });
        check("doubletree", [&](auto &v) { motor::doubleTree(v, world); });
        check("pines", [&](auto &v) { motor::quayPines(v, world); });
        check(
            "barrack",
            [&](auto &v) {
                std::vector<F4> lights;
                motor::barrack::streets(v, world, lights);
            },
            true);
        check(
            "signs",
            [&](auto &v) {
                std::vector<F4> lights;
                motor::riversideSigns(v, world, lights);
            },
            true);
        check(
            "esplanade",
            [&](auto &v) {
                std::vector<F4> lights;
                motor::esplanade(v, world, lights);
            },
            true);
        check(
            "langley",
            [&](auto &v) {
                std::vector<F4> lights;
                std::array<std::vector<float>, 2> palms;
                motor::eastRiverside(v, world, lights, palms);
            },
            true);
        check(
            "birdiya",
            [&](auto &v) {
                std::vector<F4> lights;
                std::array<std::vector<float>, 2> palms;
                motor::birdiya(v, world, lights, palms);
            },
            true);
        puts("\n}");
    }
}
