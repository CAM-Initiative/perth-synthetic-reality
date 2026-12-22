#pragma once

#include "motor_world.hpp"
#include <SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>

namespace motor {

// The game thread renders short blocks into SDL's queue. No callback reads
// the mutable world, and offline capture uses exactly the same synthesizer.
class Sound {
  public:
    static constexpr int rate = 48000;
    Sound() = default;
    Sound(const Sound &) = delete;
    Sound &operator=(const Sound &) = delete;
    ~Sound() { close(); }

    bool open() {
        if (device)
            return true;
        if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0)
            return false;
        SDL_AudioSpec spec{};
        spec.freq = rate;
        spec.channels = 2;
        spec.format = AUDIO_F32SYS;
        spec.samples = 512;
        device = SDL_OpenAudioDevice(nullptr, 0, &spec, nullptr, 0);
        if (!device)
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return device != 0;
    }

    void close() {
        if (device && SDL_WasInit(SDL_INIT_AUDIO)) {
            SDL_CloseAudioDevice(device);
            SDL_QuitSubSystem(SDL_INIT_AUDIO);
        }
        device = 0;
        started = false;
    }

    // The live streets add everything outside the car. quiet silences the car itself, for walking.
    std::function<void(float *samples, int frames, bool paused)> street;

    void update(const World &world, float throttle, bool handbrake, bool paused, bool quiet = false) {
        if (!device || (paused && volume == 0 && !street))
            return;
        constexpr int lead = 4096; // 85 ms, including headroom for a slow frame
        int queued = int(SDL_GetQueuedAudioSize(device) / (2 * sizeof(float)));
        if (queued > lead - 512)
            return;
        int frames = lead - queued;
        std::array<float, lead * 2> samples;
        render(world, throttle, handbrake, paused || quiet, samples.data(), frames);
        if (street)
            street(samples.data(), frames, paused);
        if (SDL_QueueAudio(device, samples.data(), frames * 2 * sizeof(float)) != 0) {
            close();
        } else if (!started) {
            SDL_PauseAudioDevice(device, 0);
            started = true;
        }
    }

    // Write frames * 2 interleaved floats at 48 kHz. Retain this instance
    // between calls. A fresh instance needs no SDL initialization for render().
    void render(const World &world, float throttle, bool handbrake, bool paused, float *out, int frames) {
        const auto &p = world.player;
        float speed = std::abs(p.speed);
        float gas = std::clamp(throttle * (p.speed < -.1f ? -1.f : 1.f), 0.f, 1.f);
        float targetRPM = engineSpeed(speed, gas, gear);
        float roll = std::min(std::sqrt(speed / 12), 1.65f);
        float slip = std::min(1.f, std::abs(p.lateral) * .23f + (handbrake ? speed * .085f : 0));
        auto cars = traffic(world);

        for (int i = 0; i < frames; ++i) {
            // Fade to silence on pause and freeze oscillator/filter states.
            volume = std::clamp(volume + (paused ? -.002f : .001f), 0.f, 1.f);
            if (volume == 0) {
                std::fill(out + 2 * i, out + 2 * frames, 0.f);
                break;
            }
            rpm += (targetRPM - rpm) * .00017f;
            load += (gas - load) * .00048f;
            tyres += (roll - tyres) * .00048f;
            skid += (slip - skid) * .0007f;

            // Two firings per crank revolution. Slightly irregular intake
            // pulses and muted higher orders keep the engine behind the glass.
            float vibration = rumble.sample(noise());
            float a = crank.advance((rpm + 5 * vibration) / 60);
            float fire = sinf(2 * a);
            float engine = .32f * fire + .16f * sinf(4 * a + .5f) + .09f * sinf(6 * a + 1.2f) +
                           .05f * sinf(8 * a) + .035f * sinf(3 * a);
            engine += intake.sample(noise()) * (.14f + .069f * fire);
            engine *= .34f + .52f * load + .24f * tyres;
            float tread = sinf(wheel.advance(speed / 2.04f));
            float road = (.22f * vibration + .138f * pavement.sample(noise())) * tyres * (1 + .072f * tread);
            float wind = tyres * tyres * (.88f + .12f * gust.sample(noise()));
            // Mechanical noise is muffled by the firewall and floor.
            chassis += .052f * (engine + road - chassis);

            for (int side = 0; side < 2; ++side) {
                auto &ear = ears[side];
                auto &pass = cars[side];
                ear.gain += (pass.gain - ear.gain) * .0009f;
                ear.hz += (pass.hz - ear.hz) * .001f;
                float motor = ear.phase.advance(ear.hz);
                float other = .13f * sinf(motor) + .059f * sinf(2 * motor) + .21f * ear.body.sample(noise()) +
                              .17f * ear.window.sample(noise());
                float sound = chassis + ear.gain * other +
                              (.022f + .078f * tyres + .032f * wind) * ear.wheels.sample(noise()) +
                              (.009f + .038f * wind) * ear.air.sample(noise()) +
                              skid * (.17f * ear.scrub.sample(noise()) +
                                      .046f * sinf(ear.squeal.advance(540 + 120 * skid + 23 * vibration)));
                // Air and tyre noise roll off through closed windows. Short,
                // unequal reflections add space to the mono chassis resonance.
                ear.cabin += .24f * (sound - ear.cabin);
                float echo = ear.delay[ear.index];
                ear.delay[ear.index] = ear.cabin;
                if (++ear.index == (side ? 227 : 191))
                    ear.index = 0;
                out[2 * i + side] = volume * .8f * tanhf(.46f * (ear.cabin + .13f * echo));
            }
        }
    }

  private:
    SDL_AudioDeviceID device = 0;
    bool started = false;
    int gear = 0;
    float rpm = 790, load = 0, tyres = 0, skid = 0, volume = 0, chassis = 0;

    uint32_t seed = 871361;
    float noise() {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
        return float(seed >> 8) * (1.f / 8388608.f) - 1.f;
    }

    struct Phase {
        float value = 0;
        float advance(float hz) {
            constexpr float circle = 6.283185307f;
            value += hz * (circle / rate);
            if (value >= circle)
                value -= circle;
            return value;
        }
    } crank, wheel;

    // Difference of two low passes. Normalize the variance of the difference
    // for uniform [-1,1) noise, so band gains do not depend on bandwidth.
    struct Band {
        float lo = 0, hi = 0, a, b, gain;
        Band(float low, float high) {
            a = 1 - expf(-6.283185307f * low / rate);
            b = 1 - expf(-6.283185307f * high / rate);
            gain = sqrtf(3 / (a / (2 - a) + b / (2 - b) - 2 * a * b / (a + b - a * b)));
        }
        float sample(float x) {
            lo += a * (x - lo);
            hi += b * (x - hi);
            return (hi - lo) * gain;
        }
    };
    Band intake{76, 172}, rumble{36, 75}, pavement{102, 204}, gust{.4f, 2};
    struct Ear {
        Phase phase, squeal;
        float gain = 0, hz = 80, cabin = 0;
        int index = 0;
        std::array<float, 227> delay{};
        Band wheels{180, 444}, air{490, 1460}, scrub{870, 1350};
        Band body{94, 325}, window{390, 1190};
    };
    std::array<Ear, 2> ears;

    // Keep the strongest passing source at each window. Its radial velocity
    // sets pitch, while distance and left/right bearing control attenuation.
    struct Pass {
        float gain = 0, hz = 80;
    };
    static std::array<Pass, 2> traffic(const World &world) {
        std::array<Pass, 2> result{};
        const auto &p = world.player;
        Point front = forward(p.yaw), right = -left(front);
        Point velocity = p.speed * front + p.lateral * right;
        for (const auto &c : world.traffic) {
            if (c.edge < 0)
                continue;
            Point delta = c.point() - p.point();
            if (simd_length_squared(delta) > 48 * 48)
                continue;
            float distance = std::max(1.f, simd_length(delta));
            Point bearing = delta / distance;
            float pan = simd_dot(bearing, right);
            float closing = simd_dot(velocity - c.speed * forward(c.yaw), bearing);
            float hz = (46 + 3.1f * c.speed) * (1 + closing / 343);
            float gain = (.3f + .06f * c.speed) * 5 / (2 + distance) * (1 - distance / 48);
            for (int i = 0; i < 2; ++i) {
                float level = gain * (.74f + (i ? .36f : -.36f) * pan);
                if (level > result[i].gain)
                    result[i] = {level, hz};
            }
        }
        return result;
    }
};
} // namespace motor
