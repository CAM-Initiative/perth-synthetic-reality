#pragma once
#include "motor_world.hpp"

namespace motor {
// Share the sprung pose between the driver's eyes, cabin and mirrors.
// Wheel heights remain in World so this never affects collision or steering.
struct CabinPose {
    float height = 0, pitch = 0, dive = 0;

    void update(const World &world, float dt, bool braking) {
        const auto &car = world.player;
        Point along = forward(car.yaw);
        auto at = [&](float offset) {
            Point q = car.point() + offset * along;
            return world.carHeight(car, q.x, q.y);
        };
        // A short road seam must not pitch the horizon like a hill. Use a
        // longer baseline at speed, with both axles still under the cabin.
        float reach = 2.4f + 2.8f * smooth(fabsf(car.speed) / 14.f);
        float rear = at(-1.42f), front = at(1.42f);
        float slope = .24f * (front - rear) / 2.84f + .76f * (at(reach) - at(-reach)) / (2 * reach);
        float grade = std::clamp(atanf(slope), -.24f, .24f);
        float centre = at(0), target = .5f * centre + .25f * (front + rear);
        if (dt <= 0) {
            height = centre;
            pitch = grade;
            dive = 0;
            return;
        }
        // Predict the climb on a constant grade. Only the remaining vertical
        // displacement needs damping. Limit travel at abrupt deck transitions.
        height += dt * car.speed * sinf(pitch);
        height += (target - height) * (1 - expf(-dt * 8.f));
        height = std::clamp(height, centre - .094f, centre + .094f);
        pitch += (grade - pitch) * (1 - expf(-dt * 4.2f));
        float brakingAngle = braking ? .105f * smooth(fabsf(car.speed) / 6.f) : 0;
        dive += (brakingAngle - dive) * (1 - expf(-dt * 6.f));
    }
};
} // namespace motor
