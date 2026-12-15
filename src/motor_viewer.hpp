#pragma once
#include "motor_hud.hpp"
#include "motor_sound.hpp"

// Google Maps URLs select the closest available panorama on the user's
// device. Send the active camera pose only on explicit request. A landmark
// view can be several streets away from the car's nearest usable lane.
static NSURL *panoramaURL(Camera view) {
    double latitude = -31.96 - view.position.z / 110890., longitude = 115.855 + view.position.x / 94500.;
    double heading = fmod(fmod(view.yaw, 360.) + 360., 360.);
    return [NSURL
        URLWithString:[NSString stringWithFormat:@"https://www.google.com/maps/"
                                                 @"@?api=1&map_action=pano&viewpoint=%.7f%%2C%.7f&heading=%."
                                                 @"2f&pitch=%.2f&fov=%.2f",
                                                 latitude, longitude, heading, clamp(view.pitch, -90.f, 90.f),
                                                 clamp(view.fov, 10.f, 100.f)]];
}
@implementation MotorHUD (StreetView)
- (void)openStreetView {
    self.paused = YES;
    [[NSWorkspace sharedWorkspace] openURL:panoramaURL(self.comparisonView)];
}
@end

namespace motor {
static float riversideSteering(const Car &p, float t) {
    float lane = 1.75f - 3.5f * smooth((t - 2.f) / 1.9f);
    float desired =
        drive::heading(p.x - 6) * rad + clamp(.135f * (drive::lateral(p.x, p.z) - lane), -.30f, .30f);
    return clamp(3.f * remainderf(desired - p.yaw, 2 * M_PI), -1.f, 1.f);
}

struct Ride {
    bool cruising = false;
    double cruiseTime = 0;
    float gas = 0;
    World world;
    MotorHUD *hud;
    float clock = 0, pitch = 0, yaw = 0, look = 0, tilt = 0, braking = 0, targetNight = 0;
    Camera vista{};
    bool photo = false, returnToCabin = false, mapClick = false;
    bool running = true, fullscreen = false;

    Ride() {
        world.load();
        hud = [[MotorHUD alloc] initWithFrame:NSMakeRect(0, 0, 1280, 720)];
        hud.world = &world;
        hud.cockpit = YES;
        hud.quality = YES;
        align();
    }
    void leavePhoto() {
        if (!photo)
            return;
        hud.landmark = nil;
        hud.cockpit = returnToCabin;
        photo = false;
        tilt = look = 0;
    }
    void align() {
        leavePhoto();
        yaw = world.player.yaw;
        pitch = look = tilt = 0;
    }
    bool stopped() const { return hud.paused || hud.mapOpen || hud.help; }
    void input(SDL_Event e) {
        if (e.type == SDL_QUIT)
            running = false;
        if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
            hud.paused = YES;
        if (e.type == SDL_KEYDOWN && !e.key.repeat) {
            switch (e.key.keysym.sym) {
            case SDLK_ESCAPE:
                if (hud.mapOpen || hud.help)
                    hud.mapOpen = hud.help = NO;
                else
                    running = false;
                break;
            case SDLK_g:
                if (e.key.keysym.mod & (KMOD_GUI | KMOD_CTRL | KMOD_ALT))
                    break;
                hud.comparisonView = camera();
                [hud openStreetView];
                break;
            case SDLK_c:
                if (photo) {
                    leavePhoto();
                    break;
                }
                hud.cockpit = !hud.cockpit;
                align();
                break;
            case SDLK_m:
                hud.mapOpen = !hud.mapOpen;
                hud.help = NO;
                break;
            case SDLK_h:
                hud.help = !hud.help;
                hud.mapOpen = NO;
                break;
            case SDLK_TAB:
                hud.minimal = !hud.minimal;
                break;
            case SDLK_q:
                hud.quality = !hud.quality;
                break;
            case SDLK_n:
                targetNight = 1 - targetNight;
                break;
            case SDLK_v:
                world.startRiverside();
                align();
                cruising = true;
                cruiseTime = 0;
                hud.cockpit = YES;
                hud.paused = hud.mapOpen = hud.help = NO;
                break;
            case SDLK_r:
                cruising = false;
                world.reset();
                align();
                hud.paused = hud.mapOpen = hud.help = NO;
                break;
            case SDLK_p:
                hud.paused = !hud.paused;
                break;
            case SDLK_f:
                fullscreen = !fullscreen;
                break;
            }
        }
        if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT && hud.mapOpen) {
            mapClick = true;
            hud.comparisonView = camera();
            if ([hud teleportAtX:e.button.x y:e.button.y]) {
                cruising = false;
                NSString *landmark = hud.landmark;
                align();
                if (hud.visitedSite) {
                    hud.landmark = landmark;
                    photo = true;
                    returnToCabin = hud.cockpit;
                    hud.cockpit = NO;
                    vista = hud.viewpoint;
                }
                hud.mapOpen = NO;
                hud.paused = NO;
            }
        }
        if (e.type == SDL_MOUSEMOTION && (e.motion.state & SDL_BUTTON_LMASK) && !hud.mapOpen && !hud.help &&
            !mapClick) {
            look =
                clamp(look + e.motion.xrel * .23f, hud.cockpit ? -52.f : -180.f, hud.cockpit ? 52.f : 180.f);
            tilt = clamp(tilt - e.motion.yrel * .16f, -14.f, 22.f);
        }
        if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) {
            if (!mapClick) {
                leavePhoto();
                look = tilt = 0;
            }
            mapClick = false;
        }
    }
    void tick(float dt, float throttle, float steer, bool handbrake) {
        if (stopped())
            return;
        auto &p = world.player;
        if (throttle != 0 || steer != 0 || handbrake) {
            cruising = false;
            leavePhoto();
        }
        if (cruising) {
            // Pause on the next tick so the final shutter sample and audio
            // block of the offline shot remain free of pause UI and silence.
            if (cruiseTime >= 40. - 1e-5) {
                cruising = false;
                hud.paused = YES;
                return;
            }
            dt = std::min(dt, float(40. - cruiseTime));
            constexpr float speed = 12.5f;
            throttle = clamp((speed - p.speed) * .45f + .00033f * speed * speed, 0.f, 1.f);
            steer = riversideSteering(p, float(cruiseTime) * .58f);
            cruiseTime += dt;
        }
        gas = throttle;
        clock += dt;
        braking = handbrake || throttle * p.speed < -.1f;
        world.step(dt, throttle, steer, handbrake);
        yaw += remainderf(p.yaw - yaw, 2.f * M_PI) * (1 - expf(-dt * 9.f));
        float dx = sin(p.yaw) * 1.5f, dz = -cos(p.yaw) * 1.5f;
        float grade =
            atanf((world.carHeight(p, p.x + dx, p.z + dz) - world.carHeight(p, p.x - dx, p.z - dz)) / 3.f);
        pitch += (clamp(grade, -.24f, .24f) - pitch) * (1 - expf(-dt * 9.f));
        hud.night += clamp(targetNight - hud.night, -dt * .65f, dt * .65f);
    }
    Camera camera() const {
        auto &p = world.player;
        float velocity = min(1.f, fabs(p.speed) / 12.f);
        float bump = velocity * (.006f * sin(6.1f * clock) + .002f * sin(17.f * clock));
        V origin{p.x, world.carHeight(p, p.x, p.z), p.z};
        float heading = p.yaw / rad;
        if (photo) {
            Camera site = vista;
            site.yaw += look;
            site.pitch += tilt;
            return site;
        }
        if (hud.cockpit) {
            Camera car{origin, heading, pitch / rad, 0, 87};
            car.position += car.right() * .308f + car.up() * (1.27f + bump) - car.forward() * .18f;
            car.yaw += look;
            car.pitch += tilt + 1.2f - .6f * braking;
            car.roll = -p.steer * velocity * 1.25f;
            return car;
        }
        Camera chase{origin, yaw / rad + look, 0, 0, 69.f + velocity * 5};
        V dir = chase.forward();
        float back = 2.7f;
        while (back < 7.8f) {
            V probe = origin - dir * (back + .55f);
            if (world.blocked(probe.x, probe.z))
                break;
            back += .25f;
        }
        chase.position = origin - dir * back + V{0, 2.92f + bump, 0};
        chase.position.y =
            max(chase.position.y, world.carHeight(p, chase.position.x, chase.position.z) + 1.55f);
        chase.pitch = tilt + atan2f(origin.y + 1.34f - chase.position.y, back + 2.f) / rad;
        return chase;
    }
    void draw(Engine &engine, Cmd cmd, Tex target, int samples = 1) {
        engine.fast = !hud.quality;
        engine.setSun(hud.night);
        engine.driveFrame(cmd, camera(), clock, hud.night, braking, pitch, hud.cockpit, samples);
        engine.develop(cmd, target);
    }
    // Offscreen captures composite the very same AppKit instruments used in
    // the window. This keeps map and keyboard regression tests reproducible.
    void capture(Engine &engine, const string &file, int samples = 4) {
        Cmd cmd = [engine.queue commandBuffer];
        draw(engine, cmd, engine.out, samples);
        saveFrame(engine, cmd, file);
    }
    void saveFrame(Engine &engine, Cmd cmd, const string &file) {
        [cmd commit];
        [cmd waitUntilCompleted];
        check(cmd.error);
        int w = engine.width, h = engine.height;
        vector<unsigned char> pixels(w * h * 4);
        [engine.out getBytes:pixels.data()
                 bytesPerRow:w * 4
                  fromRegion:MTLRegionMake2D(0, 0, w, h)
                 mipmapLevel:0];
        vector<unsigned char> overlay(w * h * 4);
        auto space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        auto ctx = CGBitmapContextCreate(overlay.data(), w, h, 8, w * 4, space,
                                         uint32_t(kCGBitmapByteOrder32Little) |
                                             uint32_t(kCGImageAlphaPremultipliedFirst));
        CGColorSpaceRelease(space);
        CGContextTranslateCTM(ctx, 0, h);
        CGContextScaleCTM(ctx, w / 1280., -h / 720.);
        [NSGraphicsContext saveGraphicsState];
        NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithCGContext:ctx flipped:YES];
        [hud drawRect:hud.bounds];
        [NSGraphicsContext restoreGraphicsState];
        CGContextRelease(ctx);
        for (size_t i = 0; i < pixels.size(); i += 4)
            if (overlay[i + 3])
                for (int k = 0; k < 3; k++)
                    pixels[i + k] = min(255, overlay[i + k] + pixels[i + k] * (255 - overlay[i + 3]) / 255);
        saveJpeg(file, w, h, std::move(pixels));
    }
    void tap(NSRect area) {
        SDL_Event click{};
        click.type = SDL_MOUSEBUTTONDOWN;
        click.button.button = SDL_BUTTON_LEFT;
        click.button.x = lround(NSMidX(area));
        click.button.y = lround(NSMidY(area));
        input(click);
        click.type = SDL_MOUSEBUTTONUP;
        input(click);
    }
    void key(SDL_Keycode key) {
        SDL_Event e{};
        e.type = SDL_KEYDOWN;
        e.key.keysym.sym = key;
        input(e);
    }
};
// One continuous Riverside shot or four city shots, all at the same eye height.
static void cinemaFrame(Ride &ride, Engine &engine, int frame, int fps, const string &file, bool preview,
                        float &throttle, bool riverside) {
    const int shot = riverside ? 0 : frame / (10 * fps);
    float t = (frame % (10 * fps)) / float(fps);
    constexpr float speeds[] = {14.f, 12.f, 13.f, 9.6f};
    constexpr Car starts[] = {{}, {806, -110, -69 * rad}, {344, -1250, -62 * rad}, {246, -861, 21 * rad}};
    auto &p = ride.world.player;
    float speed = speeds[shot];
    if (shot && frame % (10 * fps) == 0) {
        auto start = starts[shot];
        if (!ride.world.teleport(start.x, start.z, start.yaw))
            fail("Cinematic approach is blocked");
        ride.align();
        p.speed = speed;
    }
    if (shot == 1)
        ride.look = -6.f * sinf(t * .43f);
    if (shot == 2)
        ride.look = 4.f * sinf(t * .53f);
    if (shot == 3) {
        ride.look = 28.f * smooth((t - 5.f) / 5.f);
        ride.tilt = 8.f * smooth((t - 5.f) / 5.f);
    }
    float steer = shot ? 0 : riversideSteering(p, t);
    throttle = clamp((speed - p.speed) * .45f + .00033f * speed * speed, 0.f, 1.f);
    if (riverside) {
        float seconds = frame / float(fps);
        auto glance = [&](float at, float span) { return smooth(1.f - fabsf(seconds - at) / span); };
        ride.look = -9.f * glance(6, 5) + 8.f * glance(16, 7) - 5.f * glance(27, 5) + 4.f * glance(37, 6);
        ride.tilt = 3.4f * glance(16, 7) + 1.7f * glance(37, 6);
        throttle = steer = 0;
    }
    // Four poses through a 180-degree shutter. Sum in linear HDR before
    // bloom, tone mapping and the final JPEG. Never blend across a cut.
    Cmd cmd = preview ? nil : [engine.queue commandBuffer];
    if (!preview) {
        engine.fast = false;
        engine.setSun(ride.hud.night);
    }
    for (int phase = 0; phase < 4; phase++) {
        ride.tick((phase ? 1.f : 5.f) / (8 * fps), throttle, steer, false);
        if (!preview)
            engine.driveFrame(cmd, ride.camera(), ride.clock, ride.hud.night, ride.braking, ride.pitch, true,
                              4, phase);
    }
    throttle = ride.gas;
    if (!preview) {
        engine.develop(cmd, engine.out);
        ride.saveFrame(engine, cmd, file);
    } else if (frame % fps == 0)
        ride.capture(engine, file, 1);
}
static void demo(Ride &ride, Engine &engine, const string &mode) {
    constexpr int fps = 24, samples = 48000 / fps;
    bool riverside = mode == "riverside" || mode == "survey";
    bool cinema = riverside || mode == "cinema" || mode == "scout";
    bool preview = mode == "story" || mode == "scout" || mode == "survey";
    if (riverside)
        ride.key(SDLK_v);
    const string root = "build/motor/" + mode;
    const string folder = root + "/";
    fs::create_directories(folder);
    Sound sound;
    ofstream audio;
    if (!preview)
        audio.open(root + ".f32", ios::binary);
    vector<float> block(2 * samples);
    ride.key(SDLK_TAB); // Start with an uninterrupted view through the windscreen.
    motorhud::Gallery gallery(ride.hud.bounds.size);
    for (int frame = 0; frame < 40 * fps; ++frame)
        @autoreleasepool {
            float t = frame / float(fps);
            ostringstream name;
            name << folder << setw(4) << setfill('0') << (preview ? frame / fps : frame) << ".jpg";
            auto &p = ride.world.player;
            float throttle = 0;
            if (cinema)
                cinemaFrame(ride, engine, frame, fps, name.str(), preview, throttle, riverside);
            else {
                if (frame == 7 * fps) {
                    ride.key(SDLK_TAB);
                    ride.key(SDLK_c);
                }
                if (frame == 14 * fps || frame == 18 * fps || frame == 30 * fps)
                    ride.key(SDLK_m);
                if (frame == 18 * fps)
                    ride.tap(gallery.next);
                if (frame == 30 * fps) {
                    for (int i = 0; i < ride.hud.photoCount && ride.hud.photoIndex != 10; ++i)
                        ride.tap(gallery.previous);
                }
                if (frame == 16 * fps || frame == 20 * fps || frame == 32 * fps) {
                    ride.tap(gallery.jump);
                    if (ride.hud.mapOpen || !ride.photo || !ride.hud.landmark.length)
                        fail("Demo photo jump failed");
                }
                if (frame == 16 * fps || frame == 20 * fps || frame == 25 * fps || frame == 28 * fps)
                    ride.key(SDLK_n);
                if (ride.photo && !ride.hud.mapOpen) {
                    float time = t - (t < 19 ? 16 : t < 30 ? 20 : 32);
                    ride.look = (t < 19 ? 1 : -1) * 4.f * (smooth(time / 2.f) - .5f);
                }
                if (frame == 22 * fps || frame == 34 * fps) {
                    ride.leavePhoto();
                    ride.key(SDLK_c);
                    if (frame == 34 * fps)
                        ride.key(SDLK_TAB);
                }
                if (frame == 27 * fps)
                    ride.key(SDLK_c);
                float steer = 0;
                if (t < 14) {
                    steer = riversideSteering(p, t);
                    if (t >= 7)
                        ride.look = 135.f * smooth((t - 7.3f) / 6.4f);
                }
                if (t >= 27 && t < 30)
                    ride.look = 38.f * smooth((t - 27.f) / 3.f);
                if (t >= 34) {
                    ride.look = 14.f * smooth((t - 36.f) / 4.f);
                    ride.tilt = 5.f * smooth((t - 36.f) / 4.f);
                }
                float cruise = t < 14 ? 14.f : t < 22 ? 0.f : t < 30 ? 8.f : t < 34 ? 0.f : 13.f;
                throttle = clamp((cruise - p.speed) * .45f + .00033f * cruise * cruise, 0.f, 1.f);
                ride.tick(1.f / fps, throttle, steer, false);
                if (!preview || frame % fps == 0)
                    ride.capture(engine, name.str(), preview ? 1 : 4);
            }
            if (frame % fps == 0)
                cout << int(t) << " s: " << p.x << " " << p.z << " yaw " << p.yaw / rad << " v " << p.speed
                     << " steer " << p.steer << endl;
            if (!preview) {
                sound.render(ride.world, throttle, false, ride.stopped(), block.data(), samples);
                audio.write((char *)block.data(), block.size() * sizeof(float));
                if (!audio)
                    fail("Demo audio write failed");
            }
        }
}
static void proof(Ride &ride, Engine &engine) {
    fs::create_directories("build/motor");
    ride.capture(engine, "build/motor/cockpit.jpg");
    for (int i = 0; i < 200; ++i)
        ride.tick(1 / 60.f, i < 85 ? 1 : 0, i > 191 ? .31f : 0, false);
    if (ride.world.player.speed <= 2 || ride.world.player.steer <= 0)
        fail("Car did not move or steer");
    ride.capture(engine, "build/motor/turn.jpg");
    ride.key(SDLK_TAB);
    ride.capture(engine, "build/motor/glass.jpg");
    ride.look = 38;
    ride.capture(engine, "build/motor/right.jpg");
    ride.look = -36;
    ride.capture(engine, "build/motor/left.jpg");
    ride.key(SDLK_TAB);
    ride.key(SDLK_c);
    ride.capture(engine, "build/motor/chase.jpg");
    ride.look = 63;
    ride.capture(engine, "build/motor/profile.jpg");
    for (int side : {-90, 90}) {
        ride.look = side;
        ride.capture(engine, "build/motor/side" + to_string(side) + ".jpg");
    }
    ride.key(SDLK_m);
    auto before = ride.world.player.x;
    ride.tick(.01f, 1, 0, false);
    if (!ride.hud.mapOpen || before != ride.world.player.x)
        fail("Map did not freeze drive");
    ride.capture(engine, "build/motor/map.jpg");
    auto pin = motorhud::marker(motorhud::cityRect(ride.hud.bounds.size), motorhud::places[5]);
    ride.tap(NSMakeRect(pin.x, pin.y, 0, 0));
    if (ride.hud.mapOpen || abs(before - ride.world.player.x) < 200)
        fail("Map move failed");
    ride.key(SDLK_c);
    ride.capture(engine, "build/motor/city.jpg");
    ride.key(SDLK_n);
    for (int i = 0; i < 110; ++i)
        ride.tick(1 / 60.f, 0, 0, false);
    ride.capture(engine, "build/motor/night.jpg");
    ride.key(SDLK_r);
    ride.key(SDLK_q);
    ride.key(SDLK_TAB);
    ride.key(SDLK_p);
    if (!ride.hud.minimal || ride.hud.quality || !ride.stopped())
        fail("HUD controls failed");
    int id = 0;
    ride.key(SDLK_r);
    ride.hud.night = 0;
    ride.hud.minimal = YES;
    for (auto &location : motorhud::places) {
        ride.hud.mapOpen = YES;
        auto point = motorhud::marker(motorhud::cityRect(ride.hud.bounds.size), location);
        if (![ride.hud teleportAtX:point.x y:point.y])
            fail("Landmark jump failed");
        ride.align();
        ride.hud.mapOpen = NO;
        auto p = ride.world.player;
        cout << location.name.UTF8String << " " << p.x << " " << p.z << " " << p.yaw / rad << endl;
        ride.capture(engine, "build/motor/spot" + to_string(id++) + ".jpg", 1);
    }
    auto href = panoramaURL(Camera{{945, 4, -1108.9f}, -90, 8, 0, 74});
    if (![href.absoluteString
            containsString:@"viewpoint=-31.9500000%2C115.8650000&heading=270.00&pitch=8.00&fov=74.00"])
        fail("Bad Street View projection");
    motorhud::Gallery gallery(ride.hud.bounds.size);
    int count = int(ride.hud.photoCount);
    if (count < 10)
        fail("Missing photo guide");
    for (int i = 0; i < count; ++i) {
        ride.key(SDLK_m);
        if (i)
            ride.tap(gallery.next);
        int index = int(ride.hud.photoIndex);
        if (index != (i + 1) % count)
            fail("Photo selection failed");
        ride.tap(gallery.jump);
        if (ride.hud.mapOpen || !ride.photo || !ride.hud.landmark.length)
            fail("Photo jump failed");
        auto &p = ride.world.player;
        cout << "Photo " << index << " at " << p.x << " " << p.z << " yaw " << p.yaw / rad << " look "
             << ride.look << endl;
        ride.capture(engine, "build/motor/photo" + to_string(index) + ".jpg", 2);
        ride.tick(1 / 60.f, 1, 0, false);
        if (ride.photo || !ride.hud.cockpit)
            fail("Photo didn't release camera");
    }
    cout << "PASS photos, Street View projection" << endl;
    // Repeatable kerb and lane comparisons from a driver's eye, in metres.
    for (auto p : {Car{246, -861, 21 * rad}, Car{344, -1250, -62 * rad}, Car{806, -110, -69 * rad},
                   Car{2015, -438, -69 * rad}}) {
        if (!ride.world.teleport(p.x, p.z, p.yaw))
            fail("Road width checkpoint unreachable");
        ride.align();
        ride.hud.quality = YES;
        auto &c = ride.world.player;
        cout << "Cross-section " << p.x << ": " << c.x << " " << c.z << " " << c.yaw / rad << endl;
        ride.capture(engine, "build/motor/road" + to_string(int(p.x)) + ".jpg");
    }
    cout << "PASS cockpit, steering, chase, map, teleport, night, detail and pause" << endl;
    ride.key(SDLK_v);
    ride.key(SDLK_p);
    ride.tick(.05f, 0, 0, false);
    if (ride.cruiseTime != 0)
        fail("Paused Riverside cruise moved");
    ride.key(SDLK_p);
    ride.tick(1 / 60.f, 0, .3f, false);
    if (ride.cruising || ride.world.player.steer <= 0)
        fail("Steering did not override cruise");
    ride.key(SDLK_v);
    ride.tick(1 / 60.f, 0, 0, true);
    if (ride.cruising || !ride.braking)
        fail("Brake did not override cruise");
    ride.key(SDLK_v);
    ride.hud.minimal = YES;
    ride.hud.night = ride.targetNight = 0;
    auto &car = ride.world.player;
    for (int i = 0; i < 40 * 60; ++i) {
        if (i == 0 || i == 14 * 60 || i == 28 * 60 || i == 39 * 60)
            ride.capture(engine, "build/motor/riverside-" + to_string(i / 60) + ".jpg", 1);
        ride.tick(1 / 60.f, 0, 0, false);
        if (ride.stopped() || fabsf(drive::lateral(car.x, car.z)) > 2.1f || car.speed < 12.f)
            fail("Riverside cruise left its lane or stopped early");
    }
    ride.tick(1 / 60.f, 0, 0, false);
    if (ride.cruising || !ride.hud.paused || !ride.hud.cockpit || fabsf(car.travel - 500) > .2f)
        fail("Riverside cruise missed its endpoint");
    cout << "PASS Riverside takeover, pause, speed and " << car.travel << " m cruise" << endl;
}
} // namespace motor
static void motorViewer(string mode) {
    if (SDL_Init(SDL_INIT_VIDEO))
        fail(SDL_GetError());
    @autoreleasepool {
        motor::Ride ride;
        bool test = mode == "test";
        if (mode == "demo" || mode == "story" || mode == "cinema" || mode == "scout" || mode == "riverside" ||
            mode == "survey") {
            bool preview = mode == "story" || mode == "scout" || mode == "survey";
            Engine engine(preview ? 1280 : 1920, preview ? 720 : 1080, true, true, &ride.world);
            motor::demo(ride, engine, mode);
        } else if (mode == "proof") {
            Engine engine(1280, 720, true, true, &ride.world);
            motor::proof(ride, engine);
        } else {
            SDL_Window *window =
                SDL_CreateWindow("Perth  /  Riverside Drive     |     Map © OpenStreetMap contributors  ·  "
                                 "openstreetmap.org/copyright",
                                 SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 720, SDL_WINDOW_SHOWN);
            if (!window)
                fail(SDL_GetError());
            SDL_SysWMinfo info;
            SDL_VERSION(&info.version);
            if (!SDL_GetWindowWMInfo(window, &info))
                fail(SDL_GetError());
            NSView *host = info.info.cocoa.window.contentView;
            Engine engine(1920, 1080, true, true, &ride.world);
            auto surface = [[FlightSurface alloc] initWithFrame:host.bounds];
            surface.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
            auto layer = [CAMetalLayer layer];
            layer.device = engine.dev;
            layer.framebufferOnly = NO;
            layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
            surface.layer = layer;
            surface.wantsLayer = YES;
            [host addSubview:surface];
            [host addSubview:ride.hud];
            layer.drawableSize = CGSizeMake(engine.width, engine.height);
            layer.contentsGravity = kCAGravityResizeAspect;
            motor::Sound sound;
            if (!test && !sound.open())
                cerr << "Playing without audio: " << SDL_GetError() << endl;
            bool full = false;
            int frames = 0;
            double then = seconds(), start = then;
            double nextChart = 0;
            while (ride.running)
                @autoreleasepool {
                    SDL_Event e;
                    while (SDL_PollEvent(&e)) {
                        ride.input(e);
                        if (e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN ||
                            e.type == SDL_WINDOWEVENT)
                            nextChart = 0;
                    }
                    if (full != ride.fullscreen) {
                        full = ride.fullscreen;
                        SDL_SetWindowFullscreen(window, full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                    }
                    if (!ride.running)
                        break;
                    const int width = ride.hud.quality ? 1920 : 1280;
                    if (width != engine.width)
                        engine.resizeFrame(width, width * 9 / 16);
                    layer.drawableSize = CGSizeMake(engine.width, engine.height);
                    auto keys = SDL_GetKeyboardState(nullptr);
                    float throttle = (keys[SDL_SCANCODE_W] || keys[SDL_SCANCODE_UP]) -
                                     (keys[SDL_SCANCODE_S] || keys[SDL_SCANCODE_DOWN]);
                    float steer = (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT]) -
                                  (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT]);
                    if (test) {
                        if (frames == 45 || frames == 85)
                            ride.key(SDLK_c);
                        if (frames == 80 || frames == 84)
                            ride.key(SDLK_m);
                        throttle = frames < 40 ? 1 : 0;
                        steer = frames > 32 && frames < 39 ? .3f : 0;
                    }
                    double now = seconds();
                    float dt = clamp(float(now - then), .0001f, .075f);
                    then = now;
                    ride.hud.fps += .05f * (1 / dt - ride.hud.fps);
                    ride.tick(dt, throttle, steer, keys[SDL_SCANCODE_SPACE]);
                    sound.update(ride.world, ride.gas, keys[SDL_SCANCODE_SPACE], ride.stopped());
                    // Nothing moves on the full map. Only redraw on input
                    // or when the invalid-destination hint can expire.
                    if (!ride.hud.mapOpen || now >= nextChart) {
                        [ride.hud setNeedsDisplay:YES];
                        nextChart = ride.hud.mapOpen ? now + .5 : 0;
                    }
                    auto drawable = [layer nextDrawable];
                    if (!drawable)
                        continue;
                    Cmd cmd = [engine.queue commandBuffer];
                    ride.draw(engine, cmd, drawable.texture);
                    [cmd presentDrawable:drawable];
                    [cmd commit];
                    if (test) {
                        [cmd waitUntilCompleted];
                        check(cmd.error);
                        // Inspect the actual window layer, including the
                        // backing scale used by AppKit on this display.
                        if (frames == 83 || frames == 108) {
                            auto image = (__bridge CGImageRef)ride.hud.layer.contents;
                            if (!image)
                                fail("Empty window overlay");
                            auto bytes = CGDataProviderCopyData(CGImageGetDataProvider(image));
                            auto pixels = CFDataGetBytePtr(bytes);
                            auto size = ride.hud.bounds.size;
                            auto alpha = [&](double x, double y) {
                                size_t i = size_t(x / size.width * CGImageGetWidth(image));
                                size_t j = size_t(y / size.height * CGImageGetHeight(image));
                                return pixels[j * CGImageGetBytesPerRow(image) + 4 * i + 3];
                            };
                            if (frames == 83) {
                                motorhud::Gallery g(size);
                                if (alpha(NSMidX(g.jump), NSMidY(g.jump)) < 250)
                                    fail("Map action missing from layer");
                            } else {
                                auto r = std::clamp(size.height * .216, 114., 183.) / 2;
                                if (alpha(32 + r, size.height - r - 32) < 210 || alpha(32 + r, 32 + r) > 10)
                                    fail("Missing or inverted map inset");
                            }
                            CFRelease(bytes);
                        }
                        if (++frames == 120) {
                            cout << "PASS " << frames << " frames " << engine.width << "x" << engine.height
                                 << " at " << frames / (seconds() - start) << " fps" << endl;
                            if (ride.hud.quality) {
                                ride.key(SDLK_q);
                                ride.key(SDLK_r);
                                frames = 0;
                                start = then = seconds();
                            } else
                                ride.running = false;
                        }
                    }
                }
            [ride.hud removeFromSuperview];
            [surface removeFromSuperview];
            SDL_DestroyWindow(window);
        }
    }
    SDL_Quit();
}
