// Offline checks for the driver, moving traffic, and parked vehicle LOD.
#include "../src/drive.hpp"
#include <cassert>
#include <cstdio>

static void checkMesh(const std::vector<float> &mesh, int model) {
    assert(!mesh.empty() && mesh.size() % 48 == 0);
    int left = 0, right = 0, wheels = 0, lamps = 0;
    auto xyz = [](const float *v) -> V { return {v[0], v[1], v[2]}; };
    for (size_t i = 0; i < mesh.size(); i += 16) {
        auto p = mesh.data() + i;
        for (int k = 0; k < 16; k++)
            assert(std::isfinite(p[k]));
        assert(fabsf(simd_length(xyz(p + 4)) - 1) < .001f);
        assert(fabsf(p[0]) < 1.2f && fabsf(p[2]) < 2.55f);
        assert(p[1] >= drive::surface - .001f && p[1] < drive::surface + 1.85f);
        assert(p[10] == 0 && p[11] == 0);
        if (p[8] > 0) {
            assert(fabsf(p[8] - drive::surface - (model == 1 ? .372f : .344f)) < .0001f);
            assert(fabsf(fabsf(p[9]) - 1.44f) < .0001f);
            wheels |= 1 << ((p[0] < 0 ? 2 : 0) + (p[9] < 0 ? 1 : 0));
        } else if (p[8] < 0) {
            assert(p[3] == 3 && (p[7] == 40 + model || p[7] == 43 + model));
            assert(fabsf(p[15]) < 2.1f && p[9] > .69f && p[9] < 1.65f);
            if (p[15] > -.5f && p[15] < 1)
                p[8] < -2 ? ++left : ++right;
        }
        if (p[3] == 14 && p[7] > 0)
            lamps |= p[2] < 0 ? 1 : 2;
    }
    assert(left && right && wheels == 15 && lamps == 3);
}

int main() {
    int models = 0;
    size_t count = 0;
    for (const auto &finish : drive::fleet) {
        std::vector<float> mesh;
        driveCar(mesh, 0, drive::surface, 0, 0, finish.paint, finish.model);
        auto distant = parkedCarMesh(mesh);
        checkMesh(mesh, finish.model);
        checkMesh(distant, finish.model);
        assert(distant.size() < mesh.size() / 2);
        if (count++)
            models |= 1 << finish.model;
    }
    assert(models == 7);
    for (size_t i = 0; i < 160; ++i) {
        size_t index = drive::trafficFinish(i);
        assert(index > 0 && index < count && index != drive::trafficFinish(i + 1));
    }
    auto traffic = drive::traffic();
    for (size_t i = 0; i < traffic.size(); i += 16)
        assert(traffic[i + 10] <= -101 && traffic[i + 10] > -101 - drive::count);
    printf("%zu fleet finishes, sedan, crossover and wagon with four rolling wheels and cabin glass\n", count);
}
