#include "renderer.h"

#include "composite_frag.h"
#include "fullscreen_vert.h"

#include <mote/world.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>

namespace mote {

namespace {

[[noreturn]] void fail(const std::string &what)
{
    throw std::runtime_error(what + ": " + SDL_GetError());
}

/// The composite's uniforms, as std140 lays out composite.frag's block.
struct Composite
{
    std::array<float, 4> screen;
    std::array<float, 4> view;
    std::array<float, 4> turn;
    std::array<float, 4> image;
    std::array<float, 4> overlay;
    std::array<float, 4> outside;
    std::array<float, 4> ambient;
};

/// The colour beyond the world's edges: the window's clear colour.
constexpr std::array<float, 4> outside{ 0.04f, 0.04f, 0.05f, 1.0f };

/// Textures grow in steps of this many texels, so a view that changes size by a cell
/// doesn't make a new one each frame.
constexpr int texture_step = 64;

} // namespace

WorldRenderer::WorldRenderer(SDL_GPUDevice *device, SDL_GPUTextureFormat format)
    : m_device(device),
      m_cells_readback(std::make_unique<Readback>(device)),
      m_light_readback(std::make_unique<Readback>(device))
{
    SDL_GPUShader *vertex =
            make_shader(device, SDL_GPU_SHADERSTAGE_VERTEX, shaders::fullscreen_vert_spv,
                        shaders::fullscreen_vert_msl, 0, 0);
    SDL_GPUShader *fragment = nullptr;
    try {
        fragment = make_shader(device, SDL_GPU_SHADERSTAGE_FRAGMENT, shaders::composite_frag_spv,
                               shaders::composite_frag_msl, 2, 1);
    } catch (...) {
        SDL_ReleaseGPUShader(device, vertex);
        throw;
    }
    SDL_GPUColorTargetDescription target{ };
    target.format = format;
    SDL_GPUGraphicsPipelineCreateInfo info{ };
    info.vertex_shader = vertex;
    info.fragment_shader = fragment;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    m_pipeline = SDL_CreateGPUGraphicsPipeline(device, &info);
    SDL_ReleaseGPUShader(device, vertex);
    SDL_ReleaseGPUShader(device, fragment);
    if (m_pipeline == nullptr)
        fail("SDL_CreateGPUGraphicsPipeline");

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
    grow(texture_step, texture_step);
}

WorldRenderer::~WorldRenderer()
{
    m_cells_readback.reset();
    m_light_readback.reset();
    if (m_upload != nullptr)
        SDL_ReleaseGPUTransferBuffer(m_device, m_upload);
    if (m_light_upload != nullptr)
        SDL_ReleaseGPUTransferBuffer(m_device, m_light_upload);
    if (m_texture != nullptr)
        SDL_ReleaseGPUTexture(m_device, m_texture);
    if (m_light != nullptr)
        SDL_ReleaseGPUTexture(m_device, m_light);
    if (m_sampler != nullptr)
        SDL_ReleaseGPUSampler(m_device, m_sampler);
    if (m_pipeline != nullptr)
        SDL_ReleaseGPUGraphicsPipeline(m_device, m_pipeline);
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
    if (m_texture != nullptr)
        SDL_ReleaseGPUTexture(m_device, m_texture);
    if (m_light != nullptr)
        SDL_ReleaseGPUTexture(m_device, m_light);
    m_texture = m_light = nullptr;
    SDL_GPUTextureCreateInfo info{ };
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = static_cast<Uint32>(w);
    info.height = static_cast<Uint32>(h);
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    m_texture = SDL_CreateGPUTexture(m_device, &info);
    if (m_texture == nullptr)
        fail("SDL_CreateGPUTexture");
    info.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    m_light = SDL_CreateGPUTexture(m_device, &info);
    if (m_light == nullptr)
        fail("SDL_CreateGPUTexture");
    m_capacity_w = w;
    m_capacity_h = h;
}

void WorldRenderer::upload(SDL_GPUCopyPass *copy, const World &world, const View &view,
                           int pixels_wide, int pixels_high)
{
    // The cells under the target's corners, through the view's shake and turn, and one
    // more all round: what the composite may sample (D3, D8).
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
    const int left = std::max(0, static_cast<int>(std::floor(x0)) - 1);
    const int top = std::max(0, static_cast<int>(std::floor(y0)) - 1);
    const int right = std::min(world.width(), static_cast<int>(std::ceil(x1)) + 1);
    const int bottom = std::min(world.height(), static_cast<int>(std::ceil(y1)) + 1);
    m_rect_x = left;
    m_rect_y = top;
    m_rect_w = std::max(0, right - left);
    m_rect_h = std::max(0, bottom - top);
    if (m_rect_w == 0 || m_rect_h == 0)
        return;

    grow(m_rect_w, m_rect_h);
    const std::size_t n = static_cast<std::size_t>(m_rect_w) * static_cast<std::size_t>(m_rect_h);
    m_rgba.resize(n);
    m_halves.resize(4 * n);
    m_relief.resize(n);
    world.shown(m_rect_x, m_rect_y, m_rect_w, m_rect_h, m_rgba, m_halves, m_relief);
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
}

void WorldRenderer::draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass,
                         const World &world, const View &view, int pixels_wide, int pixels_high)
{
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
    u.overlay = { view.overlay.r, view.overlay.g, view.overlay.b, view.overlay.a };
    u.outside = outside;
    const Colour ambient = world.ambient();
    u.ambient = { ambient.r, ambient.g, ambient.b, 0 };
    if (m_rect_w == 0 || m_rect_h == 0) // nothing of the world in view
        u.turn[2] = u.turn[3] = 0;

    SDL_BindGPUGraphicsPipeline(pass, m_pipeline);
    const std::array<SDL_GPUTextureSamplerBinding, 2> bindings{ { { m_texture, m_sampler },
                                                                  { m_light, m_sampler } } };
    SDL_BindGPUFragmentSamplers(pass, 0, bindings.data(), 2);
    SDL_PushGPUFragmentUniformData(commands, 0, &u, sizeof(u));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
}

void WorldRenderer::capture(SDL_GPUCopyPass *copy)
{
    if (m_rect_w == 0 || m_rect_h == 0)
        return;
    SDL_GPUTextureRegion region{ };
    region.w = static_cast<Uint32>(m_rect_w);
    region.h = static_cast<Uint32>(m_rect_h);
    region.d = 1;
    if (m_cells_readback->asked()) {
        region.texture = m_texture;
        m_cells_readback->download(copy, region, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    }
    if (m_light_readback->asked()) {
        region.texture = m_light;
        m_light_readback->download(copy, region, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT);
    }
}

} // namespace mote
