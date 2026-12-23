#pragma once
#include "motor_furniture.hpp"
#include "motor_heritage.hpp"
#include "motor_riverside.hpp"
#include "motor_river_signs.hpp"
#include "motor_ritz.hpp"
#include "motor_doubletree.hpp"
#include "motor_bells.hpp"
#include "motor_barrack.hpp"
#include "motor_pines.hpp"
#include "motor_east.hpp"
#include "motor_esplanade.hpp"
#include "motor_birdiya.hpp"
#include "motor_perth_station.hpp"
#include "motor_ferry.hpp"
#include "motor_civic.hpp"
#include "street_trees.hpp"
#include <array>
#include <fstream>
#include <iostream>

namespace motor {
struct Streets {
    const street::Scene *scene = nullptr;
    static constexpr int resolution = 8192;
    std::array<std::vector<float>, 5> plants;
    struct Planted { float x, y, z, height; int kind; uint32_t seed; };
    std::vector<Planted> grove; // leafy trees by species, for the street-level models
    static constexpr float tall[] = {11.59f, 9.61f, 14.05f, 9.24f, 10.3f}; // of the older models
    std::array<std::vector<float>, 2> riverPalms;
    NSData *mask;
    std::vector<F4> lights;
    // Neighbour lookup for survey duplicates, inferred trees and parked cars.
    struct Index {
        std::unordered_map<int, std::vector<Point>> cells;
        static int key(Point q) { return int(floorf(q.x / 5)) + 4096 * int(floorf(q.y / 5)); }
        void insert(Point q) { cells[key(q)].push_back(q); }
        bool close(Point q, float radius) const {
            for (int a = -1; a <= 1; ++a)
                for (int b = -1; b <= 1; ++b) {
                    auto it = cells.find(key(q) + a + 4096 * b);
                    if (it == cells.end())
                        continue;
                    for (auto p : it->second)
                        if (simd_length_squared(q - p) < radius * radius)
                            return true;
                }
            return false;
        }
    } trees, fixtures, parking;
    static NSData *unzip(const char *name, size_t maxSize = 8 << 20) {
        auto f = gzopen(name, "rb");
        if (!f)
            throw std::runtime_error(std::string("Cannot open ") + name);
        NSMutableData *data = [NSMutableData dataWithLength:maxSize];
        int count = gzread(f, data.mutableBytes, unsigned(maxSize));
        bool ok = count > 0 && gzgetc(f) < 0 && gzeof(f);
        if (gzclose(f) != Z_OK || !ok)
            throw std::runtime_error(std::string("Invalid compressed data: ") + name);
        data.length = count;
        return data;
    }
    static id json(const char *path) {
        id data = [NSJSONSerialization JSONObjectWithData:unzip(path) options:0 error:nil];
        if (!data)
            throw std::runtime_error(std::string("Invalid street data: ") + path);
        return data;
    }
    // landmarks/build.py placed one of the quay's ornamental palms
    // directly on the westbound approach. The aerial asset stays intact.
    static size_t removeRoadPalm(float *v, size_t bytes) {
        size_t dst = 0;
        for (size_t i = 0; i < bytes / sizeof(float); i += 48) {
            auto p = v + i;
            bool palm = p[3] == 0 || p[3] == 6;
            for (int j = 0; palm && j < 48; j += 16)
                palm = fabsf(p[j] - 338.f) < 3.3f && fabsf(p[j + 2] + 142.f) < 3.3f && p[j + 1] > 1.9f &&
                       p[j + 1] < 11.5f;
            if (palm)
                continue;
            if (dst != i)
                std::copy_n(p, 48, v + dst);
            dst += 48;
        }
        return dst * sizeof(float);
    }
    // Replace the obelisk and Wellington Buildings extrusions without
    // disturbing the terrain or their neighbours in the aerial mesh.
    static size_t removeReplacedBlocks(float *v, size_t bytes) {
        size_t dst = 0;
        for (size_t i = 0; i < bytes / sizeof(float); i += 48) {
            auto p = v + i;
            if (wellingtonShell(p) || stationShell(p))
                continue;
            bool inside = p[3] == 0 || p[3] == 2 || p[3] == 3 || p[3] == 10;
            for (int j = 0; inside && j < 48; j += 16)
                inside = p[j] > -989 && p[j] < -965 && p[j + 2] > 81 && p[j + 2] < 104 && p[j + 1] > 24 &&
                         p[j + 1] < 32;
            if (inside)
                continue;
            if (dst != i)
                std::copy_n(p, 48, v + dst);
            dst += 48;
        }
        return dst * sizeof(float);
    }
    static bool inArea(float x, float z) { return x * x + (z + 200) * (z + 200) < 2400 * 2400; }
    bool exclude(const World &world, float x, float z, int model) const {
        if (!inArea(x, z))
            return false;
        if (eastReserve(x, z))
            return true;
        int col = int((x + 2400) * resolution / 4800), row = int((z + 2600) * resolution / 4800);
        int tag = static_cast<const uint8_t *>(
            mask.bytes)[std::min(row, resolution - 1) * resolution + std::min(col, resolution - 1)];
        if (tag == 4 || tag == 5 || tag == 6 || tag == 7 || tag == 8 || tag == 10)
            return true;
        // The old aerial scatter included the forecourt and the steps
        // in front of the State War Memorial.
        if (x > -1014 && x < -965 && z > 73 && z < 108)
            return true;
        // The City has individual tree locations on both verges. Omit the
        // coarse reserve scatter here, including under the waterside palms.
        if (x > 330 && x < 891 && fabsf(drive::lateral(x, z) + 1.f) < 25.f)
            return true;
        float margin = model == 8 || model == 9 ? .95f : .55f;
        if (world.blocked(x, z) || world.onRoad(x, z, margin) || parking.close({x, z}, 1.45f))
            return true;
        if (model == 8 || model == 9)
            return world.onPavement(x, z);
        return world.onRoad(x, z, 6.f) || trees.close({x, z}, 4.f);
    }
    static void frontage(std::vector<float> &mesh, const World &world, NSArray *row) {
        if ([row[7] unsignedIntValue] == 148802770 || [row[7] unsignedIntValue] == 502654479)
            return; // both street elevations have a custom model
        V a{[row[0] floatValue], 0, [row[1] floatValue]}, b{[row[2] floatValue], 0, [row[3] floatValue]};
        V n = simd_normalize(V{[row[4] floatValue], 0, [row[5] floatValue]});
        int style = [row[6] intValue];
        if (style >= 2) {
            heritage(mesh, world, style, a, b, n);
            return;
        }
        V center = (a + b) * .5f;
        float width = simd_length(b - a);
        float ground = world.height(center.x, center.z);
        float first = world.height(a.x, a.z), last = world.height(b.x, b.z);
        float base = std::min({ground, first, last});
        if (std::max({ground, first, last}) - base > 2.4f)
            return;
        center.y = base;
        Masonry wall{mesh, center, n};
        // Shorten awnings at narrow footways, building corners and alleys.
        float depth = style ? 1.91f : .39f;
        int steps = int(ceilf(width));
        for (int i = 0; i <= steps; ++i) {
            V p = a + (b - a) * (float(i) / steps);
            // Never extend generic shop trim over an estimated road,
            // including at the far endpoint of a long wall.
            if (world.onRoad(p.x, p.z, .25f))
                return;
            while (depth > .12f) {
                V q = p + n * depth;
                if (!world.onRoad(q.x, q.z, .25f) && !world.blocked(q.x, q.z))
                    break;
                depth -= .32f;
            }
        }
        unsigned id = [row[7] unsignedIntValue];
        V colours[] = {{.13f, .21f, .23f},
                       {.26f, .29f, .30f},
                       {.47f, .17f, .12f},
                       {.18f, .27f, .23f},
                       {.13f, .14f, .15f}};
        V enamel = colours[id % 5], frame = id % 3 ? wall.ink : wall.stone;
        wall.panel(0, -.36f, .055f, width, 3.59f, style ? enamel : frame, 24);
        wall.box(0, -.25f, .12f, width, .64f, .12f, frame);
        int bays = std::max(1, int(roundf(width / 4.45f)));
        for (int i = 0; i <= bays; ++i)
            wall.box((width - .16f) * (float(i) / bays - .5f), -.22f, .161f, .16f, 3.46f, .15f, frame);
        // A full-size doorway gives the eye another scale reference alongside
        // the kerb. Keep hardware inside the checked awning clearance.
        if (width / bays > 2.6f && depth > .26f && std::max(ground, last) - base < .38f) {
            float door = width * ((float(id % bays) + .5f) / bays - .5f);
            V alloy{.52f, .51f, .472f};
            for (float sign : {-1.f, 1.f}) {
                wall.box(door + sign * .983f, 0, .15f, .074f, 2.43f, .098f, frame);
                wall.box(door + sign * .091f, .86f, .212f, .035f, .58f, .053f, alloy, 3);
            }
            wall.box(door, 0, .137f, .042f, 2.42f, .071f, frame);
            wall.box(door, 2.39f, .15f, 2.04f, .113f, .094f, frame);
            wall.box(door, .01f, .18f, 2.04f, .122f, .156f, alloy);
        }
        depth = std::max(.18f, depth);
        wall.box(0, 3.10f, depth, width, .13f, depth, frame);
        wall.box(0, 3.12f, depth + .03f, width, style ? .54f : .15f, .065f, style ? enamel : frame);
        NSString *title = row[8];
        if (title.length && title.length <= 36)
            wall.inscription(title.uppercaseString, 0, 3.39f, depth + .055f, std::min(width - .42f, 10.f),
                             .29f, wall.cream);
    }
    void load(const World &world, std::vector<float> &mesh) {
        // Y-arm lamps at mapped points with interpolated gaps, placed
        // between consecutive trunks in the two-metre median.
        const std::vector<float> poles = {449.f,   467.6f, 528.53f, 594.11f, 654.f,
                                          714.74f, 773.5f, 835.f,   880.1f};
        drive::furniture(
            mesh,
            [&](V p) {
                if (world.blocked(p.x, p.z))
                    return false;
                // The Barrack signal poles do not carry street lights.
                if (p.x > 400.f)
                    lights.push_back(F4{p.x, drive::surface + 9.62f, p.z, 1.35f});
                fixtures.insert({p.x, p.z});
                return true;
            },
            poles);
        for (auto &c : world.parked)
            for (float k : {-1.45f, 0.f, 1.45f})
                parking.insert(c.point() + k * forward(c.yaw));
        NSDictionary *layer = json("geo/street.json.gz");
        int count = 0, treeCount = 0;
        for (NSArray *row in layer[@"objects"]) {
            V p{[row[0] floatValue], 0, [row[1] floatValue]}, n{[row[3] floatValue], 0, [row[4] floatValue]};
            int type = [row[2] intValue];
            if (type == 1) {
                if (world.streets && world.streets->ground.inside(p.x, p.z, 3))
                    continue; // street_furniture.hpp places signals that work
                // Replace inferred heads at the surveyed crossings with
                // the authored pole positions and approach directions.
                switch ([row[5] unsignedLongLongValue]) {
                case 6429513276: // Riverside / Barrack
                case 6429513284:
                case 6429521202: // Barrack / The Esplanade
                case 6429521212:
                case 6429521223:
                case 6460875441: // The Esplanade / William
                case 11002684509:
                case 569909428:
                case 2640807416: // Birdiya Drive
                    continue;
                }
            }
            if (type == 3 && p.x > 315 && p.x < 921 && fabsf(drive::lateral(p.x, p.z) + 4.95f) < 2.f)
                continue;
            float radius = (type == 6 || type == 9) ? .99f : .43f;
            if (simd_length_squared(n) < .5f)
                continue;
            n = simd_normalize(n);
            for (int i = 0; i < 3 && world.onRoad(p.x, p.z, radius); ++i)
                p -= .46f * n;
            Point q{p.x, p.z};
            if (world.onRoad(p.x, p.z, radius) || world.blocked(p.x, p.z) || parking.close(q, 1.7f) ||
                fixtures.close(q, 1.45f))
                continue;
            p.y = world.height(p.x, p.z) - (world.onPavement(p.x, p.z) ? -.04f : .135f);
            if (world.general(p.x, p.z)) {
                if (scene->ground.onRoad(p.x, p.z))
                    continue;
                p.y = scene->ground.surface(p.x, p.z) - .02f;
            }
            // The survey vector points from the pole across the kerb.
            // Rotate signs and signals to face approaching left-hand traffic.
            if (type == 1 || type == 4 || type == 5)
                n = V{-n.z, 0, n.x};
            furniture(mesh, type, p, n);
            if (type == 3) {
                V lamp = p + 2.15f * n;
                lights.push_back(F4{lamp.x, lamp.y + 9.075f, lamp.z, 1.f});
            }
            fixtures.insert(q);
            ++count;
        }
        for (NSArray *rows in @[ json("geo/perth-trees.json.gz"), layer[@"trees"] ]) {
            for (NSArray *row in rows) {
                float x = [row[0] floatValue], z = [row[1] floatValue], h = [row[2] floatValue];
                NSString *name = row.count > 4 ? row[4] : @"";
                float d = drive::lateral(x, z);
                bool river = x > 330 && x < 921 && d > -27.f && d < 32.f;
                if (row.count > 4 && (quayPine([row[3] unsignedIntValue]) ||
                                      mountsPine([row[3] unsignedIntValue]) || eastTree(x, z, name))) {
                    trees.insert({x, z});
                    continue;
                }
                bool fan = river && x < 850 && [name hasPrefix:@"Washingtonia"] && fabsf(d + 4.95f) < 2.f;
                bool date = river && [name hasPrefix:@"Phoenix"];
                // The survey and the smoothed centreline differ laterally
                // by up to a metre. Retain each trunk's surveyed easting.
                if (fan)
                    z = drive::center(x) - 5.31f;
                if (date && d > 0)
                    z = std::max(z, drive::center(x) + 1.073f * (riversideKerb(x) + .9f));
                if (date && d < 0)
                    z = std::min(z, drive::center(x) - 1.073f * 14.8f);
                if (!fan && river && d > -5.95f && d < -3.95f)
                    continue; // Only the fitted row belongs on the median.
                // The outer Phoenix sits in the paved forecourt. Its surveyed
                // position is clear of the carriageway and the entrance canopy.
                bool stationPalm = row.count > 4 && [row[3] intValue] == 4575 && [name hasPrefix:@"Phoenix"];
                Point q{x, z};
                if (!stationPalm && ((!fan && world.onRoad(x, z, .6f)) || world.blocked(x, z) || parking.close(q, 1.72f) ||
                    fixtures.close(q, 1.2f) || trees.close(q, row.count > 4 ? 1.8f : 3.3f)))
                    continue;
                bool palm = [name hasPrefix:@"Washingtonia"] || [name hasPrefix:@"Phoenix"] ||
                            [name hasPrefix:@"Livistona"] || [name hasPrefix:@"Syagrus"] ||
                            [name hasPrefix:@"Archontophoenix"];
                uint32_t seed = [row[3] unsignedIntValue] * 2654435761u;
                float r = ((seed >> 8) & 65535) / 65536.f;
                int model = palm ? 4 : [name hasPrefix:@"Eucalyptus"] ? 2 : int(seed >> 30);
                float scale = h > 0 ? std::clamp(h / tall[model], .23f, 1.58f) : .62f + .46f * r;
                const float guess = scale;
                // Dense shade trees along the Esplanade and above the
                // bus station. Keep surveyed heights wherever recorded.
                bool canopy = (x > 80 && x < 309 && fabsf(z - .393f * x + 478.f) < 22.f) ||
                              (x > 27 && x < 95 && z < -290 && z > -425 && fabsf(x + .39f * z + 83.f) < 18.f);
                if (canopy && !palm && h <= 0)
                    scale = std::max(scale, 1.03f + .21f * r);
                // The mature figs close over the east side of Barrack in
                // the northbound view. Small street magnolias sit opposite.
                float park = x - 320.3f + .386f * (z + 158.5f);
                if (h <= 0 && !palm && z > -300 && z < -166 && park > 13 && park < 40)
                    scale = std::max(scale, (13.2f + 4.8f*r) / tall[model]);
                // Matching the crown line above the station awning in the
                // Wellington Street reference. Retain the surveyed positions.
                int id = [row[3] intValue];
                if (row.count > 4 && h <= 0 && id >= 4578 && id <= 4581 && [name hasPrefix:@"Platanus"])
                    scale = (12.3f + 1.94f * r) / tall[model];
                if (stationPalm)
                    date = true;
                // Three Magnolia heights are missing in the survey. Match the
                // young trees along the Ritz frontage at 2:12–2:16.
                if (row.count > 4 && [row[3] intValue] >= 13859 && [row[3] intValue] <= 13861 &&
                    h <= 0 && [name hasPrefix:@"Magnolia"])
                    scale = (2.4f + 1.23f * r) / tall[model];
                // Young jacarandas between the jetty and the lights at 2:04.
                if (x > 338 && x < 367 && d > 4 && d < 11 && [name hasPrefix:@"Jacaranda"])
                    scale = .4f;
                float y = world.height(x, z) - (world.onPavement(x, z) ? -.02f : .19f);
                if (world.general(x, z)) {
                    if (scene->ground.onRoad(x, z) || scene->cell(x, z))
                        continue;
                    y = scene->ground.surface(x, z) - .04f;
                }
                if (x < -55 && x > -1974 && z > -191 && z < 1178) {
                    fan = [name hasPrefix:@"Washingtonia"];
                    date = [name hasPrefix:@"Phoenix"];
                }
                if (fan || date) {
                    scale = fan ? 1.28f + .37f * r : .9f + .32f * r;
                    // Embed each base below both the terrain and the raised verge.
                    y = world.height(x, z) - .32f;
                    if (river)
                        y = std::min(y, drive::surface - .12f);
                }
                if (!fan && !date && !palm) {
                    int kind = street::Grove::kindOf(name.UTF8String ? name.UTF8String : "", seed);
                    float height = h > 0 ? h : scale != guess ? scale * tall[model] : street::Grove::usual(kind, r);
                    grove.push_back({x, y, z, height, kind, seed});
                    trees.insert(q);
                    ++treeCount;
                    continue;
                }
                auto &v = fan || date ? riverPalms[int(date)] : plants[model];
                v.insert(v.end(), {x, y, z, scale, 6.283f * (seed & 255) / 256.f, .85f + .25f * r,
                                   .90f + .20f * r, .86f + .21f * r});
                trees.insert(q);
                ++treeCount;
            }
        }
        for (NSArray *row in layer[@"fronts"])
            @autoreleasepool {
                auto size = mesh.size();
                // Shopfronts of the general street layer replace the generic trim.
                if ([row[6] intValue] < 2 && scene && scene->cell([row[0] floatValue] - .6f * [row[4] floatValue], [row[1] floatValue] - .6f * [row[5] floatValue]) != 2)
                    continue;
                frontage(mesh, world, row);
                if (mesh.size() > size && [row[6] intValue] == 1) {
                    float x = .5f * ([row[0] floatValue] + [row[2] floatValue]) + [row[4] floatValue];
                    float z = .5f * ([row[1] floatValue] + [row[3] floatValue]) + [row[5] floatValue];
                    lights.push_back(F4{x, world.height(x, z) + 2.95f, z, .42f});
                }
            }
        riversideSigns(mesh, world, lights);
        riversideDetail(mesh, world);
        barrack::streets(mesh, world, lights);
        quayPines(mesh, world);
        eastRiverside(mesh, world, lights, riverPalms);
        // Date palms and one tall Washingtonia beside the State War Memorial, placed from photographs
        // taken on the roof of Central Park.
        struct { float x, z, scale; bool date; } reserve[] = {
            {-981.5f, 75.9f, 1.04f, true}, {-984.4f, 71.3f, .98f, true}, {-987.6f, 66.6f, 1.07f, true}, {-1027.6f, 113.5f, 1.5f, false}};
        for (auto p : reserve) {
            float y = scene ? scene->ground.surface(p.x, p.z) - .08f : world.height(p.x, p.z) - .3f;
            auto &v = riverPalms[int(p.date)];
            v.insert(v.end(), {p.x, y, p.z, p.scale, p.x * 7.3f, 1, .98f, .94f});
        }
        esplanade(mesh, world, lights, &plants);
        birdiya(mesh, world, lights, riverPalms, &plants);
        memorial(mesh, world);
        perthStation(mesh, world);
        jettyFerry(mesh);
        civicTerrace(mesh, world);
        for (int i=0;i<7;++i)
            lights.push_back(F4{399.f+3.34f*i,17.62f,-969.5f+1.78f*i,.76f});
        lights.push_back(F4{390.23f,18.15f,-959.68f,.65f});
        wellington(mesh, world);
        std::cout << "Street layer: " << treeCount << " trees, " << count << " furnishings, "
                  << world.parked.size() << " off-street and " << world.kerbside.size() << " kerbside cars\n";
    }
};
} // namespace motor
