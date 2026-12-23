// The native viewer shares the renderer, coordinate system and simulation clock
// with the offline camera. The Metal surface and AppKit controls are siblings.
#import <AppKit/AppKit.h>
#include <SDL_syswm.h>

struct Transport {
    bool playing = true;
    bool detached = false;
    bool quality = true;
    float time = 0.f, night = 0.f;
    Camera cam = pathAt(0);
    void seek(float seconds) {
        playing = false;
        time = std::clamp(roundf(seconds * 24.f) / 24.f, 0.f, 40.f);
    }
    void select(int view) {
        detached = view != 0;
        switch (view) {
        case 0:
            cam = pathAt(time);
            break;
        case 1:
            cam = {{121, 112, 288}, 0, -8, 0, 76};
            break;
        case 2:
            cam = {{-1350, 215, -170}, 90, -3, 0, 62};
            break;
        case 4:
            cam = civic[0].camera;
            cam.fov = 85.f;
            break;
        case 3:
            cam = {{420, 300, -605}, -138, -31, 0, 77};
            break;
        }
    }
};
@interface FlightSurface : NSView
@end
@implementation FlightSurface
- (NSView *)hitTest:(NSPoint)point {
    return nil;
}
@end
@interface FlightControls : NSView
@property(nonatomic, assign) Transport *state;
@property(nonatomic, strong) NSSlider *timeline;
@property(nonatomic, strong) NSSlider *light;
@property(nonatomic, strong) NSButton *playButton;
@property(nonatomic, strong) NSButton *explore;
@property(nonatomic, strong) NSButton *trace;
@property(nonatomic, strong) NSTextField *clockText;
@property(nonatomic, strong) NSSegmentedControl *cameras;
- (instancetype)initWithTransport:(Transport *)state;
- (void)sync;
@end
@implementation FlightControls
- (void)togglePlay:(id)sender {
    self.state->playing = !self.state->playing;
}
- (void)toggleCam:(id)sender {
    self.state->detached = !self.state->detached;
}
- (void)toggleQuality:(id)sender {
    self.state->quality = !self.state->quality;
}
- (void)selectView:(NSSegmentedControl *)sender {
    self.state->select((int)sender.selectedSegment);
}
- (void)seek:(NSSlider *)sender {
    self.state->seek(sender.floatValue);
}
- (void)lighting:(NSSlider *)sender {
    self.state->night = sender.floatValue;
}
- (instancetype)initWithTransport:(Transport *)state {
    self = [super initWithFrame:NSMakeRect(0, 0, 1280, 88)];
    if (!self)
        return nil;
    self.state = state;
    self.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
    self.wantsLayer = YES;
    self.layer.backgroundColor = [NSColor colorWithSRGBRed:.055 green:.075 blue:.102 alpha:1.].CGColor;
    _playButton = [NSButton buttonWithTitle:@"Pause" target:self action:@selector(togglePlay:)];
    _playButton.frame = NSMakeRect(12, 47, 92, 32);
    _clockText = [NSTextField labelWithString:@"00:00:00"];
    _clockText.frame = NSMakeRect(117, 53, 85, 20);
    _clockText.font = [NSFont monospacedDigitSystemFontOfSize:13 weight:NSFontWeightMedium];
    _timeline = [NSSlider sliderWithValue:0 minValue:0 maxValue:40 target:self action:@selector(seek:)];
    _timeline.frame = NSMakeRect(205, 53, 1050, 22);
    _timeline.continuous = YES;
    _explore = [NSButton buttonWithTitle:@"Detach" target:self action:@selector(toggleCam:)];
    _explore.frame = NSMakeRect(12, 8, 135, 32);
    _cameras =
        [NSSegmentedControl segmentedControlWithLabels:@[ @"Flight", @"Quay", @"Kings Park", @"Rooftop", @"Civic Heart" ]
                                          trackingMode:NSSegmentSwitchTrackingMomentary
                                                target:self
                                                action:@selector(selectView:)];
    _cameras.frame = NSMakeRect(157, 9, 423, 30);
    _trace = [NSButton buttonWithTitle:@"Reflections" target:self action:@selector(toggleQuality:)];
    _trace.frame = NSMakeRect(588, 8, 166, 32);
    _light = [NSSlider sliderWithValue:0 minValue:0 maxValue:1 target:self action:@selector(lighting:)];
    _light.frame = NSMakeRect(1010, 13, 183, 22);
    NSTextField *dusk = [NSTextField labelWithString:@"Sunset"];
    dusk.frame = NSMakeRect(952, 15, 53, 18);
    NSTextField *night = [NSTextField labelWithString:@"Night"];
    night.frame = NSMakeRect(1204, 15, 56, 18);
    for (NSControl *item in
         @[ _playButton, _clockText, _timeline, _light, _explore, _trace, _cameras, dusk, night ]) {
        item.focusRingType = NSFocusRingTypeNone;
        [self addSubview:item];
    }
    [self sync];
    return self;
}
- (void)sync {
    const Transport &t = *self.state;
    self.playButton.title = t.playing ? @"Pause" : @"Play";
    self.explore.title = t.detached ? @"Rejoin flight" : @"Detach camera";
    self.trace.title = t.quality ? @"Ray tracing on" : @"Ray tracing off";
    int frame = int(t.time * 24);
    self.clockText.stringValue = [NSString stringWithFormat:@"00:%02d:%02d", frame / 24, frame % 24];
    self.timeline.floatValue = t.time;
    self.light.floatValue = t.night;
}
@end

static void viewer(bool test) {
    if (SDL_Init(SDL_INIT_VIDEO))
        fail(SDL_GetError());
    SDL_Window *window = SDL_CreateWindow("Perth  /  Synthetic Reality     |     Map © OpenStreetMap contributors  ·  openstreetmap.org/copyright", SDL_WINDOWPOS_CENTERED,
                                          SDL_WINDOWPOS_CENTERED, 1280, 808, SDL_WINDOW_SHOWN);
    if (!window)
        fail(SDL_GetError());
    SDL_SysWMinfo info;
    SDL_VERSION(&info.version);
    if (!SDL_GetWindowWMInfo(window, &info))
        fail(SDL_GetError());
    NSView *host = info.info.cocoa.window.contentView;
    Engine engine(1280, 720, true);
    FlightSurface *surface = [[FlightSurface alloc] initWithFrame:NSMakeRect(0, 88, 1280, 720)];
    CAMetalLayer *layer = [CAMetalLayer layer];
    layer.device = engine.dev;
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer.framebufferOnly = NO;
    CGColorSpaceRef srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB); // or a wide-gamut display oversaturates
    layer.colorspace = srgb;
    CGColorSpaceRelease(srgb);
    surface.layer = layer;
    surface.wantsLayer = YES;
    [host addSubview:surface];
    layer.drawableSize = CGSizeMake(1280, 720);
    Transport t;
    FlightControls *controls = [[FlightControls alloc] initWithTransport:&t];
    [host addSubview:controls];
    Camera &cam = t.cam;
    bool run = true;
    double then = seconds();
    int frames = 0;
    while (run) {
        @autoreleasepool {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT)
                    run = false;
                if (e.type == SDL_KEYDOWN) {
                    auto key = e.key.keysym.sym;
                    if (e.key.repeat && key != SDLK_LEFT && key != SDLK_RIGHT && key != SDLK_LEFTBRACKET &&
                        key != SDLK_RIGHTBRACKET)
                        continue;
                    switch (key) {
                    case SDLK_ESCAPE:
                        run = false;
                        break;
                    case SDLK_SPACE:
                        t.playing = !t.playing;
                        break;
                    case SDLK_LEFT:
                        t.seek(t.time - 1.f / 24);
                        break;
                    case SDLK_RIGHT:
                        t.seek(t.time + 1.f / 24);
                        break;
                    case SDLK_HOME:
                        t.time = 0;
                        t.select(0);
                        t.playing = true;
                        break;
                    case SDLK_f:
                        t.detached = !t.detached;
                        break;
                    case SDLK_r:
                        t.select(0);
                        t.playing = true;
                        break;
                    case SDLK_n:
                        t.night = t.night > .5 ? 0 : 1;
                        break;
                    case SDLK_LEFTBRACKET:
                        t.night = max(0.f, t.night - .1f);
                        break;
                    case SDLK_RIGHTBRACKET:
                        t.night = min(1.f, t.night + .1f);
                        break;
                    case SDLK_1:
                    case SDLK_2:
                    case SDLK_3:
                    case SDLK_4:
                    case SDLK_5:
                        t.select(key - SDLK_1);
                        break;
                    }
                }
                if (e.type == SDL_MOUSEMOTION && e.motion.y < 720 && (e.motion.state & SDL_BUTTON_LMASK)) {
                    t.detached = true;
                    cam.yaw += .14f * e.motion.xrel;
                    cam.pitch = clamp(cam.pitch - .14f * e.motion.yrel, -88.f, 88.f);
                }
                if (e.type == SDL_MOUSEWHEEL) {
                    t.detached = true;
                    cam.fov = clamp(cam.fov - 2.f * e.wheel.y, 22.f, 100.f);
                }
            }
            if (test) {
                if (frames == 0) {
                    controls.timeline.floatValue = 18;
                    [controls seek:controls.timeline];
                }
                if (frames == 1) {
                    [controls toggleCam:nil];
                    cam.position.x += 75;
                    controls.light.floatValue = .3f;
                    [controls lighting:controls.light];
                }
                if (frames == 2) {
                    controls.light.floatValue = 1;
                    [controls lighting:controls.light];
                }
                if (frames == 3) {
                    t.select(2);
                    t.select(4);
                    if (!t.detached || simd_distance(cam.position, civic[0].camera.position) > .001)
                        fail("Civic Heart camera failed");
                }
                if (frames == 4) {
                    t.select(0);
                    t.night = 0;
                }
                if (frames == 5) {
                    [controls togglePlay:nil];
                    [controls toggleQuality:nil];
                }
                if (frames < 5 && (t.playing || t.time != 18))
                    fail("Transport drifted while paused");
                if (frames == 4 && (t.detached || simd_distance(cam.position, pathAt(18).position) > .001))
                    fail("Camera failed to rejoin");
                if (frames == 5 && (!t.playing || t.quality))
                    fail("Play or quality control failed");
            }
            double now = seconds();
            float dt = min(.18, now - then);
            then = now;
            if (t.playing)
                t.time = fmod(t.time + dt, 40.f);
            if (!t.detached)
                cam = pathAt(t.time);
            else {
                auto keys = SDL_GetKeyboardState(nullptr);
                float speed = (keys[SDL_SCANCODE_LSHIFT] ? 265.f : 58.f) * dt;
                cam.position +=
                    speed * (cam.forward() * float(keys[SDL_SCANCODE_W] - keys[SDL_SCANCODE_S]) +
                             cam.right() * float(keys[SDL_SCANCODE_D] - keys[SDL_SCANCODE_A]) +
                             V{0, 1, 0} * float(keys[SDL_SCANCODE_E] - keys[SDL_SCANCODE_Q]));
                cam.position.y = max(2.f, cam.position.y);
            }
            engine.fast = !t.quality;
            engine.setSun(t.night);
            if (test) {
                auto sun = engine.globals.sun;
                if ((frames == 1 && !(sun.y > .07f && sun.y < .08f)) ||
                    (frames == 2 && !(sun.y < 0 && sun.w == 0)) ||
                    (frames == 4 && !(sun.y > .15f && sun.w == 1)))
                    fail("Sun failed to follow lighting slider");
            }
            [controls sync];
            auto drawable = [layer nextDrawable];
            if (!drawable) {
                if (test)
                    fail("No drawable");
                continue;
            }
            Cmd cmd = [engine.queue commandBuffer];
            engine.sample(cmd, cam, t.time, t.night, 0, 0, 0);
            engine.develop(cmd, drawable.texture);
            [cmd presentDrawable:drawable];
            [cmd commit];
            if (test) {
                [cmd waitUntilCompleted];
                check(cmd.error);
                if (++frames == 6) {
                    cout << "PASS: scrub, pause, detach, night, preset, rejoin, resume, quality and "
                            "presentation"
                         << endl;
                    run = false;
                }
            }
        }
    }
    [controls removeFromSuperview];
    [surface removeFromSuperview];
    SDL_DestroyWindow(window);
    SDL_Quit();
}
