// Perth | native Metal renderer and interactive flight viewer
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL.h>
#include <turbojpeg.h>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <vector>
#include <string>
#include <iostream>
#include <iomanip>
#include <future>
#include <sstream>
#include "camera.hpp"
namespace fs = std::filesystem;
using namespace std;
using Clock = chrono::steady_clock;
using Tex = id<MTLTexture>;
using Buffer = id<MTLBuffer>;
using Cmd = id<MTLCommandBuffer>;
using Pipeline = id<MTLRenderPipelineState>;
struct Uniforms {
    F4 eye, right, up, forward, sun, lightX, lightY, viewport, settings;
    F4 wake[64];
};
struct Mesh {
    Buffer vertices, instances;
    int count, copies;
};
static auto startTime = Clock::now();
static double seconds() {
    return chrono::duration<double>(Clock::now() - startTime).count();
}
static F4 vec(V v, float w = 0) {
    return {v.x, v.y, v.z, w};
}
static void fail(const string &msg) {
    cerr << msg << "\n";
    exit(1);
}
static void check(NSError *err) {
    if (err)
        fail(err.localizedDescription.UTF8String);
}
static NSData *readFile(string file) {
    auto data = [NSData dataWithContentsOfFile:@(file.c_str()) options:NSDataReadingMappedIfSafe error:nil];
    if (!data)
        fail("Can't read " + file);
    return data;
}
struct Engine {
    int width, height, shadowSize;
    bool fast;
    id<MTLDevice> dev;
    id<MTLCommandQueue> queue;
    id<MTLLibrary> library;
    id<MTLDepthStencilState> depthState;
    id<MTLAccelerationStructure> city;
    Pipeline surface, shadowPipe;
    id<MTLComputePipelineState> shade, finish, bloom;
    Tex base, normal, depth, sunDepth, sky, ground, hdr, glow, out;
    vector<Mesh> meshes;
    Uniforms globals = {};
    size_t staticVertexCount = 0, totalTriangles = 0;
    int numWakes = 0;
    Tex texture(int w, int h, MTLPixelFormat format, MTLTextureUsage usage, bool mips = false,
                bool shared = false) {
        auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
                                                                       width:w
                                                                      height:h
                                                                   mipmapped:mips];
        desc.usage = usage;
        desc.storageMode = shared ? MTLStorageModeShared : MTLStorageModePrivate;
        Tex t = [dev newTextureWithDescriptor:desc];
        if (!t)
            fail("Texture allocation failed");
        return t;
    }
    id<MTLComputePipelineState> compute(NSString *name) {
        NSError *err = nil;
        auto p = [dev newComputePipelineStateWithFunction:[library newFunctionWithName:name] error:&err];
        check(err);
        return p;
    }
    Pipeline raster(bool shadow) {
        auto p = [MTLRenderPipelineDescriptor new];
        p.vertexFunction = [library newFunctionWithName:shadow ? @"lightVertex" : @"mainVertex"];
        p.depthAttachmentPixelFormat = MTLPixelFormatDepth32Float;
        if (!shadow) {
            p.fragmentFunction = [library newFunctionWithName:@"materials"];
            p.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA16Float;
            p.colorAttachments[1].pixelFormat = MTLPixelFormatRGBA16Float;
        }
        NSError *err = nil;
        Pipeline result = [dev newRenderPipelineStateWithDescriptor:p error:&err];
        check(err);
        return result;
    }
    void loadTextures() {
        auto data = readFile("data/sky.rgba16");
        sky = texture(8192, 2051, MTLPixelFormatRGBA16Float, MTLTextureUsageShaderRead, true, true);
        if (data.length != 8192 * 2051 * 8)
            fail("Bad sky map");
        [sky replaceRegion:MTLRegionMake2D(0, 0, 8192, 2051)
               mipmapLevel:0
                 withBytes:data.bytes
               bytesPerRow:8192 * 8];
        int w = 1, h = 1, sub, color;
        vector<unsigned char> pixels(4, 255);
        if (fs::exists("data/ground.jpg")) {
            auto jpg = readFile("data/ground.jpg");
            tjhandle decoder = tjInitDecompress();
            if (tjDecompressHeader3(decoder, (const unsigned char *)jpg.bytes, jpg.length, &w, &h, &sub,
                                    &color))
                fail("Bad JPEG");
            pixels.resize(size_t(w) * h * 4);
            if (tjDecompress2(decoder, (const unsigned char *)jpg.bytes, jpg.length, pixels.data(), w, 0, h,
                              TJPF_RGBA, 0))
                fail("Ground decode failed");
            tjDestroy(decoder);
        }
        ground = texture(w, h, MTLPixelFormatRGBA8Unorm_sRGB, MTLTextureUsageShaderRead, true, true);
        [ground replaceRegion:MTLRegionMake2D(0, 0, w, h)
                  mipmapLevel:0
                    withBytes:pixels.data()
                  bytesPerRow:4 * w];
        auto cmd = [queue commandBuffer];
        auto enc = [cmd blitCommandEncoder];
        [enc generateMipmapsForTexture:ground];
        [enc generateMipmapsForTexture:sky];
        [enc endEncoding];
        [cmd commit];
        [cmd waitUntilCompleted];
        check(cmd.error);
    }
    Buffer readBuffer(string path) {
        NSData *bytes = readFile(path);
        return [dev newBufferWithBytes:bytes.bytes
                                length:bytes.length
                               options:MTLResourceStorageModeShared];
    }
    void loadGeometry() {
        F4 identity[] = {{0, 0, 0, 1}, {0, 1, 1, 1}};
        Buffer one = [dev newBufferWithBytes:identity
                                      length:sizeof(identity)
                                     options:MTLResourceStorageModeShared];
        vector<string> files;
        for (auto f : {"data/geo.bin", "data/landmarks.bin", "data/detail.bin"}) {
            if (!fs::exists(f))
                continue;
            files.push_back(f);
            staticVertexCount += fs::file_size(f) / 64;
        }
        if (staticVertexCount == 0)
            fail("Missing scene geometry");
        auto all = [dev newBufferWithLength:staticVertexCount * 64 options:MTLResourceStorageModeShared];
        size_t cursor = 0;
        for (auto &path : files) {
            auto n = fs::file_size(path);
            if (n % 192)
                fail("Invalid mesh " + path);
            if (!ifstream(path, ios::binary).read((char *)all.contents + cursor, n))
                fail("Mesh read failed");
            cout << path << " " << n / 192 << " triangles\n";
            cursor += n;
        }
        meshes.push_back({all, one, int(staticVertexCount), 1});
        if (fs::exists("data/life.bin")) {
            auto buf = readBuffer("data/life.bin");
            meshes.push_back({buf, one, int(buf.length / 64), 1});
        }
        for (int i = 0; i < 64; i++) {
            auto path = "data/tree" + to_string(i);
            if (!fs::exists(path + ".inst") || !fs::file_size(path + ".inst"))
                continue;
            auto buf = readBuffer(path + ".bin"), inst = readBuffer(path + ".inst");
            meshes.push_back({buf, inst, int(buf.length / 64), int(inst.length / 32)});
        }
        ifstream wakes("data/wakes.txt");
        float x, z, vx, vz, beam;
        while (numWakes < 32 && wakes >> x >> z >> vx >> vz >> beam) {
            globals.wake[numWakes * 2] = {x, z, vx, vz};
            globals.wake[numWakes * 2 + 1] = {beam, 0, 0, 0};
            ++numWakes;
        }
        for (auto &mesh : meshes)
            totalTriangles += size_t(mesh.count / 3) * mesh.copies;
        cout << "Raster " << totalTriangles << " triangles, " << numWakes << " wakes\n";
        auto geo = [MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
        geo.vertexBuffer = all;
        geo.vertexStride = 64;
        geo.vertexFormat = MTLAttributeFormatFloat3;
        geo.triangleCount = staticVertexCount / 3;
        geo.opaque = YES;
        auto desc = [MTLPrimitiveAccelerationStructureDescriptor descriptor];
        desc.geometryDescriptors = @[ geo ];
        auto sizes = [dev accelerationStructureSizesWithDescriptor:desc];
        city = [dev newAccelerationStructureWithSize:sizes.accelerationStructureSize];
        auto scratch = [dev newBufferWithLength:sizes.buildScratchBufferSize
                                        options:MTLResourceStorageModePrivate];
        Cmd cmd = [queue commandBuffer];
        auto enc = [cmd accelerationStructureCommandEncoder];
        [enc buildAccelerationStructure:city descriptor:desc scratchBuffer:scratch scratchBufferOffset:0];
        [enc endEncoding];
        [cmd commit];
        [cmd waitUntilCompleted];
        check(cmd.error);
    }
    Engine(int w, int h, bool preview = false)
        : width(w), height(h), shadowSize(preview ? 4096 : 8192), fast(preview) {
        dev = MTLCreateSystemDefaultDevice();
        if (!dev || !dev.supportsRaytracing)
            fail("A ray tracing capable Metal device is required");
        queue = [dev newCommandQueue];
        cout << dev.name.UTF8String << " | " << w << "x" << h << endl;
        NSError *err = nil;
        auto src = [NSString stringWithContentsOfFile:@"src/perth.metal"
                                             encoding:NSUTF8StringEncoding
                                                error:&err];
        check(err);
        library = [dev newLibraryWithSource:src options:nil error:&err];
        if (!library)
            check(err);
        shadowPipe = raster(true);
        surface = raster(false);
        shade = compute(@"illuminate");
        finish = compute(@"grade");
        bloom = compute(@"highlights");
        auto dep = [MTLDepthStencilDescriptor new];
        dep.depthCompareFunction = MTLCompareFunctionGreater;
        dep.depthWriteEnabled = YES;
        depthState = [dev newDepthStencilStateWithDescriptor:dep];
        auto rasterUse = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
        auto rw = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
        base = texture(w, h, MTLPixelFormatRGBA16Float, rasterUse);
        normal = texture(w, h, MTLPixelFormatRGBA16Float, rasterUse);
        depth = texture(w, h, MTLPixelFormatDepth32Float, rasterUse);
        sunDepth = texture(shadowSize, shadowSize, MTLPixelFormatDepth32Float, rasterUse);
        hdr = texture(w, h, MTLPixelFormatRGBA16Float, rw);
        glow = texture((w + 3) / 4, (h + 3) / 4, MTLPixelFormatRGBA16Float, rw, true);
        out = texture(w, h, MTLPixelFormatBGRA8Unorm, rw, false, true);
        @autoreleasepool {
            loadTextures();
            loadGeometry();
        }
        setSun(0);
        globals.viewport = {float(w), float(h), 0, 0};
        Cmd cmd = [queue commandBuffer];
        draw(cmd, true);
        [cmd commit];
        [cmd waitUntilCompleted];
        check(cmd.error);
        cout << fixed << setprecision(3) << "Ready in " << seconds() << " s, allocated "
             << dev.currentAllocatedSize / 1.e9 << " GB" << endl;
    }
    // Only the interactive viewer advances the sun. Offline exposures keep the original lighting.
    void setSun(float slider) {
        V sun = simd_normalize(V{-.893f, .153f, .425f});
        if (slider > 0) {
            float elevation = (1 - slider) * asinf(sun.y) - slider * 6.f * rad;
            V west = simd_normalize(V{sun.x, 0, sun.z});
            sun = west * cosf(elevation) + V{0, sinf(elevation), 0};
        }
        V horizontal = simd_normalize(simd_cross(sun, V{0, 1, 0}));
        globals.sun = vec(sun, smooth(sun.y / .045f));
        globals.lightX = vec(horizontal, 3400);
        globals.lightY = vec(simd_cross(horizontal, sun), 970);
    }
    void draw(Cmd cmd, bool light) {
        auto pass = [MTLRenderPassDescriptor renderPassDescriptor];
        pass.depthAttachment.texture = light ? sunDepth : depth;
        pass.depthAttachment.clearDepth = 0;
        pass.depthAttachment.loadAction = MTLLoadActionClear;
        pass.depthAttachment.storeAction = MTLStoreActionStore;
        if (!light) {
            for (int i = 0; i < 2; ++i) {
                auto a = pass.colorAttachments[i];
                a.texture = i ? normal : base;
                a.loadAction = MTLLoadActionDontCare;
                a.storeAction = MTLStoreActionStore;
            }
        }
        auto enc = [cmd renderCommandEncoderWithDescriptor:pass];
        [enc setRenderPipelineState:light ? shadowPipe : surface];
        [enc setDepthStencilState:depthState];
        [enc setVertexBytes:&globals length:sizeof(globals) atIndex:2];
        if (!light) {
            [enc setFragmentTexture:ground atIndex:0];
            [enc setFragmentBytes:&globals length:sizeof(globals) atIndex:2];
        }
        for (auto &m : meshes) {
            [enc setVertexBuffer:m.vertices offset:0 atIndex:0];
            [enc setVertexBuffer:m.instances offset:0 atIndex:1];
            [enc drawPrimitives:MTLPrimitiveTypeTriangle
                    vertexStart:0
                    vertexCount:m.count
                  instanceCount:m.copies];
        }
        [enc endEncoding];
    }
    void dispatch(id<MTLComputeCommandEncoder> enc, id<MTLComputePipelineState> pipe, Tex target) {
        [enc setComputePipelineState:pipe];
        [enc setBytes:&globals length:sizeof(globals) atIndex:0];
        [enc dispatchThreads:MTLSizeMake(target.width, target.height, 1)
            threadsPerThreadgroup:MTLSizeMake(16, 8, 1)];
        [enc endEncoding];
    }
    void sample(Cmd cmd, Camera cam, float time, float night, float jx, float jy, int pass) {
        globals.eye = vec(cam.position, time);
        globals.right = vec(cam.right(), tan(cam.fov * rad * .5f));
        globals.up = vec(cam.up(), float(height) / width);
        globals.forward = vec(cam.forward(), night);
        globals.viewport.z = jx;
        globals.viewport.w = jy;
        globals.settings = {float(pass), float(numWakes), float(fast), cam.pitch};
        if (pass == 0)
            draw(cmd, true);
        draw(cmd, false);
        auto enc = [cmd computeCommandEncoder];
        [enc setTexture:base atIndex:0];
        [enc setTexture:normal atIndex:1];
        [enc setTexture:depth atIndex:2];
        [enc setTexture:sunDepth atIndex:3];
        [enc setTexture:sky atIndex:4];
        [enc setTexture:hdr atIndex:5];
        [enc setBuffer:meshes[0].vertices offset:0 atIndex:1];
        [enc setAccelerationStructure:city atBufferIndex:2];
        dispatch(enc, shade, hdr);
    }
    void develop(Cmd cmd, Tex target) {
        auto enc = [cmd computeCommandEncoder];
        [enc setTexture:hdr atIndex:0];
        [enc setTexture:glow atIndex:1];
        dispatch(enc, bloom, glow);
        auto blit = [cmd blitCommandEncoder];
        [blit generateMipmapsForTexture:glow];
        [blit endEncoding];
        enc = [cmd computeCommandEncoder];
        [enc setTexture:hdr atIndex:0];
        [enc setTexture:glow atIndex:1];
        [enc setTexture:target atIndex:2];
        dispatch(enc, finish, target);
    }
};
static void saveJpeg(string path, int w, int h, vector<unsigned char> pixels) {
    tjhandle compressor = tjInitCompress();
    unsigned char *data = nullptr;
    unsigned long size = 0;
    if (tjCompress2(compressor, pixels.data(), w, 0, h, TJPF_BGRA, &data, &size, TJSAMP_444, 96,
                    TJFLAG_ACCURATEDCT))
        fail("JPEG encode failed");
    ofstream file(path + ".part", ios::binary);
    file.write((char *)data, size);
    file.close();
    if (!file)
        fail("Cannot save " + path);
    fs::rename(path + ".part", path);
    tjFree(data);
    tjDestroy(compressor);
}
static void viewer(bool test);
int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc > 1 && string(argv[1]) == "view") {
            viewer(argc > 2);
            return 0;
        }
        if (argc < 7) {
            cerr << "perth WIDTH HEIGHT SAMPLES FIRST LAST DIRECTORY [STEP] [--still | --portrait | --civic] | view [test]\n";
            return 2;
        }
        auto integer = [](const char *s) {
            char *end = nullptr;
            long n = strtol(s, &end, 10);
            if (!*s || *end || n < 0 || n > 1000000)
                fail("Expected a non-negative integer");
            return int(n);
        };
        int w = integer(argv[1]), h = integer(argv[2]), samples = integer(argv[3]);
        int from = integer(argv[4]), to = integer(argv[5]), step = argc > 7 ? integer(argv[7]) : 1;
        string mode = argc > 8 ? argv[8] : "";
        bool study = mode == "--civic";
        bool still = study || mode == "--still";
        bool portrait = mode == "--portrait";
        if (argc > 9 || (!mode.empty() && !still && !portrait))
            fail("Expected --still, --portrait or --civic");
        if (study && to >= int(sizeof(civic) / sizeof(civic[0])))
            fail("Civic Heart views are numbered 0 to 3");
        if (portrait && 5 * w != 4 * h)
            fail("Portrait framing requires a 4:5 output");
        if (w < 1 || h < 1 || samples < 1 || step < 1 || from > to)
            fail("Invalid dimensions, frame bounds or sample count");
        string dir = argv[6];
        fs::create_directories(dir);
        Engine renderer(w, h);
        future<void> writer;
        double gpuTotal = 0, begin = seconds();
        int rendered = 0;
        for (int frame = from; frame <= to; frame += step) {
            @autoreleasepool {
                ostringstream filename;
                filename << dir << "/" << setw(4) << setfill('0') << frame << ".jpg";
                if (fs::exists(filename.str()))
                    continue;
                Cmd cmd = [renderer.queue commandBuffer];
                for (int s = 0; s < samples; ++s) {
                    float u = (s + .5f) / samples - .5f;
                    float t = (frame + (still ? 0.f : u * .43f)) / 24.f;
                    bool reveal = frame >= 960;
                    float simTime = reveal ? holdTime : std::clamp(t, 0.f, 40.f);
                    float jx = samples == 1 ? 0.f : u;
                    // Interleave a radical inverse with shutter time to decorrelate edge sampling.
                    unsigned int bits = static_cast<unsigned int>(s);
                    float jy = 0.f;
                    for (float weight = .5f; bits; weight *= .5f, bits >>= 1)
                        jy += (bits & 1) * weight;
                    jy += .5f / samples - .5f;
                    auto camera = reveal ? revealAt(t) : pathAt(simTime);
                    if (portrait)
                        framePortrait(camera, simTime, reveal ? t : 0.f);
                    float night = reveal ? smooth((t - 46.5f) / 7.f) : 0.f;
                    if (study) {
                        camera = civic[frame].camera;
                        night = civic[frame].night;
                    }
                    renderer.sample(cmd, camera, simTime, night, jx, jy, s);
                }
                renderer.develop(cmd, renderer.out);
                [cmd commit];
                [cmd waitUntilCompleted];
                check(cmd.error);
                gpuTotal += cmd.GPUEndTime - cmd.GPUStartTime;
                vector<unsigned char> pixels(size_t(w) * h * 4);
                [renderer.out getBytes:pixels.data()
                           bytesPerRow:w * 4
                            fromRegion:MTLRegionMake2D(0, 0, w, h)
                           mipmapLevel:0];
                if (writer.valid())
                    writer.get();
                writer = async(launch::async, saveJpeg, filename.str(), w, h, std::move(pixels));
                ++rendered;
                if (rendered < 5 || rendered % 10 == 0 || frame == to)
                    cout << frame << " | " << (seconds() - begin) / rendered << " s/frame, GPU "
                         << gpuTotal / rendered << " s/frame, elapsed " << seconds() << " s" << endl;
            }
        }
        if (writer.valid())
            writer.get();
        cout << "Complete " << rendered << " frames in " << seconds() << " s. GPU " << gpuTotal << " s."
             << endl;
        return 0;
    }
}
#include "viewer.hpp"
