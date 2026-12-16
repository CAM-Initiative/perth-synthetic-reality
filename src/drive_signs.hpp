#pragma once
#import <AppKit/AppKit.h>
#include <algorithm>
#include <vector>

// Convert the sign lettering to planar triangles once at scene load. Sweep
// trapezoids between successive contour heights, pairing edges across holes.
namespace drive {
template <class Emit>
inline void lettering(NSString *text, float cx, float cy, float width, float cap, Emit emit) {
    NSFont *font = [NSFont fontWithName:@"HelveticaNeue-Bold" size:100] ?: [NSFont boldSystemFontOfSize:100];
    NSTextStorage *storage =
        [[NSTextStorage alloc] initWithString:text attributes:@{NSFontAttributeName : font}];
    NSLayoutManager *layout = [NSLayoutManager new];
    [storage addLayoutManager:layout];
    std::vector<NSBezierPath *> letters;
    float total = 0;
    for (NSUInteger i = 0; i < layout.numberOfGlyphs; i++) {
        CGGlyph glyph = [layout CGGlyphAtIndex:i];
        NSBezierPath *path = [NSBezierPath bezierPath];
        path.flatness = .42;
        [path moveToPoint:NSMakePoint(total, 0)];
        [path appendBezierPathWithCGGlyph:glyph inFont:font];
        letters.push_back(path.bezierPathByFlatteningPath);
        total += [font advancementForCGGlyph:glyph].width + 2;
    }
    if (total <= 0)
        return;
    float sy = cap / font.capHeight, sx = std::min(sy, width / total);
    for (auto path : letters) {
        std::vector<double> levels;
        struct Edge {
            NSPoint a, b;
            double at(double y) const { return a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y); }
        };
        std::vector<Edge> edges;
        NSPoint start{}, last{};
        for (NSInteger i = 0; i < path.elementCount; ++i) {
            NSPoint points[3]{};
            auto type = [path elementAtIndex:i associatedPoints:points];
            NSPoint p = type == NSBezierPathElementClosePath ? start : points[0];
            if (type == NSBezierPathElementMoveTo)
                start = p;
            else if (last.y != p.y)
                edges.push_back({last, p});
            levels.push_back(p.y);
            last = p;
        }
        std::sort(levels.begin(), levels.end());
        for (size_t k = 1; k < levels.size(); ++k) {
            double a = levels[k - 1], b = levels[k], mid = .5 * (a + b);
            if (b - a < .001)
                continue;
            std::vector<Edge> hits;
            for (auto e : edges)
                if ((e.a.y < mid) != (e.b.y < mid))
                    hits.push_back(e);
            std::sort(hits.begin(), hits.end(), [&](Edge l, Edge r) { return l.at(mid) < r.at(mid); });
            auto point = [&](Edge e, double y) -> V {
                return {float(cx + sx * (e.at(y) - total * .5)), float(cy + sy * y - cap * .5), .008f};
            };
            for (size_t j = 1; j < hits.size(); j += 2)
                emit(point(hits[j - 1], a), point(hits[j], a), point(hits[j], b), point(hits[j - 1], b));
        }
    }
}

// A pressed aluminium disc with a continuous red ring. Draw the white
// rim, ring and centre edge-to-edge so the colours never fight at range.
// Both the fixed shot and the live streets use the same physical outline.
template <class Draw> inline void regulatoryDisc(float radius, Draw draw) {
    const V white{.937f, .944f, .916f}, red{.863f, .065f, .048f}, metal{.58f, .603f, .61f};
    const V front{0, 0, 1}, back = -.034f * front;
    auto radial = [](int i) {
        float a = (i % 32) * (11.25f * rad);
        return V{cosf(a), sinf(a), 0};
    };
    for (int i = 0; i < 32; ++i) {
        V a = radius * radial(i), b = radius * radial(i + 1);
        draw(V{}, a * .72f, b * .72f, V{}, white, front);
        draw(a * .72f, a * .936f, b * .936f, b * .72f, red, front);
        draw(a * .936f, a, b, b * .936f, white, front);
        draw(a, a + back, b + back, b, metal, simd_normalize(a + b));
        draw(back, b + back, a + back, back, metal, -front);
    }
}
} // namespace drive

// Local +X points towards the driver's right and +Z back towards the car.
// Positions and legends are art-directed for this shot.
template <class Clear> inline void driveSigns(std::vector<float> &verts, Clear clear) {
    V white{.94f, .96f, .94f}, green{.035f, .435f, .294f}, metal{.62f, .62f, .59f};
    V dark{.047f, .043f, .04f};
    for (float x : {805.f, 661.f, 462.f}) {
        bool speed = x > 750;
        float angle = drive::heading(x) * rad - .18f;
        V axis{cos(angle), 0, sin(angle)}, front{-sin(angle), 0, cos(angle)}, up{0, 1, 0};
        V origin{x, drive::surface + (speed ? 2.64f : 3.01f),
                 drive::center(x) + 1.073f * (speed ? 4.95f : 6.25f)};
        if (!clear(origin))
            continue;
        auto world = [&](V p) -> V { return p.x * axis + p.y * up + p.z * front; };
        auto quad = [&](V a, V b, V c, V d, V color, V normal = V{0, 0, 1}, float strength = .19f) {
            V n = world(normal);
            auto triangle = [&](V l, V m, V r) {
                if (simd_length_squared(simd_cross(m - l, r - l)) < 1.e-20f)
                    return;
                for (V q : {l, m, r}) {
                    V p = origin + world(q);
                    verts.insert(verts.end(), {p.x, p.y, p.z, strength > 0 ? 14.f : 9.f, n.x, n.y, n.z,
                                               strength, 0, 0, 0, 0, color.x, color.y, color.z, 0});
                }
            };
            triangle(a, b, c);
            triangle(a, c, d);
        };
        // Galvanised round posts set behind the folded panel.
        for (float dx : {-.94f, .94f, 0.f}) {
            if ((dx == 0) != speed)
                continue;
            float radius = speed ? .038f : .055f;
            auto radial = [](int i) -> V { return {cos(i * 30.f * rad), 0, sin(i * 30.f * rad)}; };
            for (int i = 0; i < 12; i++) {
                V a = V{dx, speed ? .24f : .43f, (speed ? -.034f : -.054f) - radius} + radius * radial(i);
                V b = a + radius * (radial(i + 1) - radial(i));
                quad(a, b, b - 4 * up, a - 4 * up, metal, simd_normalize(radial(i) + radial(i + 1)), 0);
            }
        }
        auto panel = [&](float w, float h, float r, float z, V color) {
            auto edge = [&](int i) -> V {
                int corner = (i % 52) / 13;
                float t = (corner * 90.f + i % 13 * 7.5f) * rad;
                return {(corner == 0 || corner == 3 ? w - r : r - w) + r * cos(t),
                        (corner < 2 ? h - r : r - h) + r * sin(t), z};
            };
            for (int i = 0; i < 52; i++) {
                V a = edge(i), b = edge(i + 1);
                quad(V{0, 0, z}, a, b, V{0, 0, z}, color);
                if (z == 0 && simd_length_squared(b - a) > 1e-8f)
                    quad(a, b, b - .054f * V{0, 0, 1}, a - .054f * V{0, 0, 1}, metal,
                         simd_normalize(simd_cross(b - a, V{0, 0, 1})), 0);
            }
        };
        auto text = [&](NSString *label, float u, float v, float width, float cap, V color) {
            drive::lettering(label, u, v, width, cap, [&](V a, V b, V c, V d) { quad(a, b, c, d, color); });
        };
        if (speed) {
            drive::regulatoryDisc(.40f, [&](V a, V b, V c, V d, V color, V n) {
                quad(a, b, c, d, color, n, n.z > 0 ? .19f : 0.f);
            });
            text(@"50", 0, 0, .49f, .28f, dark);
            continue;
        }
        panel(1.67f, .71f, .102f, 0, green);
        panel(1.64f, .68f, .084f, .002f, white);
        panel(1.61f, .65f, .065f, .004f, green);
        quad(V{-1.61f, -.012f, .006f}, V{1.61f, -.012f, .006f}, V{1.61f, .012f, .006f},
             V{-1.61f, .012f, .006f}, white);
        bool first = x > 600;
        text(first ? @"Perth City" : @"Barrack St", -.26f, .35f, 2.37f, .296f, white);
        text(first ? @"Elizabeth Quay" : @"Barrack Sq", .27f, -.297f, 2.38f, .278f, white);
        for (bool left : {true, false}) {
            auto pt = [&](float u, float v) -> V {
                return left ? V{-1.29f - v, -.32f + u, .008f} : V{1.29f + u, .32f + v, .008f};
            };
            quad(pt(-.045f, -.224f), pt(.045f, -.224f), pt(.045f, .092f), pt(-.045f, .092f), white);
            for (float s : {-1.f, 1.f})
                quad(pt(0, .235f), pt(.185f * s, .023f), pt(.185f * s, -.078f), pt(0, .072f), white);
        }
    }
}
