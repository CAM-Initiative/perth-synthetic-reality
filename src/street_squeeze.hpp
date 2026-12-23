#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace street {
// Pictures for the graphics card in a quarter of the memory: every 4 x 4 pixels become 16 bytes.
struct Squeeze {
    // BC7 in its mode 6: the colours of a block lie on one line, in 16 steps. px holds 16 pixels of RGBA.
    static void colours(const uint8_t *px, uint8_t *out) {
        float c[16][4], mean[4] = {0, 0, 0, 0}, m[4][4] = {};
        for (int i = 0; i < 16; ++i)
            for (int k = 0; k < 4; ++k) { c[i][k] = px[i * 4 + k]; mean[k] += c[i][k] / 16; }
        for (int i = 0; i < 16; ++i)
            for (int k = 0; k < 4; ++k)
                for (int j = 0; j < 4; ++j) m[k][j] += (c[i][k] - mean[k]) * (c[i][j] - mean[j]);
        int most = 0;
        for (int k = 1; k < 4; ++k) if (m[k][k] > m[most][most]) most = k;
        float axis[4] = {m[most][0], m[most][1], m[most][2], m[most][3]};
        for (int turn = 0; turn < 4; ++turn) {
            float next[4], big = 1e-6f;
            for (int k = 0; k < 4; ++k) {
                next[k] = m[k][0] * axis[0] + m[k][1] * axis[1] + m[k][2] * axis[2] + m[k][3] * axis[3];
                big = std::max(big, fabsf(next[k]));
            }
            for (int k = 0; k < 4; ++k) axis[k] = next[k] / big;
        }
        float size = axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2] + axis[3] * axis[3], lo = 0, hi = 0;
        if (size > 1e-6f)
            for (int i = 0; i < 16; ++i) {
                float t = 0;
                for (int k = 0; k < 4; ++k) t += (c[i][k] - mean[k]) * axis[k];
                lo = std::min(lo, t / size);
                hi = std::max(hi, t / size);
            }
        float a[4], b[4];
        for (int k = 0; k < 4; ++k) { a[k] = mean[k] + axis[k] * lo; b[k] = mean[k] + axis[k] * hi; }
        int qa[4], qb[4], pa = 0, pb = 0, step[16];
        for (int pass = 0; pass < 2; ++pass) {
            pa = pick(a, qa);
            pb = pick(b, qb);
            float ea[4], d[4], far = 1e-6f;
            for (int k = 0; k < 4; ++k) { ea[k] = float(qa[k] * 2 + pa); d[k] = float(qb[k] * 2 + pb) - ea[k]; far += d[k] * d[k]; }
            float s = 15 / far;
            for (int i = 0; i < 16; ++i) {
                float t = 0;
                for (int k = 0; k < 4; ++k) t += (c[i][k] - ea[k]) * d[k];
                step[i] = std::clamp(int(t * s + .5f), 0, 15);
            }
            if (pass) break;
            // The best ends for these steps.
            float aa = 0, ab = 0, bb = 0, ax[4] = {0, 0, 0, 0}, bx[4] = {0, 0, 0, 0};
            for (int i = 0; i < 16; ++i) {
                float w = step[i] / 15.f, u = 1 - w;
                aa += u * u; ab += u * w; bb += w * w;
                for (int k = 0; k < 4; ++k) { ax[k] += u * c[i][k]; bx[k] += w * c[i][k]; }
            }
            float det = aa * bb - ab * ab;
            if (det < 1e-3f) break;
            for (int k = 0; k < 4; ++k) {
                a[k] = std::clamp((ax[k] * bb - bx[k] * ab) / det, 0.f, 255.f);
                b[k] = std::clamp((bx[k] * aa - ax[k] * ab) / det, 0.f, 255.f);
            }
        }
        if (step[0] > 7) { // the first step is stored without its highest bit
            std::swap(pa, pb);
            for (int k = 0; k < 4; ++k) std::swap(qa[k], qb[k]);
            for (int &s : step) s = 15 - s;
        }
        uint64_t low = 64, high = uint64_t(pb);
        for (int k = 0; k < 4; ++k) low |= uint64_t(qa[k]) << (7 + 14 * k) | uint64_t(qb[k]) << (14 + 14 * k);
        low |= uint64_t(pa) << 63;
        high |= uint64_t(step[0]) << 1;
        for (int i = 1; i < 16; ++i) high |= uint64_t(step[i]) << (4 * i);
        memcpy(out, &low, 8);
        memcpy(out + 8, &high, 8);
    }
    // BC5: two numbers for each pixel, in 8 steps each. px holds 16 pixels of two bytes.
    static void pairs(const uint8_t *px, uint8_t *out) {
        for (int k = 0; k < 2; ++k, out += 8) {
            int lo = 255, hi = 0;
            for (int i = 0; i < 16; ++i) { lo = std::min(lo, int(px[i * 2 + k])); hi = std::max(hi, int(px[i * 2 + k])); }
            uint64_t bits = uint64_t(hi) | uint64_t(lo) << 8;
            const float s = hi > lo ? 7.f / (hi - lo) : 0;
            for (int i = 0; i < 16; ++i) {
                int t = int((hi - px[i * 2 + k]) * s + .5f);
                bits |= uint64_t(t == 0 ? 0 : t == 7 ? 1 : t + 1) << (16 + 3 * i);
            }
            memcpy(out, &bits, 8);
        }
    }
    // A whole picture with parts bytes a pixel (4 or 2), whose sides are multiples of four.
    static std::vector<uint8_t> picture(const uint8_t *px, int w, int h, int parts) {
        std::vector<uint8_t> out(size_t(w / 4) * (h / 4) * 16);
        uint8_t block[64];
        for (int y = 0; y < h; y += 4)
            for (int x = 0; x < w; x += 4) {
                for (int j = 0; j < 4; ++j) memcpy(block + j * 4 * parts, px + (size_t(y + j) * w + x) * parts, size_t(4 * parts));
                (parts == 4 ? colours : pairs)(block, &out[(size_t(y / 4) * (w / 4) + x / 4) * 16]);
            }
        return out;
    }
    // Half the size. light: the first three bytes are sRGB colours, averaged as amounts of light.
    static std::vector<uint8_t> half(const std::vector<uint8_t> &px, int w, int h, int parts, bool light) {
        static const auto linear = [] { std::array<float, 256> t{}; for (int i = 0; i < 256; ++i) t[size_t(i)] = powf(i / 255.f, 2.2f); return t; }();
        static const auto coded = [] { std::array<uint8_t, 4097> t{}; for (int i = 0; i <= 4096; ++i) t[size_t(i)] = uint8_t(powf(i / 4096.f, 1 / 2.2f) * 255 + .5f); return t; }();
        std::vector<uint8_t> out(size_t(w / 2) * (h / 2) * parts);
        for (int y = 0; y < h / 2; ++y)
            for (int x = 0; x < w / 2; ++x) {
                const uint8_t *a = &px[(size_t(y) * 2 * w + x * 2) * parts], *b = a + size_t(w) * parts;
                uint8_t *o = &out[(size_t(y) * (w / 2) + x) * parts];
                for (int k = 0; k < parts; ++k)
                    o[k] = light && k < 3 ? coded[size_t((linear[a[k]] + linear[a[k + parts]] + linear[b[k]] + linear[b[k + parts]]) * 1024 + .5f)]
                                          : uint8_t((a[k] + a[k + parts] + b[k] + b[k + parts] + 2) / 4);
            }
        return out;
    }
    // Share of the pixels whose fourth byte reaches a level, and a factor for the fourth byte that gives a wanted share.
    // Without it, loose hair would grow thin with distance.
    static float share(const std::vector<uint8_t> &px, float level) {
        size_t n = 0;
        for (size_t i = 3; i < px.size(); i += 4) n += px[i] >= level;
        return float(n) / (px.size() / 4);
    }
    static void keep(std::vector<uint8_t> &px, float wanted, float level) {
        float lo = .5f, hi = 2.5f;
        for (int i = 0; i < 9; ++i) { float mid = (lo + hi) / 2; (share(px, level / mid) < wanted ? lo : hi) = mid; }
        for (size_t i = 3; i < px.size(); i += 4) px[i] = uint8_t(std::min(255.f, px[i] * hi + .5f));
    }

  private:
    // The nearest colour that seven bits for each part and one shared last bit can hold.
    static int pick(const float *v, int *q) {
        float least = 1e9f;
        int best = 0;
        for (int p = 0; p < 2; ++p) {
            float off = 0;
            int r[4];
            for (int k = 0; k < 4; ++k) { r[k] = std::clamp(int((v[k] - p) / 2 + .5f), 0, 127); float e = v[k] - (r[k] * 2 + p); off += e * e; }
            if (off < least) { least = off; best = p; memcpy(q, r, sizeof r); }
        }
        return best;
    }
};
} // namespace street
