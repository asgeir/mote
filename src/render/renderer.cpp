#include "render/renderer.h"

#include "cloud_across_frag.h"
#include "cloud_down_frag.h"
#include "composite_frag.h"
#include "flame_keep_frag.h"
#include "fullscreen_vert.h"
#include "glow_down_frag.h"
#include "glow_up_frag.h"
#include "post_frag.h"

#include <mote/world.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <span>
#include <string_view>
#include <utility>
#include <stdexcept>
#include <string>

namespace mote {

namespace {

[[noreturn]] void fail(const std::string &what)
{
    throw std::runtime_error(what + ": " + SDL_GetError());
}

using Vec4 = std::array<float, 4>;

/// The composite's uniforms, as std140 lays out composite.frag's block.
struct Composite
{
    Vec4 screen;
    Vec4 view;
    Vec4 turn;
    Vec4 image;
    Vec4 outside;
    Vec4 ambient;
    Vec4 memory;
    Vec4 memory_tint;
    /// The backdrops (design 0042): how many, then for each four vec4s: its `at` and
    /// `scroll`; its picture's size in cells and whether it repeats; its area; its tint,
    /// with 1 in w where its picture loaded.
    Vec4 backdrop_count;
    std::array<Vec4, 4 * max_backdrops> backdrop;
};

static_assert(max_backdrops == 4, "composite.frag has four backdrops' samplers");

/// The backdrops' uniforms, far to near, and their pictures, in `pictures`; those whose
/// picture didn't load are left out (design 0042, D5, D6).
void backdrop_uniforms(const std::vector<Backdrop> &backdrops, const BackdropImages &images,
                       Composite &u, std::array<SDL_GPUTexture *, max_backdrops> &pictures)
{
    std::size_t count = 0;
    for (const Backdrop &b : backdrops) {
        if (count == max_backdrops)
            break;
        const BackdropImages::Texture t = images.texture(b.image);
        if (t.texture == nullptr)
            continue;
        pictures.at(count) = t.texture;
        constexpr float huge = 1e30f;
        Vec4 *v = &u.backdrop.at(4 * count);
        v[0] = { b.at_x, b.at_y, b.scroll_x, b.scroll_y };
        v[1] = { static_cast<float>(t.width) * b.texel, static_cast<float>(t.height) * b.texel,
                 b.repeat_x ? 1.0f : 0.0f, b.repeat_y ? 1.0f : 0.0f };
        v[2] = b.area ? Vec4{ b.area->x0, b.area->y0, b.area->x1 + 1, b.area->y1 + 1 }
                      : Vec4{ -huge, -huge, huge, huge };
        v[3] = { b.tint.r, b.tint.g, b.tint.b, b.texel };
        ++count;
    }
    u.backdrop_count = { static_cast<float>(count), 0, 0, 0 };
}

/// The glow's passes' uniforms (glow_down.frag's and glow_up.frag's blocks).
struct Level
{
    Vec4 target;
    Vec4 extra;
};

/// The cloud's blurs' uniforms (cloud_across.frag's and cloud_down.frag's blocks).
struct Blur
{
    Vec4 size;
};

/// The flame image's keeping's uniforms (flame_keep.frag's block).
struct Keep
{
    Vec4 shift;
    Vec4 fade;
};

/// Half of the kept flame image is gone in 50 ms (design 0027, D1): exp(−t / τ) = ½.
constexpr float flame_fade_seconds = 0.072f;
/// The most a kept texel holds, so a still flame doesn't grow without end.
constexpr float flame_most = 64;

/// The last pass's uniforms (post.frag's block).
struct Post
{
    Vec4 screen;
    Vec4 grade;
    Vec4 tint;
    Vec4 vignette;
    Vec4 vignette_colour;
    Vec4 overlay;
};

/// The colour beyond the world's edges: the window's clear colour.
constexpr Vec4 outside{ 0.04f, 0.04f, 0.05f, 1.0f };

/// Textures grow in steps of this many texels, so a view that changes size by a cell
/// doesn't make a new one each frame.
constexpr int texture_step = 64;

/// The scene and the glow, in half floats (design 0026, D1).
constexpr SDL_GPUTextureFormat hdr = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;

/// The glow's levels: at most this many, none smaller than `smallest` pixels across.
constexpr int most_levels = 10;
constexpr int smallest = 2;
/// Each level's weight, from the first that adds, a halo about 2 cells wide, outwards
/// (design 0026, D3).
constexpr std::array<float, 6> weights{ 1.0f, 0.8f, 0.6f, 0.4f, 0.3f, 0.2f };

SDL_GPUGraphicsPipeline *pipeline(SDL_GPUDevice *device, std::span<const unsigned char> spirv,
                                  std::string_view msl, std::uint32_t samplers,
                                  std::span<const SDL_GPUTextureFormat> formats)
{
    SDL_GPUShader *vertex =
            make_shader(device, SDL_GPU_SHADERSTAGE_VERTEX, shaders::fullscreen_vert_spv,
                        shaders::fullscreen_vert_msl, 0, 0);
    SDL_GPUShader *fragment = nullptr;
    try {
        fragment = make_shader(device, SDL_GPU_SHADERSTAGE_FRAGMENT, spirv, msl, samplers, 1);
    } catch (...) {
        SDL_ReleaseGPUShader(device, vertex);
        throw;
    }
    std::array<SDL_GPUColorTargetDescription, 2> targets{ };
    for (std::size_t i = 0; i < formats.size(); ++i)
        targets.at(i).format = formats[i];
    SDL_GPUGraphicsPipelineCreateInfo info{ };
    info.vertex_shader = vertex;
    info.fragment_shader = fragment;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.target_info.color_target_descriptions = targets.data();
    info.target_info.num_color_targets = static_cast<Uint32>(formats.size());
    SDL_GPUGraphicsPipeline *made = SDL_CreateGPUGraphicsPipeline(device, &info);
    SDL_ReleaseGPUShader(device, vertex);
    SDL_ReleaseGPUShader(device, fragment);
    if (made == nullptr)
        fail("SDL_CreateGPUGraphicsPipeline");
    return made;
}

SDL_GPUTexture *texture(SDL_GPUDevice *device, SDL_GPUTextureFormat format,
                        SDL_GPUTextureUsageFlags usage, int width, int height)
{
    SDL_GPUTextureCreateInfo info{ };
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = format;
    info.usage = usage;
    info.width = static_cast<Uint32>(width);
    info.height = static_cast<Uint32>(height);
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    SDL_GPUTexture *made = SDL_CreateGPUTexture(device, &info);
    if (made == nullptr)
        fail("SDL_CreateGPUTexture");
    return made;
}

/// A level's size: the window's, halved `level` times, at least a pixel.
int halved(int size, int level) noexcept
{
    return std::max(1,
                    static_cast<int>(static_cast<unsigned>(size) >> static_cast<unsigned>(level)));
}

void release(SDL_GPUDevice *device, SDL_GPUTexture *&t) noexcept
{
    if (t != nullptr)
        SDL_ReleaseGPUTexture(device, t);
    t = nullptr;
}

/// A render pass that draws one fullscreen triangle into `targets`.
void fullscreen(SDL_GPUCommandBuffer *commands, std::span<SDL_GPUTexture *const> targets,
                SDL_GPUGraphicsPipeline *pipe, std::span<const SDL_GPUTextureSamplerBinding> from,
                const void *uniforms, std::uint32_t bytes)
{
    std::array<SDL_GPUColorTargetInfo, 2> colours{ };
    for (std::size_t i = 0; i < targets.size(); ++i) {
        colours.at(i).texture = targets[i];
        colours.at(i).load_op = SDL_GPU_LOADOP_DONT_CARE;
        colours.at(i).store_op = SDL_GPU_STOREOP_STORE;
    }
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, colours.data(),
                                                     static_cast<Uint32>(targets.size()), nullptr);
    SDL_BindGPUGraphicsPipeline(pass, pipe);
    SDL_BindGPUFragmentSamplers(pass, 0, from.data(), static_cast<Uint32>(from.size()));
    SDL_PushGPUFragmentUniformData(commands, 0, uniforms, bytes);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

void fullscreen(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *target,
                SDL_GPUGraphicsPipeline *pipe, std::span<const SDL_GPUTextureSamplerBinding> from,
                const void *uniforms, std::uint32_t bytes)
{
    fullscreen(commands, std::span(&target, 1), pipe, from, uniforms, bytes);
}

} // namespace

WorldRenderer::WorldRenderer(SDL_GPUDevice *device, SDL_GPUTextureFormat format)
    : m_device(device),
      m_cells_readback(std::make_unique<Readback>(device)),
      m_light_readback(std::make_unique<Readback>(device)),
      m_scene_readback(std::make_unique<Readback>(device)),
      m_glow_readback(std::make_unique<Readback>(device)),
      m_flames_readback(std::make_unique<Readback>(device)),
      m_medium_readback(std::make_unique<Readback>(device)),
      m_cloud_readback(std::make_unique<Readback>(device)),
      m_backdrops(device),
      m_minimap(device, format)
{
    const std::array<SDL_GPUTextureFormat, 2> two{ hdr, hdr };
    m_composite = pipeline(device, shaders::composite_frag_spv, shaders::composite_frag_msl,
                           9 + max_backdrops, two);
    m_down_pipeline = pipeline(device, shaders::glow_down_frag_spv, shaders::glow_down_frag_msl, 1,
                               std::span(two).first(1));
    m_up_pipeline = pipeline(device, shaders::glow_up_frag_spv, shaders::glow_up_frag_msl, 2,
                             std::span(two).first(1));
    m_post = pipeline(device, shaders::post_frag_spv, shaders::post_frag_msl, 2,
                      std::span(&format, 1));
    m_keep = pipeline(device, shaders::flame_keep_frag_spv, shaders::flame_keep_frag_msl, 2,
                      std::span(two).first(1));
    m_cloud_across = pipeline(device, shaders::cloud_across_frag_spv,
                              shaders::cloud_across_frag_msl, 1, two);
    m_cloud_down =
            pipeline(device, shaders::cloud_down_frag_spv, shaders::cloud_down_frag_msl, 2, two);

    SDL_GPUSamplerCreateInfo sampler{ };
    sampler.min_filter = SDL_GPU_FILTER_LINEAR; // sharp bilinear's blend, at the edges
    sampler.mag_filter = SDL_GPU_FILTER_LINEAR;
    sampler.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    sampler.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampler.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampler.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    m_sampler = SDL_CreateGPUSampler(device, &sampler);
    if (m_sampler == nullptr)
        fail("SDL_CreateGPUSampler");
    sampler.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    sampler.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    m_repeat = SDL_CreateGPUSampler(device, &sampler);
    if (m_repeat == nullptr)
        fail("SDL_CreateGPUSampler");
    m_black = texture(device, hdr, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
                      1, 1);
    grow(texture_step, texture_step);
}

WorldRenderer::~WorldRenderer()
{
    m_cells_readback.reset();
    m_light_readback.reset();
    m_scene_readback.reset();
    m_glow_readback.reset();
    m_flames_readback.reset();
    m_medium_readback.reset();
    m_cloud_readback.reset();
    for (SDL_GPUTransferBuffer *b : { m_upload, m_light_upload, m_glow_upload, m_offsets_upload,
                                      m_flame_upload, m_medium_upload, m_cloud_upload }) {
        if (b != nullptr)
            SDL_ReleaseGPUTransferBuffer(m_device, b);
    }
    release_targets();
    for (SDL_GPUTexture **t : { &m_texture, &m_light, &m_glow_cells, &m_offsets, &m_flame_cells,
                                &m_medium, &m_cloud, m_kept.data(), &m_kept[1], &m_black }) {
        release(m_device, *t);
    }
    for (SDL_GPUTexture *&t : m_clouds)
        release(m_device, t);
    for (SDL_GPUSampler *s : { m_sampler, m_repeat }) {
        if (s != nullptr)
            SDL_ReleaseGPUSampler(m_device, s);
    }
    for (SDL_GPUGraphicsPipeline *p : { m_composite, m_down_pipeline, m_up_pipeline, m_post, m_keep,
                                        m_cloud_across, m_cloud_down }) {
        if (p != nullptr)
            SDL_ReleaseGPUGraphicsPipeline(m_device, p);
    }
}

void WorldRenderer::grow(int width, int height)
{
    if (width <= m_capacity_w && height <= m_capacity_h)
        return;
    const auto round_up = [](int n) {
        return (n + texture_step - 1) / texture_step * texture_step;
    };
    const int w = std::max(m_capacity_w, round_up(width));
    const int h = std::max(m_capacity_h, round_up(height));
    for (SDL_GPUTexture **t : { &m_texture, &m_light, &m_glow_cells, &m_offsets, &m_flame_cells,
                                &m_medium, &m_cloud, m_kept.data(), &m_kept[1] }) {
        release(m_device, *t);
    }
    for (SDL_GPUTexture *&t : m_clouds)
        release(m_device, t);
    m_texture = texture(m_device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                        SDL_GPU_TEXTUREUSAGE_SAMPLER, w, h);
    m_light = texture(m_device, hdr, SDL_GPU_TEXTUREUSAGE_SAMPLER, w, h);
    m_glow_cells = texture(m_device, hdr, SDL_GPU_TEXTUREUSAGE_SAMPLER, w, h);
    m_offsets =
            texture(m_device, SDL_GPU_TEXTUREFORMAT_R8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER, w, h);
    m_flame_cells = texture(m_device, hdr, SDL_GPU_TEXTUREUSAGE_SAMPLER, w, h);
    m_medium = texture(m_device, hdr, SDL_GPU_TEXTUREUSAGE_SAMPLER, w, h);
    m_cloud = texture(m_device, hdr, SDL_GPU_TEXTUREUSAGE_SAMPLER, w, h);
    for (SDL_GPUTexture *&t : m_clouds) {
        t = texture(m_device, hdr, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
                    w, h);
    }
    for (SDL_GPUTexture *&t : m_kept) {
        t = texture(m_device, hdr, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET,
                    w, h);
    }
    m_kept_valid = false;
    m_capacity_w = w;
    m_capacity_h = h;
}

void WorldRenderer::release_targets()
{
    release(m_device, m_scene);
    release(m_device, m_glow0);
    for (SDL_GPUTexture *&t : m_down)
        release(m_device, t);
    for (SDL_GPUTexture *&t : m_up)
        release(m_device, t);
    m_down.clear();
    m_up.clear();
    m_target_w = m_target_h = 0;
}

void WorldRenderer::size_targets(int width, int height)
{
    if (width == m_target_w && height == m_target_h)
        return;
    release_targets();
    constexpr SDL_GPUTextureUsageFlags both =
            SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
    m_scene = texture(m_device, hdr, both, width, height);
    m_glow0 = texture(m_device, hdr, both, width, height);
    for (int k = 1; k <= most_levels; ++k) {
        const int w = halved(width, k);
        const int h = halved(height, k);
        if (k > 1 && std::min(w, h) < smallest)
            break;
        m_down.push_back(texture(m_device, hdr, both, w, h));
        m_up.push_back(texture(m_device, hdr, both, w, h));
    }
    m_target_w = width;
    m_target_h = height;
}

int WorldRenderer::glow_wide() const noexcept
{
    return m_target_w > 0 ? halved(m_target_w, 1) : 0;
}

int WorldRenderer::glow_high() const noexcept
{
    return m_target_h > 0 ? halved(m_target_h, 1) : 0;
}

void WorldRenderer::upload(SDL_GPUCopyPass *copy, const World &world, const View &view,
                           int pixels_wide, int pixels_high)
{
    // The cells under the target's corners, through the view's shake and turn, and
    // `margin` more all round: what the composite may sample (D3, D8), and the cells a
    // cloud's blur reaches from outside it (design 0036, D1).
    constexpr int margin = 3;
    const auto w = static_cast<float>(pixels_wide);
    const auto h = static_cast<float>(pixels_high);
    float x0 = INFINITY;
    float y0 = INFINITY;
    float x1 = -INFINITY;
    float y1 = -INFINITY;
    for (const Vec corner : { view.cell_at(0, 0, w, h), view.cell_at(w, 0, w, h),
                              view.cell_at(0, h, w, h), view.cell_at(w, h, w, h) }) {
        x0 = std::fmin(x0, corner.x);
        y0 = std::fmin(y0, corner.y);
        x1 = std::fmax(x1, corner.x);
        y1 = std::fmax(y1, corner.y);
    }
    const int left = std::max(0, static_cast<int>(std::floor(x0)) - margin);
    const int top = std::max(0, static_cast<int>(std::floor(y0)) - margin);
    const int right = std::min(world.width(), static_cast<int>(std::ceil(x1)) + margin);
    const int bottom = std::min(world.height(), static_cast<int>(std::ceil(y1)) + margin);
    m_rect_x = left;
    m_rect_y = top;
    m_rect_w = std::max(0, right - left);
    m_rect_h = std::max(0, bottom - top);
    m_backdrop_defs = world.backdrops();
    m_backdrops.sync(copy, m_backdrop_defs);
    if (m_rect_w == 0 || m_rect_h == 0)
        return;

    grow(m_rect_w, m_rect_h);
    const std::size_t n = static_cast<std::size_t>(m_rect_w) * static_cast<std::size_t>(m_rect_h);
    m_rgba.resize(n);
    m_halves.resize(4 * n);
    m_relief.resize(n);
    m_glow_halves.resize(4 * n);
    m_offset_codes.resize(n);
    m_flame_halves.resize(4 * n);
    m_medium_halves.resize(4 * n);
    m_cloud_halves.resize(4 * n);
    world.shown(m_rect_x, m_rect_y, m_rect_w, m_rect_h, m_rgba, m_halves, m_relief, m_glow_halves,
                m_offset_codes, m_flame_halves, m_medium_halves, m_cloud_halves);
    const auto send = [&](SDL_GPUTransferBuffer *&buffer, std::uint32_t &capacity, const void *data,
                          std::uint32_t bytes, SDL_GPUTexture *texture) {
        if (bytes > capacity) {
            if (buffer != nullptr)
                SDL_ReleaseGPUTransferBuffer(m_device, buffer);
            SDL_GPUTransferBufferCreateInfo info{ };
            info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
            info.size = bytes;
            buffer = SDL_CreateGPUTransferBuffer(m_device, &info);
            if (buffer == nullptr)
                fail("SDL_CreateGPUTransferBuffer");
            capacity = bytes;
        }
        void *mapped = SDL_MapGPUTransferBuffer(m_device, buffer, true);
        if (mapped == nullptr)
            fail("SDL_MapGPUTransferBuffer");
        std::memcpy(mapped, data, bytes);
        SDL_UnmapGPUTransferBuffer(m_device, buffer);
        SDL_GPUTextureTransferInfo from{ };
        from.transfer_buffer = buffer;
        from.pixels_per_row = static_cast<Uint32>(m_rect_w);
        SDL_GPUTextureRegion to{ };
        to.texture = texture;
        to.w = static_cast<Uint32>(m_rect_w);
        to.h = static_cast<Uint32>(m_rect_h);
        to.d = 1;
        SDL_UploadToGPUTexture(copy, &from, &to, false);
    };
    send(m_upload, m_upload_bytes, m_rgba.data(),
         static_cast<std::uint32_t>(n * sizeof(std::uint32_t)), m_texture);
    send(m_light_upload, m_light_upload_bytes, m_halves.data(),
         static_cast<std::uint32_t>(m_halves.size() * sizeof(std::uint16_t)), m_light);
    send(m_glow_upload, m_glow_upload_bytes, m_glow_halves.data(),
         static_cast<std::uint32_t>(m_glow_halves.size() * sizeof(std::uint16_t)), m_glow_cells);
    send(m_offsets_upload, m_offsets_upload_bytes, m_offset_codes.data(),
         static_cast<std::uint32_t>(m_offset_codes.size()), m_offsets);
    send(m_flame_upload, m_flame_upload_bytes, m_flame_halves.data(),
         static_cast<std::uint32_t>(m_flame_halves.size() * sizeof(std::uint16_t)), m_flame_cells);
    send(m_medium_upload, m_medium_upload_bytes, m_medium_halves.data(),
         static_cast<std::uint32_t>(m_medium_halves.size() * sizeof(std::uint16_t)), m_medium);
    send(m_cloud_upload, m_cloud_upload_bytes, m_cloud_halves.data(),
         static_cast<std::uint32_t>(m_cloud_halves.size() * sizeof(std::uint16_t)), m_cloud);
    m_minimap.upload(copy, world); // the rows of its picture redrawn (design 0078, D4)
}

/// The cloud image blurred, across and then down, at a texel a cell (design 0036, D1).
void WorldRenderer::blur_clouds(SDL_GPUCommandBuffer *commands)
{
    const Blur u{ { static_cast<float>(m_rect_w), static_cast<float>(m_rect_h), 0, 0 } };
    const std::array<SDL_GPUTextureSamplerBinding, 1> cells{ { { m_cloud, m_sampler } } };
    fullscreen(commands, std::span(m_clouds).first(2), m_cloud_across, cells, &u, sizeof(u));
    const std::array<SDL_GPUTextureSamplerBinding, 2> across{ { { m_clouds[0], m_sampler },
                                                                { m_clouds[1], m_sampler } } };
    fullscreen(commands, std::span(m_clouds).last(2), m_cloud_down, across, &u, sizeof(u));
}

/// This frame's flame cells added to what was kept, faded by the frame's time, read at the
/// same cell of the world (design 0027, D1).
void WorldRenderer::keep_flames(SDL_GPUCommandBuffer *commands, float seconds)
{
    const int previous = m_kept_now;
    m_kept_now = 1 - m_kept_now;
    const bool kept = m_kept_valid;
    const Keep u{
        { static_cast<float>(m_rect_x - m_kept_x), static_cast<float>(m_rect_y - m_kept_y),
          kept ? static_cast<float>(m_kept_w) : 0.0f, kept ? static_cast<float>(m_kept_h) : 0.0f },
        { std::exp(-std::fmax(seconds, 0.0f) / flame_fade_seconds), flame_most, 0, 0 }
    };
    const std::array<SDL_GPUTextureSamplerBinding, 2> from{
        { { m_flame_cells, m_sampler },
          { kept ? m_kept.at(static_cast<std::size_t>(previous)) : m_black, m_sampler } }
    };
    fullscreen(commands, m_kept.at(static_cast<std::size_t>(m_kept_now)), m_keep, from, &u,
               sizeof(u));
    m_kept_valid = true;
    m_kept_x = m_rect_x;
    m_kept_y = m_rect_y;
    m_kept_w = m_rect_w;
    m_kept_h = m_rect_h;
}

void WorldRenderer::render(SDL_GPUCommandBuffer *commands, const World &world, const View &view,
                           int pixels_wide, int pixels_high, float seconds)
{
    size_targets(std::max(1, pixels_wide), std::max(1, pixels_high));
    if (!m_black_cleared) {
        SDL_GPUColorTargetInfo clear{ };
        clear.texture = m_black;
        clear.load_op = SDL_GPU_LOADOP_CLEAR;
        clear.store_op = SDL_GPU_STOREOP_STORE;
        SDL_EndGPURenderPass(SDL_BeginGPURenderPass(commands, &clear, 1, nullptr));
        m_black_cleared = true;
    }
    const float scale = std::fmax(view.scale, 1e-3f);
    Composite u{ };
    u.screen = { static_cast<float>(pixels_wide), static_cast<float>(pixels_high), 1.0f / scale,
                 scale };
    u.view = { static_cast<float>(m_rect_x), static_cast<float>(m_rect_y),
               view.centre.x + view.shake.x, view.centre.y + view.shake.y };
    u.turn = { std::cos(view.angle), std::sin(view.angle), static_cast<float>(world.width()),
               static_cast<float>(world.height()) };
    u.image = { static_cast<float>(m_capacity_w), static_cast<float>(m_capacity_h),
                static_cast<float>(m_rect_w), static_cast<float>(m_rect_h) };
    u.outside = outside;
    const Colour ambient = world.ambient();
    u.ambient = { ambient.r, ambient.g, ambient.b, 0 };
    const Memory &memory = view.look.memory;
    u.memory = { memory.dim, memory.grey, 0, 0 };
    u.memory_tint = { memory.tint.r, memory.tint.g, memory.tint.b, 1 };
    // The backdrops (design 0042, D6, D7), far to near, and their pictures.
    std::array<SDL_GPUTexture *, max_backdrops> pictures{ m_black, m_black, m_black, m_black };
    if (!m_hide_backdrops)
        backdrop_uniforms(m_backdrop_defs, m_backdrops, u, pictures);
    if (m_rect_w == 0 || m_rect_h == 0) { // nothing of the world in view
        u.turn[2] = u.turn[3] = 0;
    } else {
        keep_flames(commands, seconds);
        blur_clouds(commands);
    }
    SDL_GPUTexture *flames =
            m_kept_valid ? m_kept.at(static_cast<std::size_t>(m_kept_now)) : m_black;

    std::array<SDL_GPUColorTargetInfo, 2> targets{ };
    targets[0].texture = m_scene;
    targets[1].texture = m_glow0;
    for (SDL_GPUColorTargetInfo &target : targets) {
        target.load_op = SDL_GPU_LOADOP_DONT_CARE;
        target.store_op = SDL_GPU_STOREOP_STORE;
    }
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, targets.data(), 2, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, m_composite);
    const std::array<SDL_GPUTextureSamplerBinding, 9 + max_backdrops> bindings{
        { { m_texture, m_sampler },
          { m_light, m_sampler },
          { m_glow_cells, m_sampler },
          { m_offsets, m_sampler },
          { flames, m_sampler },
          { m_medium, m_sampler },
          { m_clouds[2], m_sampler },
          { m_clouds[3], m_sampler },
          { m_cloud, m_sampler },
          { pictures[0], m_repeat },
          { pictures[1], m_repeat },
          { pictures[2], m_repeat },
          { pictures[3], m_repeat } }
    };
    SDL_BindGPUFragmentSamplers(pass, 0, bindings.data(), static_cast<Uint32>(bindings.size()));
    SDL_PushGPUFragmentUniformData(commands, 0, &u, sizeof(u));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    glow_passes(commands, scale);
}

/// Down the chain from the cells' glow, then back up it, each level adding its halo at
/// its weight (design 0026, D3). The first that adds is the one whose pixels are about two
/// cells across, so a halo is as many cells wide at any zoom.
void WorldRenderer::glow_passes(SDL_GPUCommandBuffer *commands, float scale)
{
    const int levels = glow_levels();
    m_glow_first =
            std::clamp(static_cast<int>(std::lround(std::log2(2 * scale))), 1, std::max(1, levels));
    for (int k = 1; k <= levels; ++k) {
        SDL_GPUTexture *source = k == 1 ? m_glow0 : m_down[static_cast<std::size_t>(k - 2)];
        const auto w = static_cast<float>(halved(m_target_w, k));
        const auto h = static_cast<float>(halved(m_target_h, k));
        const auto sw = static_cast<float>(halved(m_target_w, k - 1));
        const auto sh = static_cast<float>(halved(m_target_h, k - 1));
        const Level u{ { w, h, 1 / sw, 1 / sh }, { k == 1 ? 1.0f : 0.0f, 0, 0, 0 } };
        const std::array<SDL_GPUTextureSamplerBinding, 1> from{ { { source, m_sampler } } };
        fullscreen(commands, m_down[static_cast<std::size_t>(k - 1)], m_down_pipeline, from, &u,
                   sizeof(u));
    }
    for (int k = levels; k >= 1; --k) {
        const bool top = k == levels;
        SDL_GPUTexture *lower = top ? m_black : m_up[static_cast<std::size_t>(k)];
        const auto w = static_cast<float>(halved(m_target_w, k));
        const auto h = static_cast<float>(halved(m_target_h, k));
        const float lw = top ? 1.0f : static_cast<float>(halved(m_target_w, k + 1));
        const float lh = top ? 1.0f : static_cast<float>(halved(m_target_h, k + 1));
        const int step = k - m_glow_first;
        const float weight = step >= 0 && std::cmp_less(step, weights.size())
                ? weights.at(static_cast<std::size_t>(step))
                : 0.0f;
        const Level u{ { w, h, 1 / lw, 1 / lh }, { weight, 0, 0, 0 } };
        const std::array<SDL_GPUTextureSamplerBinding, 2> from{
            { { lower, m_sampler }, { m_down[static_cast<std::size_t>(k - 1)], m_sampler } }
        };
        fullscreen(commands, m_up[static_cast<std::size_t>(k - 1)], m_up_pipeline, from, &u,
                   sizeof(u));
    }
}

void WorldRenderer::draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass,
                         const World &world, const View &view, float density)
{
    if (m_scene == nullptr || m_up.empty())
        return;
    const Look &look = view.look;
    Post u{ };
    u.screen = { static_cast<float>(m_target_w), static_cast<float>(m_target_h), 0, 0 };
    u.grade = { look.exposure, look.glow, look.saturation, look.contrast };
    u.tint = { look.tint.r, look.tint.g, look.tint.b, 1 };
    u.vignette = { look.vignette.strength, look.vignette.from, look.vignette.softness, 0 };
    u.vignette_colour = { look.vignette.colour.r, look.vignette.colour.g, look.vignette.colour.b,
                          1 };
    u.overlay = { view.overlay.r, view.overlay.g, view.overlay.b, view.overlay.a };
    SDL_BindGPUGraphicsPipeline(pass, m_post);
    const std::array<SDL_GPUTextureSamplerBinding, 2> bindings{ { { m_scene, m_sampler },
                                                                  { m_up.front(), m_sampler } } };
    SDL_BindGPUFragmentSamplers(pass, 0, bindings.data(), 2);
    SDL_PushGPUFragmentUniformData(commands, 0, &u, sizeof(u));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    m_minimap.draw(commands, pass, world, view, m_target_w, m_target_h, density);
}

void WorldRenderer::capture(SDL_GPUCopyPass *copy)
{
    SDL_GPUTextureRegion region{ };
    region.d = 1;
    if (m_scene != nullptr && m_scene_readback->asked()) {
        region.texture = m_scene;
        region.w = static_cast<Uint32>(m_target_w);
        region.h = static_cast<Uint32>(m_target_h);
        m_scene_readback->download(copy, region, hdr);
    }
    if (!m_up.empty() && m_glow_readback->asked()) {
        region.texture = m_up.front();
        region.w = static_cast<Uint32>(glow_wide());
        region.h = static_cast<Uint32>(glow_high());
        m_glow_readback->download(copy, region, hdr);
    }
    if (m_rect_w == 0 || m_rect_h == 0)
        return;
    region.w = static_cast<Uint32>(m_rect_w);
    region.h = static_cast<Uint32>(m_rect_h);
    if (m_cells_readback->asked()) {
        region.texture = m_texture;
        m_cells_readback->download(copy, region, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    }
    if (m_light_readback->asked()) {
        region.texture = m_light;
        m_light_readback->download(copy, region, hdr);
    }
    if (m_kept_valid && m_flames_readback->asked()) {
        region.texture = m_kept.at(static_cast<std::size_t>(m_kept_now));
        m_flames_readback->download(copy, region, hdr);
    }
    if (m_medium_readback->asked()) {
        region.texture = m_medium;
        m_medium_readback->download(copy, region, hdr);
    }
    if (m_cloud_readback->asked()) {
        region.texture = m_clouds[2];
        m_cloud_readback->download(copy, region, hdr);
    }
}

} // namespace mote
