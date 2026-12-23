#pragma once
#include "street_pack.hpp"
#include <array>
#include <ctime>

// Perth time, the sun, and a physically based clear sky evaluated on the CPU. The renderer gets a
// small radiance table plus spherical harmonics, so every surface sees the same daylight.
namespace street {
struct PerthTime {
    int year, month, day, weekday, seconds; // weekday 0 is Sunday
};
// Perth keeps UTC+8 all year.
inline PerthTime perthTime(double unixSeconds) {
    time_t t = time_t(floor(unixSeconds)) + 8 * 3600;
    tm q{};
    gmtime_r(&t, &q);
    return {q.tm_year + 1900, q.tm_mon + 1, q.tm_mday, q.tm_wday, q.tm_hour * 3600 + q.tm_min * 60 + q.tm_sec};
}
// Towards the sun, from the low-precision almanac formulae (about 0.01 degree).
inline V sunDirection(double unixSeconds) {
    const double rad = M_PI / 180, lat = -31.957 * rad, lon = 115.857;
    double n = unixSeconds / 86400 + 2440587.5 - 2451545;
    double L = (280.460 + .9856474 * n) * rad, g = (357.528 + .9856003 * n) * rad;
    double l = L + (1.915 * sin(g) + .020 * sin(2 * g)) * rad, e = (23.439 - 4e-7 * n) * rad;
    double ra = atan2(cos(e) * sin(l), cos(l)), dec = asin(sin(e) * sin(l));
    double H = (fmod(18.697374558 + 24.06570982441908 * n, 24) * 15 + lon) * rad - ra;
    double up = sin(lat) * sin(dec) + cos(lat) * cos(dec) * cos(H);
    double north = cos(lat) * sin(dec) - sin(lat) * cos(dec) * cos(H), east = -cos(dec) * sin(H);
    return simd_normalize(V{float(east), float(up), float(-north)});
}
inline V moonDirection(double unixSeconds) {
    V s = sunDirection(unixSeconds + 11.2 * 3600);
    return simd_normalize(V{s.x, fabsf(s.y) + .25f, s.z - .2f});
}

// Rayleigh, aerosol and ozone layers over a spherical Earth, with an isotropic estimate of multiple
// scattering (after Hillaire 2020).
class Atmosphere {
    static constexpr float ground = 6360, top = 6460;
    static constexpr int TW = 128, TH = 48, MS = 20;
    const V ray{5.802e-3f, 13.558e-3f, 33.1e-3f}, ozone{.650e-3f, 1.881e-3f, .085e-3f};
    const float mie = 6.0e-3f, mieExt = 6.7e-3f, G = .8f; // a little dust and sea haze, as on most summer days
    std::vector<V> trans, multi;

    static V layers(float h) {
        return {expf(-h / 8), expf(-h / 1.2f), std::max(0.f, 1 - fabsf(h - 25) / 15)};
    }
    static float toTop(float r, float mu) {
        float b = r * mu;
        return -b + sqrtf(std::max(b * b - r * r + top * top, 0.f));
    }
    static float toGround(float r, float mu) {
        float b = r * mu, q = b * b - r * r + ground * ground;
        return q < 0 || b > 0 ? -1.f : -b - sqrtf(q);
    }
    V transmittance(float r, float mu) const {
        float y = sqrtf(std::clamp((r - ground) / 100, 0.f, 1.f)) * (TH - 1);
        float x = (copysignf(sqrtf(fabsf(mu)), mu) * .5f + .5f) * (TW - 1);
        int i = std::clamp(int(x), 0, TW - 2), j = std::clamp(int(y), 0, TH - 2);
        float u = x - i, v = y - j;
        float horizon = -sqrtf(std::max(0.f, 1 - (ground / r) * (ground / r)));
        float lit = std::clamp((mu - horizon + .012f) / .018f, 0.f, 1.f);
        const V *a = &trans[size_t(j) * TW + i], *b = a + TW;
        return lit * ((a[0] * (1 - u) + a[1] * u) * (1 - v) + (b[0] * (1 - u) + b[1] * u) * v);
    }
    struct Path { V light, through; bool hit; };
    Path march(float r, V d, float sunY, float sunX, int steps, bool scattered) const {
        float gd = toGround(r, d.y), L = gd > 0 ? gd : toTop(r, d.y), c = d.x * sunX + d.y * sunY;
        float pr = 3 / (16 * pi) * (1 + c * c);
        float pm = 3 / (8 * pi) * (1 - G * G) * (1 + c * c) / ((2 + G * G) * powf(1 + G * G - 2 * G * c, 1.5f));
        V light{0, 0, 0}, through{1, 1, 1};
        float last = 0;
        for (int k = 0; k < steps; ++k) {
            float t1 = L * powf(float(k + 1) / steps, 1.7f), dt = t1 - last, t = last + dt * .5f;
            last = t1;
            V p{d.x * t, r + d.y * t, d.z * t};
            float q = simd_length(p), h = std::max(0.f, q - ground), mu = (p.x * sunX + p.y * sunY) / q;
            V D = layers(h), T = transmittance(q, mu), m{0, 0, 0};
            if (scattered) {
                float u = std::clamp((mu * .5f + .5f) * (MS - 1), 0.f, MS - 1.001f);
                float v = std::clamp(sqrtf(h / 100) * (MS - 1), 0.f, MS - 1.001f);
                int i = int(u), j = int(v);
                u -= i; v -= j;
                const V *a = &multi[size_t(j) * MS + i], *b = a + MS;
                m = (a[0] * (1 - u) + a[1] * u) * (1 - v) + (b[0] * (1 - u) + b[1] * u) * v;
            }
            float mm = mie * D.y;
            V s = ray * D.x, x = s + mieExt * D.y + ozone * D.z;
            V e{expf(-x.x * dt), expf(-x.y * dt), expf(-x.z * dt)};
            V in = (s * pr + mm * pm) * T + (s + mm) * m;
            for (int k = 0; k < 3; ++k)
                light[k] += through[k] * in[k] * (1 - e[k]) / std::max(x[k], 1e-9f);
            through *= e;
        }
        return {light, through, gd > 0};
    }

  public:
    static constexpr int W = 96, H = 80;
    const V space{10, 9.72f, 9.35f}; // irradiance above the air, in scene units
    Atmosphere() : trans(TW * TH), multi(MS * MS, V{0, 0, 0}) {
        for (int j = 0; j < TH; ++j) {
            float r = ground + 100 * powf(float(j) / (TH - 1), 2);
            for (int i = 0; i < TW; ++i) {
                float u = float(i) / (TW - 1) * 2 - 1, mu = copysignf(u * u, u), L = toTop(r, mu), dt = L / 48;
                V sum{0, 0, 0};
                for (int k = 0; k < 48; ++k) {
                    float t = (k + .5f) * dt;
                    sum += layers(std::max(0.f, sqrtf(r * r + t * t + 2 * r * t * mu) - ground)) * dt;
                }
                for (int c = 0; c < 3; ++c)
                    trans[size_t(j) * TW + i][c] = expf(-(ray[c] * sum.x + mieExt * sum.y + ozone[c] * sum.z));
            }
        }
        std::vector<V> table(MS * MS);
        for (int j = 0; j < MS; ++j)
            for (int i = 0; i < MS; ++i) {
                float sy = float(i) / (MS - 1) * 2 - 1, sx = sqrtf(std::max(0.f, 1 - sy * sy));
                float r = ground + .02f + 99.9f * powf(float(j) / (MS - 1), 2);
                V L{0, 0, 0}, F{0, 0, 0}, T = transmittance(ground + .01f, sy);
                for (int a = 0; a < 64; ++a) {
                    float y = 1 - (2 * (a / 8) + 1) / 8.f, t = (a % 8 + .5f) / 8 * 2 * pi, s = sqrtf(1 - y * y);
                    Path p = march(r, {s * cosf(t), y, s * sinf(t)}, sy, sx, 14, false);
                    L += (p.light + p.through * (p.hit ? std::max(0.f, sy) * .25f / pi : 0.f) * T) / 64;
                    F += (1 - p.through) * .92f / 64;
                }
                for (int c = 0; c < 3; ++c)
                    table[size_t(j) * MS + i][c] = L[c] / (1 - std::min(.9f, F[c]));
            }
        multi = table;
    }
    // Radiance by angle from the sun's azimuth (0 to pi) and elevation, stretched around the horizon.
    std::vector<simd_float4> table(float sinSun) const {
        std::vector<simd_float4> out(W * H);
        float cosSun = sqrtf(std::max(0.f, 1 - sinSun * sinSun));
        for (int j = 0; j < H; ++j) {
            float s = 2.f * j / (H - 1) - 1, e = std::max(copysignf(s * s, s) * pi / 2, -1.2f);
            float y = sinf(e), c = y < 0 ? 1.f : cosf(e);
            for (int i = 0; i < W; ++i) {
                float a = pi * i / (W - 1);
                V d{cosf(a) * c, std::max(y, .0015f), sinf(a) * c};
                V L = march(ground + .05f, d, sinSun, cosSun, 26, true).light * space;
                out[size_t(j) * W + i] = simd_float4{L.x, L.y, L.z, 1};
            }
        }
        return out;
    }
    V beam(float sinSun) const { return transmittance(ground + .03f, sinSun) * space; }

    struct Ambient { std::array<V, 9> sh; V down; };
    // Irradiance over pi as second-order harmonics, for a sun in the +x half plane above lit ground.
    Ambient ambient(const std::vector<simd_float4> &sky, float sinSun, V direct, V glow) const {
        Ambient o{};
        auto add = [&](V d, V L, float w) {
            const float Y[] = {.282095f, .488603f * d.y, .488603f * d.z, .488603f * d.x, 1.092548f * d.x * d.y,
                               1.092548f * d.y * d.z, .315392f * (3 * d.z * d.z - 1), 1.092548f * d.x * d.z,
                               .546274f * (d.x * d.x - d.y * d.y)};
            for (int k = 0; k < 9; ++k)
                o.sh[k] += L * (Y[k] * w);
        };
        constexpr int NE = 24, NA = 48;
        float cosSun = sqrtf(std::max(0.f, 1 - sinSun * sinSun));
        for (int j = 0; j < NE; ++j)
            for (int i = 0; i < NA; ++i) {
                float y = (j + .5f) / NE, e = asinf(y), a = (i + .5f) / NA * 2 * pi, w = 2 * pi / (NE * NA);
                float half = a > pi ? 2 * pi - a : a, v = sqrtf(e / (pi / 2)) * .5f + .5f, c = sqrtf(1 - y * y);
                auto q = sky[size_t(lroundf(v * (H - 1))) * W + lroundf(half / pi * (W - 1))];
                V L = V{q.x, q.y, q.z} + glow;
                float toward = c * cosf(a) * cosSun + y * sinSun, most = std::max({L.x, L.y, L.z});
                if (toward > .93f && most > 3.2f)
                    L *= 3.2f / most; // the beam is added separately
                add(V{c * cosf(a), y, c * sinf(a)}, L, w);
                o.down += L * (y * w);
            }
        V floor = V{.17f, .155f, .13f} / pi * (o.down + direct * std::max(0.f, sinSun));
        for (int j = 0; j < 10; ++j)
            for (int i = 0; i < 20; ++i) {
                float y = -(j + .5f) / 10, a = (i + .5f) / 20 * 2 * pi, c = sqrtf(1 - y * y);
                add(V{c * cosf(a), y, c * sinf(a)}, floor, 2 * pi / 200);
            }
        constexpr float A[] = {1, 2 / 3.f, 2 / 3.f, 2 / 3.f, .25f, .25f, .25f, .25f, .25f};
        for (int k = 0; k < 9; ++k)
            o.sh[k] *= A[k];
        return o;
    }
};
} // namespace street
