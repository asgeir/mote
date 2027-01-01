// The renderer (design 0019, D3, D10), on a GPU device with no window: Metal on macOS,
// Vulkan on Linux, which in CI is Mesa's lavapipe, on the CPU. It reaches past the public
// API, into the engine's renderer, so it is a test program of its own.

#include "render/renderer.h"

#include <mote/camera.h>
#include <mote/world.h>

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using mote::Camera;
using mote::Image;
using mote::Readback;
using mote::View;
using mote::World;
using mote::WorldRenderer;

namespace {

/// A GPU device with no window, and a texture to draw into.
class Gpu
{
public:
    Gpu()
    {
        // SDL's video subsystem must be up for a GPU device. On Linux there may be no
        // display, as in CI: SDL's offscreen driver serves Vulkan without one. SDL's Metal
        // backend wants macOS's own driver, which needs no window.
#ifdef __linux__
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
#endif
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO))
            throw std::runtime_error(std::string("SDL_InitSubSystem: ") + SDL_GetError());
        device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_MSL, true,
                                     nullptr);
        if (device == nullptr)
            throw std::runtime_error(std::string("SDL_CreateGPUDevice: ") + SDL_GetError());
    }
    ~Gpu()
    {
        if (target != nullptr)
            SDL_ReleaseGPUTexture(device, target);
        SDL_DestroyGPUDevice(device);
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
    }
    Gpu(const Gpu &) = delete;
    Gpu &operator=(const Gpu &) = delete;

    /// Draws `world` through `view` into a target `width` × `height`, and reads back the
    /// target and the cell image.
    void draw(WorldRenderer &renderer, const World &world, const View &view, int width, int height,
              Image &frame, Image &cells, Image *light = nullptr)
    {
        if (target != nullptr)
            SDL_ReleaseGPUTexture(device, target);
        SDL_GPUTextureCreateInfo info{ };
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
        info.width = static_cast<Uint32>(width);
        info.height = static_cast<Uint32>(height);
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        target = SDL_CreateGPUTexture(device, &info);
        REQUIRE(target != nullptr);

        SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(device);
        SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(commands);
        renderer.upload(copy, world, view, width, height);
        SDL_EndGPUCopyPass(copy);
        renderer.render(commands, world, view, width, height, 1.0f / 60);
        SDL_GPUColorTargetInfo colour{ };
        colour.texture = target;
        colour.load_op = SDL_GPU_LOADOP_CLEAR;
        colour.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &colour, 1, nullptr);
        renderer.draw(commands, pass, world, view, 1);
        SDL_EndGPURenderPass(pass);

        Readback frame_back(device);
        frame_back.ask();
        renderer.cells().ask();
        if (light != nullptr)
            renderer.light().ask();
        copy = SDL_BeginGPUCopyPass(commands);
        SDL_GPUTextureRegion region{ };
        region.texture = target;
        region.w = info.width;
        region.h = info.height;
        region.d = 1;
        frame_back.download(copy, region, info.format);
        renderer.capture(copy);
        SDL_EndGPUCopyPass(copy);
        SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
        REQUIRE(fence != nullptr);
        REQUIRE(SDL_WaitForGPUFences(device, true, &fence, 1));
        SDL_ReleaseGPUFence(device, fence);
        frame_back.done();
        renderer.cells().done();
        renderer.light().done();
        REQUIRE(frame_back.take(frame));
        REQUIRE(renderer.cells().take(cells));
        if (light != nullptr)
            REQUIRE(renderer.light().take(*light));
    }

    SDL_GPUDevice *device = nullptr;
    SDL_GPUTexture *target = nullptr;
};

std::uint32_t pixel(const Image &image, int x, int y)
{
    std::uint32_t p = 0;
    std::memcpy(&p, &image.rgba[static_cast<std::size_t>((y * image.width + x) * 4)], 4);
    return p | 0xff000000U; // the composite's alpha is 1; the cells' too
}

/// Khronos PBR Neutral as the last pass applies it, without its toe (design 0026, D4).
std::array<float, 3> neutral(std::array<float, 3> c)
{
    constexpr float start = 0.76f;
    constexpr float desaturation = 0.15f;
    const float peak = std::max({ c[0], c[1], c[2] });
    if (peak < start)
        return c;
    constexpr float d = 1 - start;
    const float top = 1 - d * d / (peak + d - start);
    const float g = 1 - 1 / (desaturation * (peak - top) + 1);
    for (float &v : c)
        v = v * top / peak * (1 - g) + top * g;
    return c;
}

/// A cell's colour as the last pass shows it, lit at 1: toned.
std::uint32_t toned(std::uint32_t rgba)
{
    std::array<float, 3> c{ };
    for (std::size_t i = 0; i < 3; ++i)
        c.at(i) = static_cast<float>(rgba >> (8 * i) & 0xffU) / 255;
    c = neutral(c);
    std::uint32_t out = 0xff000000U;
    for (std::size_t i = 0; i < 3; ++i)
        out |= static_cast<std::uint32_t>(std::lround(c.at(i) * 255)) << (8 * i);
    return out;
}

/// Whether two colours are within `by` in each channel.
bool near(std::uint32_t a, std::uint32_t b, int by = 1)
{
    for (unsigned i = 0; i < 3; ++i) {
        const int ca = static_cast<int>(a >> (8 * i) & 0xffU);
        const int cb = static_cast<int>(b >> (8 * i) & 0xffU);
        if (std::abs(ca - cb) > by)
            return false;
    }
    return true;
}

/// A world of one chunk, 64 × 64 cells: stone below row 40, sand on it, water beside.
/// The standard materials and "rock", a stone with no relief or rims (design 0023), and
/// "clear", water with no covering (design 0031), so that what the composite draws is the
/// cell image's colour, unshaded.
const mote::Materials &flat_materials()
{
    static const mote::Materials materials = [] {
        mote::Materials m = mote::standard_materials();
        m.add({ .name = "rock",
                .state = mote::State::solid,
                .density = 2.5f,
                .colours = { mote::rgb(110, 110, 116), mote::rgb(100, 100, 106) } });
        m.add({ .name = "clear",
                .state = mote::State::liquid,
                .colours = { mote::rgb(46, 104, 196), mote::rgb(52, 112, 204) },
                .spread = 5 });
        // A lamp: a solid that glows, for the glow's tests (design 0026, D2).
        m.add({ .name = "lamp",
                .state = mote::State::solid,
                .density = 2.5f,
                .colours = { mote::rgb(255, 230, 160) },
                .glow = { 4, 3, 1 } });
        // A flame that stays put, for the flame's tests (design 0027): pale and bright
        // young, dark red old, over 200 ticks.
        m.add({ .name = "torch",
                .state = mote::State::solid,
                .density = 2.5f,
                .lifetime = 200,
                .flame = mote::Flame{ .colours = { { 3, 2.4f, 1.2f }, { 0.8f, 0.15f, 0.04f } } } });
        return m;
    }();
    return materials;
}

World scene()
{
    World world(flat_materials(), 1, 1, 7);
    const auto id = [&world](const char *name) { return world.materials().id(name); };
    world.fill_rect(0, 40, 63, 63, id("rock"));
    world.fill_rect(10, 30, 30, 39, id("sand"));
    world.fill_rect(40, 30, 60, 39, id("clear"));
    return world;
}

std::vector<std::uint32_t> colours(const World &world)
{
    std::vector<std::uint32_t> rgba(static_cast<std::size_t>(world.width() * world.height()));
    world.colour(rgba);
    return rgba;
}

} // namespace

TEST_CASE("the cell image holds the visible cells' colours exactly", "[renderer]")
{
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    const World world = scene();
    const auto expected = colours(world);
    Camera camera;
    camera.set_scale(4);
    camera.follow({ mote::BodyId::none, { 32, 32 } });
    camera.snap();
    const View view = camera.update(0, world, 128, 96); // 32 × 24 cells, from (16, 20)
    Image frame;
    Image cells;
    gpu.draw(renderer, world, view, 128, 96, frame, cells);
    // The view's cells and three more all round, the reach of a cloud's blur (design
    // 0036, D1): 38 × 30, from (13, 17).
    REQUIRE(cells.width == 38);
    REQUIRE(cells.height == 30);
    for (int y = 0; y < cells.height; ++y) {
        for (int x = 0; x < cells.width; ++x) {
            INFO("cell " << 13 + x << ", " << 17 + y);
            REQUIRE(pixel(cells, x, y)
                    == expected[static_cast<std::size_t>((17 + y) * 64 + 13 + x)]);
        }
    }
}

TEST_CASE("the composite draws each cell at the view's scale, crisp at its middle, toned",
          "[renderer]")
{
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    const World world = scene();
    const auto expected = colours(world);
    for (const float scale : { 4.0f, 2.5f }) {
        Camera camera;
        camera.whole = false;
        camera.set_scale(scale);
        // A centre off the cells' grid, by a fraction, as a smooth pan leaves it.
        camera.follow({ mote::BodyId::none, { 32.3f, 31.6f } });
        camera.snap();
        const View view = camera.update(0, world, 160, 120);
        Image frame;
        Image cells;
        gpu.draw(renderer, world, view, 160, 120, frame, cells);
        int checked = 0;
        for (int py = 0; py < frame.height; ++py) {
            for (int px = 0; px < frame.width; ++px) {
                // Away from the cells' edges, sharp bilinear gives the cell's own colour.
                const mote::Vec cell = view.cell_at(static_cast<float>(px) + 0.5f,
                                                    static_cast<float>(py) + 0.5f, 160, 120);
                const float fx = cell.x - std::floor(cell.x);
                const float fy = cell.y - std::floor(cell.y);
                const float flat = 0.5f - 0.5f / scale - 0.02f;
                if (std::fabs(fx - 0.5f) > flat || std::fabs(fy - 0.5f) > flat)
                    continue;
                const int cx = static_cast<int>(std::floor(cell.x));
                const int cy = static_cast<int>(std::floor(cell.y));
                INFO("scale " << scale << ", pixel " << px << ", " << py);
                REQUIRE(near(pixel(frame, px, py),
                             toned(expected[static_cast<std::size_t>(cy * 64 + cx)])));
                ++checked;
            }
        }
        // At 2.5 pixels a cell, about a pixel of each cell sits wholly inside it.
        CHECK(checked > frame.width * frame.height / 8);
    }
}

TEST_CASE("the composite draws bars beyond the world, and the overlay over all", "[renderer]")
{
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    const World world = scene();
    Camera camera;
    camera.set_scale(1); // 64 cells in 128 pixels: centred, with bars of 32 each side
    camera.flash({ 1, 0, 0, 0.5f }, 10);
    const View view = camera.update(0, world, 128, 64);
    Image frame;
    Image cells;
    gpu.draw(renderer, world, view, 128, 64, frame, cells);
    // Beyond the world: the clear colour (0.04, 0.04, 0.05), half way to red.
    const std::uint32_t bar = pixel(frame, 5, 32);
    CHECK((bar & 0xff) >= 0x84);
    CHECK((bar & 0xff) <= 0x8a);
    CHECK(((bar >> 8) & 0xff) <= 6);
    // In the world, a stone cell, half way to red too.
    const std::uint32_t stone = pixel(frame, 64, 60);
    CHECK((stone & 0xff) > ((stone >> 8) & 0xff) + 40);
}

TEST_CASE("the composite lights seen cells, dims remembered ones, and hides the rest",
          "[renderer][light]")
{
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    World world = scene();
    world.set_ambient({ 0.5f, 0.5f, 0.5f });
    // A viewpoint on the left half sees it; then, moved right, the left is remembered.
    world.sight().viewpoints.push_back({ .x = 16, .y = 36, .radius = 10, .through_walls = true });
    world.step();
    world.sight().viewpoints[0].x = 44;
    world.step();
    const auto unlit = colours(world);
    Camera camera;
    camera.set_scale(1);
    const View view = camera.update(0, world, 64, 64);
    Image frame;
    Image cells;
    Image light;
    gpu.draw(renderer, world, view, 64, 64, frame, cells, &light);
    const auto channel = [](std::uint32_t p, int c) {
        return static_cast<int>(p >> (8U * static_cast<unsigned>(c)) & 0xffU);
    };
    // Seen: the water at (44, 36), at half light.
    const std::uint32_t seen = pixel(frame, 44, 36);
    const std::uint32_t seen_was = unlit[36 * 64 + 44];
    for (int c = 0; c < 3; ++c) {
        INFO("channel " << c);
        CHECK(std::abs(channel(seen, c) - (channel(seen_was, c) + 1) / 2) <= 2);
    }
    // Remembered: sand at (16, 36), dimmer than the cell, and greyer.
    const std::uint32_t remembered = pixel(frame, 16, 36);
    const std::uint32_t remembered_was = unlit[36 * 64 + 16];
    CHECK(channel(remembered, 0) < channel(remembered_was, 0) / 2);
    CHECK(channel(remembered, 0) > 0);
    CHECK(channel(remembered, 0) - channel(remembered, 2)
          < channel(remembered_was, 0) - channel(remembered_was, 2));
    // Unknown: black.
    CHECK((pixel(frame, 30, 5) & 0xffffff) == 0);
    // The light image, as Sonde shows it: half grey where seen, white where remembered (it
    // is drawn as it was), black where unknown.
    REQUIRE(light.width == cells.width);
    CHECK(std::abs(channel(pixel(light, 44, 36), 0) - 128) <= 1);
    CHECK(channel(pixel(light, 16, 36), 0) == 255);
    CHECK((pixel(light, 30, 5) & 0xffffff) == 0);
}

TEST_CASE("the last pass tones bright light down, towards white, and haze glows in it",
          "[renderer][light]")
{
    // Design 0026, D4, and design 0021, D4, with the sight off: every cell seen.
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    World world = scene();
    world.set_ambient({ 3, 3, 3 });
    world.step();
    const auto unlit = colours(world);
    Camera camera;
    camera.set_scale(1);
    const View view = camera.update(0, world, 64, 64);
    Image frame;
    Image cells;
    gpu.draw(renderer, world, view, 64, 64, frame, cells);
    const auto channel = [](std::uint32_t p, int c) {
        return static_cast<int>(p >> (8U * static_cast<unsigned>(c)) & 0xffU);
    };
    // Sand at three times its colour: bright, not yet white, its channels in the same order,
    // and paler, on its way to white.
    const std::uint32_t sand = pixel(frame, 20, 35);
    const std::uint32_t sand_was = unlit[35 * 64 + 20];
    CHECK(channel(sand, 0) > channel(sand_was, 0));
    CHECK(channel(sand, 2) < 250);
    CHECK(channel(sand, 0) >= channel(sand, 1));
    CHECK(channel(sand, 1) >= channel(sand, 2));
    const float was =
            static_cast<float>(channel(sand_was, 2)) / static_cast<float>(channel(sand_was, 0));
    const float now = static_cast<float>(channel(sand, 2)) / static_cast<float>(channel(sand, 0));
    CHECK(now > was);
    // Far above 1, a hundred times: near white.
    world.set_ambient({ 100, 100, 100 });
    world.step();
    gpu.draw(renderer, world, view, 64, 64, frame, cells);
    for (int c = 0; c < 3; ++c)
        CHECK(channel(pixel(frame, 20, 35), c) >= 240);
    world.set_ambient({ 3, 3, 3 });
    world.step();
    // Air by a light, in the dark: its colour lit, and its haze (0.08) glowing with the
    // light above the ambient.
    world.set_ambient({ 0, 0, 0 });
    world.add_light({ .x = 32.5f, .y = 15.5f, .colour = { 1, 1, 1 }, .radius = 20 });
    world.step();
    gpu.draw(renderer, world, view, 64, 64, frame, cells);
    const float l = world.light_at(36, 15).colour.r;
    REQUIRE(l > 0.5f);
    const std::uint32_t air = pixel(frame, 36, 15);
    const std::uint32_t air_was = colours(world)[15 * 64 + 36];
    const float expected = static_cast<float>(channel(air_was, 0)) * l + 0.08f * l * 255;
    CHECK(std::abs(static_cast<float>(channel(air, 0)) - expected) <= 3);
}

namespace {

/// The world with a lamp at (32, 15), in the air, its light worked out.
World lamp_scene()
{
    World world = scene();
    world.fill_rect(32, 15, 32, 15, world.materials().id("lamp"));
    world.set_ambient({ 0.5f, 0.5f, 0.5f });
    world.step();
    return world;
}

/// The red channel at (x, y), in pixels.
int red_at(const Image &image, int x, int y)
{
    return static_cast<int>(pixel(image, x, y) & 0xffU);
}

} // namespace

TEST_CASE("what gives off light glows round it, less further out, and only where it is seen",
          "[renderer][glow]")
{
    // Design 0026, D2 and D3: the same frame with the glow on and off.
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    World world = lamp_scene();
    const auto frames = [&](Image &on, Image &off) {
        Image cells;
        for (const float glow : { 1.0f, 0.0f }) {
            Camera camera;
            camera.set_scale(4); // the whole world, 256 × 256 pixels
            mote::Look look;
            look.glow = glow;
            camera.look(look, 0);
            const View view = camera.update(0, world, 256, 256);
            gpu.draw(renderer, world, view, 256, 256, glow > 0 ? on : off, cells);
        }
    };
    Image on;
    Image off;
    frames(on, off);
    // The lamp's cell is at pixels 128 to 131 across, 60 to 63 down.
    const int near = red_at(on, 129, 62 - 8) - red_at(off, 129, 62 - 8); // 2 cells above
    const int further = red_at(on, 129, 62 - 32) - red_at(off, 129, 62 - 32); // 8 cells
    const int far = red_at(on, 10, 250) - red_at(off, 10, 250); // across the world
    CHECK(near > 20);
    CHECK(further > 0);
    CHECK(further < near);
    CHECK(far <= 1);
    // Unseen, and the field of view not reaching it: no glow.
    world.sight().viewpoints.push_back({ .x = 10, .y = 50, .radius = 5, .through_walls = true });
    world.step();
    REQUIRE_FALSE(world.sight().seen(32, 15));
    frames(on, off);
    CHECK(red_at(on, 129, 62 - 8) == red_at(off, 129, 62 - 8));
}

TEST_CASE("the look's vignette darkens the corners, and leaves the middle", "[renderer][look]")
{
    // Design 0026, D6.
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    World world = scene();
    world.set_ambient({ 1, 1, 1 });
    world.step();
    Camera camera;
    camera.set_scale(1);
    Image plain;
    Image cells;
    gpu.draw(renderer, world, camera.update(0, world, 64, 64), 64, 64, plain, cells);
    mote::Look look;
    look.vignette = { .strength = 1, .from = 0.5f, .softness = 0.2f };
    camera.look(look, 0);
    Image framed;
    gpu.draw(renderer, world, camera.update(0, world, 64, 64), 64, 64, framed, cells);
    CHECK((pixel(framed, 0, 63) & 0xffffffU) == 0);
    CHECK(pixel(framed, 32, 32) == pixel(plain, 32, 32));
    CHECK(pixel(plain, 0, 63) != pixel(framed, 0, 63));
}

TEST_CASE("the composite softens the edge of what is seen", "[renderer][light]")
{
    // Design 0021, D8: a viewpoint sees a disc of the stone; beyond it is unknown.
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    World world = scene();
    world.set_ambient({ 0.5f, 0.5f, 0.5f });
    world.sight().viewpoints.push_back({ .x = 32, .y = 50, .radius = 8, .through_walls = true });
    world.step();
    REQUIRE(world.sight().seen(40, 50));
    REQUIRE_FALSE(world.sight().seen(41, 50));
    const auto unlit = colours(world);
    Camera camera;
    camera.set_scale(1);
    const View view = camera.update(0, world, 64, 64);
    Image frame;
    Image cells;
    gpu.draw(renderer, world, view, 64, 64, frame, cells);
    const auto red = [](std::uint32_t p) { return static_cast<int>(p & 0xffU); };
    // Inside: lit, at half light. At the edge: darker, as it fades into the unknown.
    const int inside = red(pixel(frame, 32, 50));
    CHECK(std::abs(inside - (red(unlit[50 * 64 + 32]) + 1) / 2) <= 2);
    const int edge = red(pixel(frame, 40, 50));
    CHECK(edge > 0);
    CHECK(static_cast<float>(edge) < 0.85f * static_cast<float>(red(unlit[50 * 64 + 40])) / 2);
}

namespace {

/// A dark world, its rock and nothing else lit: what the flames add stands out.
World dark_scene()
{
    World world = scene();
    world.set_ambient({ 0, 0, 0 });
    return world;
}

/// The whole world at `scale` pixels a cell, `frames` frames of 1/60 s.
Image whole(Gpu &gpu, WorldRenderer &renderer, const World &world, float scale, int frames = 1)
{
    Camera camera;
    camera.set_scale(scale);
    const int size = static_cast<int>(64 * scale);
    const View view = camera.update(0, world, size, size);
    Image frame;
    Image cells;
    for (int i = 0; i < frames; ++i)
        gpu.draw(renderer, world, view, size, size, frame, cells);
    return frame;
}

} // namespace

TEST_CASE("a flame's cells, two apart, draw as one body at any zoom", "[renderer][flame]")
{
    // Design 0027, D1 and D3: a column of flame cells with a cell of air between each.
    World world = dark_scene();
    for (int y = 10; y <= 30; y += 2)
        world.fill_rect(32, y, 32, y, world.materials().id("torch"));
    world.step();
    for (const float scale : { 4.0f, 16.0f }) {
        Gpu gpu;
        WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
        const Image frame = whole(gpu, renderer, world, scale);
        const auto at = [&](float x, float y) {
            return red_at(frame, static_cast<int>(x * scale), static_cast<int>(y * scale));
        };
        INFO("scale " << scale);
        // The middle of each cell of air between two flames is lit by them: no dark gap.
        for (int y = 13; y <= 27; y += 2)
            CHECK(at(32.5f, static_cast<float>(y) + 0.5f) > 40);
        // The flame's own cells are brighter than the gaps; far off is dark.
        CHECK(at(32.5f, 20.5f) > at(32.5f, 21.5f));
        // Far off, only the glow's faint haze (design 0026, D3).
        CHECK(at(10.5f, 20.5f) < 10);
    }
}

TEST_CASE("a young flame is paler and brighter than an old one", "[renderer][flame]")
{
    // Design 0027, D2: two flame cells, one 150 ticks older than the other.
    World world = dark_scene();
    world.fill_rect(20, 20, 20, 20, world.materials().id("torch"));
    for (int i = 0; i < 150; ++i)
        world.step();
    world.fill_rect(44, 20, 44, 20, world.materials().id("torch"));
    world.step();
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    const Image frame = whole(gpu, renderer, world, 8);
    const std::uint32_t old_one = pixel(frame, 20 * 8 + 4, 20 * 8 + 4);
    const std::uint32_t young = pixel(frame, 44 * 8 + 4, 20 * 8 + 4);
    const auto channel = [](std::uint32_t p, unsigned i) {
        return static_cast<float>(p >> (8 * i) & 0xffU);
    };
    CHECK(channel(young, 0) > channel(old_one, 0));
    CHECK(channel(young, 1) / channel(young, 0) > channel(old_one, 1) / channel(old_one, 0) + 0.2f);
}

TEST_CASE("a flame draws only where it is seen, and fades after it goes", "[renderer][flame]")
{
    // Design 0027, D1: the kept image fades, half of what was there in 50 ms.
    World world = dark_scene();
    world.fill_rect(32, 20, 33, 21, world.materials().id("torch"));
    world.step();
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    const auto red = [](const Image &frame) { return red_at(frame, 33 * 4, 21 * 4); };
    CHECK(red(whole(gpu, renderer, world, 4, 10)) > 100);
    // Gone: it lingers a frame, and is black within 40: a flame that stayed put adds up
    // to about 4.8 times its colour (1 / (1 - 0.79), at 60 frames a second).
    world.fill_rect(32, 20, 33, 21, mote::MaterialId{ 0 });
    world.step();
    CHECK(red(whole(gpu, renderer, world, 4)) > 20);
    CHECK(red(whole(gpu, renderer, world, 4, 39)) <= 1);
    // Back, and not seen: nothing.
    world.fill_rect(32, 20, 33, 21, world.materials().id("torch"));
    world.sight().viewpoints.push_back({ .x = 10, .y = 50, .radius = 5, .through_walls = true });
    world.step();
    REQUIRE_FALSE(world.sight().seen(32, 20));
    CHECK(red(whole(gpu, renderer, world, 4, 10)) <= 1);
}

TEST_CASE("a body in water is drawn in it, its cells under the water's colour, and one out "
          "of it isn't",
          "[renderer][medium]")
{
    // Design 0031, D1 to D3: a pool of water between the world's edges, a box of rock in
    // it and one on the floor beyond, all lit at 1.
    World world(flat_materials(), 1, 1, 7);
    const auto id = [&world](const char *name) { return world.materials().id(name); };
    world.fill_rect(0, 50, 63, 63, id("rock"));
    world.fill_rect(0, 10, 40, 49, id("rock"));
    world.fill_rect(41, 10, 63, 49, id("water"));
    world.spawn_box(48, 30, 8, 8, id("rock"));
    world.fill_rect(0, 0, 40, 9, id("air"));
    world.spawn_box(10, 2, 6, 6, id("rock"));
    world.step();
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    const Image frame = whole(gpu, renderer, world, 4);
    std::vector<std::uint32_t> rgba(static_cast<std::size_t>(64 * 64));
    world.colour(rgba);
    const auto cell = [&](int x, int y) { return rgba[static_cast<std::size_t>(y * 64 + x)]; };
    const auto at = [&](int x, int y) { return pixel(frame, x * 4 + 2, y * 4 + 2); };
    // The water's mean colour (design 0031, D6), and a colour covered by it by 0.45.
    const std::array<float, 3> mean{ (46 + 52 + 42) / 3.0f, (104 + 112 + 98) / 3.0f,
                                     (196 + 204 + 188) / 3.0f };
    const auto under = [&](std::uint32_t c) {
        std::uint32_t out = 0xff000000U;
        for (unsigned i = 0; i < 3; ++i) {
            const auto own = static_cast<float>(c >> (8 * i) & 0xffU);
            const float mixed = own * 0.55f + mean.at(i) * 0.45f;
            out |= static_cast<std::uint32_t>(std::lround(mixed)) << (8 * i);
        }
        return out;
    };
    // Find the box in the water: the first rock cell along row 34 past the terrain.
    int box = -1;
    for (int x = 42; x < 64 && box < 0; ++x) {
        if (world.material_at(x, 34) == id("rock"))
            box = x;
    }
    REQUIRE(box > 0);
    CHECK(near(at(box + 3, 34), toned(under(cell(box + 3, 34))), 2));
    CHECK_FALSE(near(at(box + 3, 34), toned(cell(box + 3, 34)), 4));
    // The water itself, deep in it, is covered by its own colour.
    CHECK(near(at(60, 45), toned(under(cell(60, 45))), 2));
    // The terrain beside and under it, and the box in the air, are not.
    CHECK(near(at(30, 30), toned(cell(30, 30)), 1));
    CHECK(near(at(52, 58), toned(cell(52, 58)), 1));
    int dry = -1;
    for (int y = 0; y < 10 && dry < 0; ++y) {
        if (world.material_at(12, y) == id("rock"))
            dry = y;
    }
    REQUIRE(dry >= 0);
    CHECK(near(at(12, dry + 2), toned(cell(12, dry + 2)), 1));
}

TEST_CASE("a gas is drawn as a cloud where it is dense, not where it is a lone cell, and "
          "not over the terrain",
          "[renderer][cloud]")
{
    // Design 0036: a block of steam against a column of rock, and a lone cell of steam, in
    // air lit at 1. The steam's cells are drawn as air, and the cloud over them.
    World world(flat_materials(), 1, 1, 7);
    const auto id = [&world](const char *name) { return world.materials().id(name); };
    world.fill_rect(0, 50, 63, 63, id("rock"));
    world.fill_rect(30, 10, 33, 49, id("rock"));
    world.fill_rect(18, 18, 29, 31, id("steam"));
    world.fill_rect(50, 20, 50, 20, id("steam"));
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    const Image frame = whole(gpu, renderer, world, 4);
    std::vector<std::uint32_t> rgba(static_cast<std::size_t>(64 * 64));
    world.colour(rgba);
    const auto cell = [&](int x, int y) { return rgba[static_cast<std::size_t>(y * 64 + x)]; };
    const auto at = [&](int x, int y) { return pixel(frame, x * 4 + 2, y * 4 + 2); };
    const std::uint32_t air = cell(5, 5);
    // Where the cloud is whole, its colour over air by its covering: both from the world's
    // cloud image, since the cloud churns (design 0037, D6). The mean of the 5 × 5 cells
    // round each cell, then the B-spline's 1/6, 4/6 and 1/6 round the middle of (23, 24).
    std::vector<std::uint32_t> shown_rgba(static_cast<std::size_t>(64 * 64));
    std::vector<std::uint16_t> light(static_cast<std::size_t>(4 * 64 * 64));
    std::vector<std::uint16_t> cloud(static_cast<std::size_t>(4 * 64 * 64));
    world.shown(0, 0, 64, 64, shown_rgba, light, { }, { }, { }, { }, { }, cloud);
    const auto from_half = [](std::uint16_t bits) {
        const unsigned b = bits;
        const auto exponent = static_cast<int>((b >> 10U) & 0x1fU);
        const auto mantissa = static_cast<float>(b & 0x3ffU);
        const float value = exponent == 0 ? std::ldexp(mantissa, -24)
                                          : std::ldexp(1024 + mantissa, exponent - 25);
        return (b & 0x8000U) != 0 ? -value : value;
    };
    const std::array<float, 3> spline{ 1 / 6.0f, 4 / 6.0f, 1 / 6.0f };
    std::array<float, 4> sum{ };
    for (int j = -1; j <= 1; ++j) {
        for (int i = -1; i <= 1; ++i) {
            const float weight = spline.at(static_cast<std::size_t>(i + 1))
                    * spline.at(static_cast<std::size_t>(j + 1)) / 25;
            for (int dy = -2; dy <= 2; ++dy) {
                for (int dx = -2; dx <= 2; ++dx) {
                    const auto k = static_cast<std::size_t>(4 * ((24 + j + dy) * 64 + 23 + i + dx));
                    REQUIRE(from_half(cloud[k + 3]) > 0); // all steam: the cloud is whole
                    for (std::size_t c = 0; c < 4; ++c)
                        sum.at(c) += weight * from_half(cloud[k + c]);
                }
            }
        }
    }
    const float covering = std::min(sum[3], 1.0f);
    CHECK(covering > 0.5f * 0.15f);
    std::uint32_t clouded = 0xff000000U;
    for (unsigned i = 0; i < 3; ++i) {
        const auto own = static_cast<float>(air >> (8 * i) & 0xffU);
        const float mixed = own * (1 - covering) + sum.at(i) / sum[3] * 255 * covering;
        clouded |= static_cast<std::uint32_t>(std::lround(mixed)) << (8 * i);
    }
    CHECK(near(at(23, 24), toned(clouded), 2));
    // The lone cell is drawn as air, with no cloud: a twenty-fifth of the cells round it.
    CHECK(near(at(50, 20), toned(air), 1));
    // The rock beside the block isn't covered (D4), and the air far from it isn't either.
    CHECK(near(at(31, 24), toned(cell(31, 24)), 1));
    CHECK(near(at(5, 5), toned(air), 1));
}

namespace {

/// A backdrop's picture, 4 × 2 pixels, each its own colour, all below the tone curve's
/// knee, written as a PNG into a folder of its own (design 0042, D5).
const std::array<std::uint32_t, 8> &picture()
{
    static const std::array<std::uint32_t, 8> p{
        mote::rgb(180, 20, 20),  mote::rgb(20, 180, 20),  mote::rgb(20, 20, 180),
        mote::rgb(180, 180, 20), mote::rgb(180, 20, 180), mote::rgb(20, 180, 180),
        mote::rgb(90, 90, 90),   mote::rgb(150, 60, 30),
    };
    return p;
}

std::filesystem::path write_picture()
{
    const std::filesystem::path folder = std::filesystem::temp_directory_path() / "mote-backdrops";
    std::filesystem::create_directories(folder);
    SDL_Surface *s = SDL_CreateSurface(4, 2, SDL_PIXELFORMAT_RGBA32);
    REQUIRE(s != nullptr);
    for (int y = 0; y < 2; ++y) {
        std::memcpy(static_cast<std::uint8_t *>(s->pixels)
                            + static_cast<std::ptrdiff_t>(y) * s->pitch,
                    &picture().at(static_cast<std::size_t>(y) * 4), 16);
    }
    REQUIRE(SDL_SavePNG(s, (folder / "test.png").string().c_str()));
    SDL_DestroySurface(s);
    return folder;
}

constexpr int open_air = -1; ///< The backdrop doesn't show there: the air does.
constexpr int edge = -2; ///< Near an edge of its picture's pixels, or of its area: unchecked.

/// Which pixel of the 16 × 8-cell picture() a backdrop shows at `cell`, with the camera at
/// `centre` (design 0042, D6): its index, or open_air, or edge.
int expected(const mote::Backdrop &b, mote::Vec cell, mote::Vec centre, float texel)
{
    const bool inside = !b.area
            || (cell.x >= b.area->x0 && cell.x < b.area->x1 + 1 && cell.y >= b.area->y0
                && cell.y < b.area->y1 + 1);
    const float qx = (cell.x - b.at_x) - (centre.x - b.at_x) * (1 - b.scroll_x);
    const float qy = (cell.y - b.at_y) - (centre.y - b.at_y) * (1 - b.scroll_y);
    const bool past = (!b.repeat_x && (qx < 0 || qx >= 16)) || (!b.repeat_y && (qy < 0 || qy >= 8));
    if (!inside || past)
        return open_air;
    const float ux = (qx - 16 * std::floor(qx / 16)) / texel;
    const float uy = (qy - 8 * std::floor(qy / 8)) / texel;
    const auto near_edge = [](float v) { return std::fabs(v - std::floor(v) - 0.5f) > 0.4f; };
    if (near_edge(ux) || near_edge(uy))
        return edge;
    if (b.area
        && (std::fabs(cell.x - b.area->x0) < 0.5f || std::fabs(cell.x - b.area->x1 - 1) < 0.5f
            || std::fabs(cell.y - b.area->y0) < 0.5f || std::fabs(cell.y - b.area->y1 - 1) < 0.5f))
        return edge;
    return static_cast<int>(std::floor(uy)) * 4 + static_cast<int>(std::floor(ux));
}

} // namespace

TEST_CASE("a backdrop is drawn behind open air, placed by its at, scroll, repeat and area",
          "[renderer][backdrop]")
{
    // Design 0042, D6: p = at + centre × (1 − scroll) + (cell − centre), in pixels of
    // `texel` cells, here looked up as q = (cell − at) − (centre − at) × (1 − scroll).
    Gpu gpu;
    WorldRenderer renderer(gpu.device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    renderer.set_folder(write_picture());
    World world(flat_materials(), 1, 1, 7);
    world.set_ambient({ 1, 1, 1 });
    world.fill_rect(0, 56, 63, 63, world.materials().id("rock"));
    constexpr float texel = 4; // a picture of 16 × 8 cells
    constexpr int w = 160;
    constexpr int h = 120;

    const auto check = [&](const mote::Backdrop &b, mote::Vec centre) {
        Camera camera;
        camera.set_scale(4); // 16 screen pixels a picture pixel
        camera.follow({ mote::BodyId::none, centre });
        camera.snap();
        const View view = camera.update(0, world, w, h);
        Image plain;
        Image cells;
        world.set_backdrops({ });
        gpu.draw(renderer, world, view, w, h, plain, cells);
        world.set_backdrops({ b });
        Image frame;
        gpu.draw(renderer, world, view, w, h, frame, cells);
        int drawn = 0;
        int open = 0;
        for (int py = 0; py < h; ++py) {
            for (int px = 0; px < w; ++px) {
                const mote::Vec cell = view.cell_at(static_cast<float>(px) + 0.5f,
                                                    static_cast<float>(py) + 0.5f, w, h);
                INFO("centre " << centre.x << ", " << centre.y << ", pixel " << px << ", " << py);
                if (cell.y >= 56) { // the rock hides it
                    REQUIRE(pixel(frame, px, py) == pixel(plain, px, py));
                    continue;
                }
                const int i = expected(b, cell, centre, texel);
                if (i == edge)
                    continue;
                if (i == open_air) {
                    REQUIRE(pixel(frame, px, py) == pixel(plain, px, py));
                    ++open;
                    continue;
                }
                REQUIRE(near(pixel(frame, px, py),
                             toned(picture().at(static_cast<std::size_t>(i)))));
                ++drawn;
            }
        }
        return std::pair{ drawn, open };
    };

    SECTION("scroll 1: fixed in the world, repeated along x only")
    {
        const mote::Backdrop b{ .image = "test.png", .at_x = 3, .at_y = 20, .texel = texel };
        for (const mote::Vec centre : { mote::Vec{ 32, 32 }, mote::Vec{ 26, 36 } }) {
            const auto [drawn, open] = check(b, centre);
            CHECK(drawn > 1000);
            CHECK(open > 1000); // above and below it: repeat_y is off
        }
    }
    SECTION("scroll 0: fixed on the screen, repeated both ways")
    {
        const mote::Backdrop b{
            .image = "test.png", .scroll_x = 0, .scroll_y = 0, .texel = texel, .repeat_y = true
        };
        for (const mote::Vec centre : { mote::Vec{ 32, 32 }, mote::Vec{ 26, 36 } }) {
            const auto [drawn, open] = check(b, centre);
            CHECK(drawn > 1000);
            CHECK(open == 0);
        }
    }
    SECTION("an area: only within it")
    {
        const mote::Backdrop b{ .image = "test.png",
                                .scroll_x = 0.5f,
                                .texel = texel,
                                .repeat_y = true,
                                .area = mote::Backdrop::Area{ 20, 10, 39, 29 } };
        for (const mote::Vec centre : { mote::Vec{ 32, 32 }, mote::Vec{ 26, 36 } }) {
            const auto [drawn, open] = check(b, centre);
            CHECK(drawn > 500);
            CHECK(open > 1000);
        }
    }
    SECTION("a picture that doesn't load draws nothing, and says why")
    {
        Camera camera;
        camera.set_scale(4);
        camera.follow({ mote::BodyId::none, { 32, 32 } });
        camera.snap();
        const View view = camera.update(0, world, w, h);
        Image plain;
        Image frame;
        Image cells;
        gpu.draw(renderer, world, view, w, h, plain, cells);
        world.set_backdrops({ { .image = "missing.png" } });
        gpu.draw(renderer, world, view, w, h, frame, cells);
        CHECK(frame.rgba == plain.rgba);
        REQUIRE(renderer.backdrops().size() == 1);
        CHECK(renderer.backdrops()[0].width == 0);
        CHECK_FALSE(renderer.backdrops()[0].error.empty());
    }
}
