// Live-only Engine methods. Buffers referenced by a submitted command buffer
// remain immutable while the next frame's simulation advances.
// Cull contiguous blocks independently for the windscreen, rear mirror
// and sun. Keep triangle order and the full reflection structure intact.
void cullPlanes(bool light, bool close, V &eye, F4 *planes) {
    eye = globals.eye.xyz;
    V right = globals.right.xyz, up = globals.up.xyz;
    V x = globals.forward.xyz * (globals.right.w * 1.01f), y = x * globals.up.w;
    planes[0] = vec(x - right);
    planes[1] = vec(x + right);
    planes[2] = vec(y - up);
    planes[3] = vec(y + up);
    if (light) {
        eye = globals.driver.xyz + V{0, 32, 0};
        F4 a = globals.lightX, b = globals.lightY;
        if (close) {
            eye = globals.nearC.xyz;
            a = globals.nearX;
            b = globals.nearY;
        }
        planes[0] = a;
        planes[1] = vec(-a.xyz, a.w);
        planes[2] = b;
        planes[3] = vec(-b.xyz, b.w);
    }
}
void drawBlocks(id<MTLRenderCommandEncoder> enc, bool light, bool close = false) {
    auto &m = meshes.front();
    [enc setVertexBuffer:m.vertices offset:0 atIndex:0];
    [enc setVertexBuffer:m.instances offset:0 atIndex:1];
    V eye;
    F4 planes[4];
    cullPlanes(light, close, eye, planes);
    size_t first = 0, last = 0;
    auto flush = [&]() {
        if (last > first)
            [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:first vertexCount:last - first];
    };
    // Solid walls and ground first, then the few blocks with leaves or letters.
    for (bool holes : {false, true}) {
    if (light && holes)
        break;
    if (!light)
        [enc setRenderPipelineState:holes ? surface : solidSurface];
    first = last = 0;
    for (auto &bounds : cityBatches) {
        // Trim beyond its useful range costs triangles without adding pixels.
        bool visible = bounds.reach == 0 || (simd_distance(bounds.centre, globals.eye.xyz) < bounds.reach + simd_reduce_max(bounds.radius) &&
                                             !(light && !close));
        visible &= light || bounds.holes == holes;
        for (auto plane : planes) {
            V n = plane.xyz;
            if (simd_dot(bounds.centre - eye, n) + simd_dot(bounds.radius, simd_abs(n)) + plane.w < 0) {
                visible = false;
                break;
            }
        }
        if (!visible)
            flush();
        last = min(last + batchVertices, staticVertexCount);
        if (!visible)
            first = last;
    }
    flush();
    }
}
void prepareDrive(bool cockpit, float brake, float pitch) {
    const auto &player = world->player;
    globals.signals = world->signals.heads();
    if (streets) {
        auto &state = streets->signals.state;
        lamps = [dev newBufferWithBytes:state.data() length:state.size() * sizeof(float) options:MTLResourceStorageModeShared];
    }
    globals.driveInfo = {2, 0, float(cockpit), 0};
    float roadWheel = player.wheel;
    globals.controls = {roadWheel * 11, player.speed, pitch, brake}; // the angle of the steering wheel first
    globals.instruments = {player.rpm / 8000.f, fabsf(player.speed) / 50.f, 0, 0};
    globals.driver = {player.x, world->carHeight(player, player.x, player.z), player.z, player.yaw};
    // The closest fixtures illuminate the road and clearcoat at dusk.
    auto range = [&](F4 a) { return simd_length_squared(a.xyz - globals.driver.xyz); };
    size_t count = min(lights.size(), std::size(globals.lamps));
    std::partial_sort(lights.begin(), lights.begin() + count, lights.end(),
                      [&](F4 a, F4 b) { return range(a) < range(b); });
    std::copy_n(lights.begin(), count, globals.lamps);
    size_t roots = min(palmBases.size(), std::size(globals.roots));
    std::partial_sort(palmBases.begin(), palmBases.begin() + roots, palmBases.end(),
                      [&](F4 a, F4 b) { return range(a) < range(b); });
    std::copy_n(palmBases.begin(), roots, globals.roots);
    globals.instruments.w = float(roots);
    vector<vector<F4>> batches(fleet.size()), distant(fleet.size());
    struct Contact {
        F4 pose;
        float distance2;
        bool running;
    };
    vector<Contact> contacts;
    auto place = [&](const motor::Car &car, int id, bool parked = false) {
        float dx = car.x - player.x, dz = car.z - player.z;
        float distance2 = dx * dx + dz * dz;
        if (distance2 > (parked ? 145 * 145 : 275 * 275))
            return;
        auto &data = parked && distance2 > 38 * 38 ? distant[id] : batches[id];
        float a = car.yaw;
        float h = world->carHeight(car, car.x, car.z);
        float roadPitch = atanf((world->carHeight(car, car.x + sin(a) * 1.42f, car.z - cos(a) * 1.42f) -
                                 world->carHeight(car, car.x - sin(a) * 1.42f, car.z + cos(a) * 1.42f)) /
                                2.84f);
        // Negative instance tags distinguish the parked, player and traffic
        // lamps without duplicating a mesh for the brake-light state.
        float tag = parked ? -3.f : id == 0 ? -2.f : car.braking ? -1.25f : -1.f;
        data.push_back(F4{car.x, h, car.z, tag});
        data.push_back(F4{a, car.travel, id == 0 ? roadWheel : 0.f, id == 0 ? pitch : roadPitch});
        if (distance2 < (parked ? 36 * 36 : 90 * 90) &&
            (car.onDeck == player.onDeck || fabsf(h - globals.driver.y) < 2.5f))
            contacts.push_back({{car.x, car.z, cos(a), sin(a)}, distance2, !parked});
    };
    place(player, 0);
    for (size_t i = 0; i < world->traffic.size(); ++i) {
        const auto &car = world->traffic[i];
        if (car.edge >= 0)
            place(car, drive::trafficFinish(i));
    }
    size_t index = world->traffic.size();
    for (const auto &car : world->parked)
        place(car, drive::trafficFinish(index++), true);
    for (const auto &car : world->kerbside)
        place(car, drive::trafficFinish(index++), true);
    // Prioritise the nearest tyres, even on crowded streets. Running lights
    // occupy the first block of slots, parked cars only darken the pavement.
    size_t used = min(contacts.size(), std::size(globals.cars));
    auto end = contacts.begin() + used;
    std::partial_sort(contacts.begin(), end, contacts.end(),
                      [](const Contact &a, const Contact &b) { return a.distance2 < b.distance2; });
    auto parked = std::partition(contacts.begin(), end, [](const Contact &c) { return c.running; });
    globals.driveInfo.y = float(used);
    globals.instruments.z = float(parked - contacts.begin());
    for (size_t i = 0; i < used; ++i)
        globals.cars[i] = contacts[i].pose;
    auto upload = [&](Mesh &m, const vector<F4> &instances) {
        m.copies = int(instances.size() / 2);
        if (m.copies)
            m.instances = [dev newBufferWithBytes:instances.data()
                                           length:instances.size() * sizeof(F4)
                                          options:MTLResourceStorageModeShared];
    };
    for (size_t i = 0; i < fleet.size(); i++)
        upload(fleet[i], batches[i]);
    for (size_t i = 0; i < parkedFleet.size(); ++i)
        upload(parkedFleet[i], distant[i]);
    chooseTrees({player.x, globals.driver.y + 1.5f, player.z}, 700);
    vegetation.clear();
    for (size_t i = treeBegin; i < meshes.size(); i++) {
        const Mesh &m = meshes[i];
        const F4 *p = (const F4 *)m.instances.contents;
        vector<F4> instances;
        float radius = m.visibility > 0  ? m.visibility
                       : m.count > 30000 ? 66.f
                                         : (m.count > 4500 ? 268.f : 620.f);
        for (int j = 0; j < m.copies; ++j, p += 2) {
            float dx = p[0].x - player.x, dz = p[0].z - player.z;
            if (dx * dx + dz * dz < radius * radius) {
                instances.push_back(p[0]);
                instances.push_back(p[1]);
            }
        }
        auto subset = m;
        upload(subset, instances);
        vegetation.push_back(subset);
    }
}
void driveFrame(Cmd cmd, Camera cam, float time, float night, float brake, float pitch, float cabinHeight, bool cockpit,
                int samples = 1, int phase = -1) {
    prepareDrive(cockpit, brake, pitch);
    if (cockpit) globals.driver.y = cabinHeight;
    present(cmd, cam, time, night, pitch, cockpit, samples, phase);
}
// Shadows, the three mirrors, then the view itself.
void present(Cmd cmd, Camera cam, float time, float night, float pitch, bool cockpit, int samples, int phase) {
    globals.eye = vec(cam.position, time);
    // The close shadow map follows the viewer in whole texels, so its edges never crawl.
    V side = globals.lightX.xyz, rise = globals.lightY.xyz;
    constexpr float reach = 52;
    float texel = 2 * reach / shadowSize;
    V centre = cam.position + simd_normalize(V{cam.forward().x, 0, cam.forward().z} + V{1e-4f, 0, 0}) * (reach * .45f);
    centre += side * (roundf(simd_dot(centre, side) / texel) * texel - simd_dot(centre, side)) +
              rise * (roundf(simd_dot(centre, rise) / texel) * texel - simd_dot(centre, rise));
    globals.nearX = vec(side, reach);
    globals.nearY = vec(rise, reach);
    globals.nearC = vec(centre);
    draw(cmd, true);
    draw(cmd, true, true);
    drawPortraits(cmd, cam);
    if (cockpit) {
        // Independent live rear and wing cameras. Skip a feed only when
        // the entire glass is outside the viewing frustum. All three draws
        // share the same scratch colour, normal and depth attachments.
        Camera body{globals.driver.xyz, globals.driver.w / rad, pitch / rad, 0, 70};
        auto offset = [&](V p) {
            return body.position + p.x * body.right() + p.y * body.up() - p.z * body.forward();
        };
        float sx = tanf(cam.fov * rad * .5f), sy = sx * height / width;
        auto visible = [&](V centre) {
            V v = centre - cam.position;
            float depth = simd_dot(v, cam.forward());
            return depth > -.18f && fabsf(simd_dot(v, cam.right())) < sx * depth + .25f &&
                   fabsf(simd_dot(v, cam.up())) < sy * depth + .23f;
        };
        auto feed = [&](Tex __strong &target, float side) {
            Camera mirror{
                side ? offset(motor::wingGlass(side)) : offset(V{0, 1.34f, 1.50f}),
                body.yaw + 180 - side * 17.f, -body.pitch - (side ? 5.f : 2.f), 0, side ? 59.f : 70.f};
            int w = mirrorWidth, h = mirrorHeight;
            auto exchangeTargets = [&]() {
                swap(width, w);
                swap(height, h);
                swap(base, rearBase);
                swap(normal, rearNormal);
                swap(extra, rearExtra);
                swap(motion, rearMotion);
                swap(depth, rearDepth);
                swap(hdr, target);
                globals.viewport = {float(width), float(height), 0, 0};
            };
            exchangeTargets();
            globals.driveInfo.w = 1;
            sample(cmd, mirror, time, night, 0, 0, 0);
            globals.driveInfo.w = 0;
            exchangeTargets();
        };
        if (visible(offset(motor::rearGlass))) feed(rear, 0);
        if (visible(offset(motor::wingGlass(-1)))) feed(leftMirror, -1);
        if (visible(offset(motor::wingGlass(1)))) feed(rightMirror, 1);
    }
    // Rotated four-sample pattern resolves thin spokes and mullions in
    // exported frames. The interactive window uses one centred sample.
    if (samples == 1)
        sample(cmd, cam, time, night, jitter[0], jitter[1], 0);
    else {
        constexpr float offset[4][2] = {{-.375f, -.125f}, {-.125f, .375f}, {.125f, -.375f}, {.375f, .125f}};
        // A time-sampled shutter supplies a new pose for each phase.
        for (int i = 0; i < 4; ++i)
            if (phase < 0 || i == phase)
                sample(cmd, cam, time, night, offset[i][0], offset[i][1], i);
    }
}
