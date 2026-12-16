#pragma once

// Included in namespace motor, after Ride. Keep the interactive 60 Hz car
// and traffic simulation intact while exposing the film at 24 fps.
struct ShutterPose {
    Car player;
    vector<Car> traffic;
    CabinPose cabin;

    void remember(const Ride &ride) {
        player = ride.world.player;
        traffic = ride.world.traffic;
        cabin = ride.cabin;
    }
    void swapWith(Ride &ride) {
        swap(player, ride.world.player);
        swap(traffic, ride.world.traffic);
        swap(cabin, ride.cabin);
    }
    static void blend(Car &b, const Car &a, float t) {
        // Do not interpolate through the city when a distant car respawns.
        if (simd_distance_squared(a.point(), b.point()) > 4)
            return;
        b.x = std::lerp(a.x, b.x, t);
        b.z = std::lerp(a.z, b.z, t);
        b.yaw = a.yaw + t * remainderf(b.yaw - a.yaw, 2.f * M_PI);
        b.wheel = std::lerp(a.wheel, b.wheel, t);
        b.steer = std::lerp(a.steer, b.steer, t);
        b.speed = std::lerp(a.speed, b.speed, t);
        b.travel = std::lerp(a.travel, b.travel, t);
        b.rpm = std::lerp(a.rpm, b.rpm, t);
    }
    void sample(const ShutterPose &prev, const Ride &ride, float t) {
        remember(ride);
        blend(player, prev.player, t);
        for (size_t i = 0; i < min(traffic.size(), prev.traffic.size()); ++i)
            blend(traffic[i], prev.traffic[i], t);
        cabin.height = std::lerp(prev.cabin.height, cabin.height, t);
        cabin.pitch = std::lerp(prev.cabin.pitch, cabin.pitch, t);
        cabin.dive = std::lerp(prev.cabin.dive, cabin.dive, t);
    }
};

static void foreshoreMovie(Ride &ride, Engine &engine, bool junction) {
    constexpr int fps = 24, samples = Sound::rate / fps;
    // The short inspection cut replays the same seeded cruise. Start at
    // the approach and show the car waiting from behind the stop line.
    const string root = junction ? "build/motor/junction" : "build/motor/foreshore";
    const int first = junction ? 116 * fps : 0;
    fs::create_directories(root);
    fs::remove(root + ".ffmeta");
    // saveJpeg publishes each frame by atomic rename. Resume only on
    // explicit request for an interrupted capture with identical inputs.
    bool resume = getenv("PERTH_RESUME_CRUISE") != nullptr;
    ofstream audio(root + ".f32", ios::binary);
    audio.exceptions(ios::badbit | ios::failbit);
    Sound sound;
    vector<float> block(2 * samples);
    ride.key(SDLK_v);
    ride.hud.minimal = YES;
    engine.fast = false;
    engine.setSun(ride.hud.night);
    ShutterPose previous, pose;
    int tick = 0, frame = 0, tail = 0;
    vector<pair<int, string>> chapters;
    for (; junction ? frame < 24 * fps : tail < fps / 2; ++frame) {
        @autoreleasepool {
            if (frame >= 510 * fps)
                fail("Foreshore cruise did not finish");
            int absolute = first + frame;
            ride.hud.cockpit = !(junction && absolute >= 125 * fps && absolute < 131 * fps);
            ostringstream name;
            name << root << "/" << setw(4) << setfill('0') << frame << ".jpg";
            bool skip = resume && fs::exists(name.str()) && fs::file_size(name.str()) > 0;
            Cmd cmd = skip ? nil : [engine.queue commandBuffer];
            for (int phase = 0; phase < 4; ++phase) {
                // Four poses through a 180-degree shutter. Express time
                // in ticks from frame zero to avoid drift over the cruise.
                double time = (8 * absolute + 5 + phase) * (60. / (8 * fps));
                while (tick < time) {
                    previous.remember(ride);
                    ride.tick(1.f / 60, 0, 0, false);
                    ++tick;
                }
                if (skip)
                    continue;
                pose.sample(previous, ride, float(time - tick + 1));
                pose.swapWith(ride);
                engine.driveFrame(cmd, ride.camera(), float(time / 60), ride.hud.night, ride.braking,
                                  ride.cabin.pitch, ride.cabin.height, ride.hud.cockpit, 4, phase);
                pose.swapWith(ride);
            }
            if (!ride.cruising) {
                if (junction || !ride.hud.routeFinished || ride.route.station < ride.route.end() - 1)
                    fail("Foreshore cruise ended before the map boundary");
                ++tail; // Keep the stopped car in view during the final fade.
            }
            if (!skip) {
                engine.develop(cmd, engine.out);
                ride.saveFrame(engine, cmd, name.str(), false);
            }
            sound.render(ride.world, ride.gas, false, false, block.data(), samples);
            audio.write(reinterpret_cast<const char *>(block.data()), block.size() * sizeof(float));
            auto street = Foreshore::section(ride.route.station).street;
            if (chapters.empty() || chapters.back().second != street)
                chapters.emplace_back(frame, street);
            if (frame % fps == 0)
                cout << frame / fps << " s, " << ride.route.station << " m, " << street << endl;
        }
    }
    audio.close();
    ofstream meta(root + ".ffmeta.part");
    meta.exceptions(ios::badbit | ios::failbit);
    meta << ";FFMETADATA1\n";
    for (size_t i = 0; i < chapters.size(); ++i) {
        int end = i + 1 < chapters.size() ? chapters[i + 1].first : frame;
        meta << "[CHAPTER]\nTIMEBASE=1/24\nSTART=" << chapters[i].first << "\nEND=" << end
             << "\ntitle=" << chapters[i].second << "\n";
    }
    meta.close();
    fs::rename(root + ".ffmeta.part", root + ".ffmeta");
    cout << (junction ? "Barrack Street" : "Foreshore") << " complete, "
         << frame << " frames, " << ride.world.player.travel << " m along the route" << endl;
}
