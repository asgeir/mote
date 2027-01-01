#include "render/minimap.h"

#include "fullscreen_vert.h"
#include "minimap_frag.h"
#include "render/gpu.h"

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

using Vec4 = std::array<float, 4>;

/// minimap.frag's uniforms.
struct Uniforms
{
    Vec4 rect;
    Vec4 view;
    Vec4 picture;
    Vec4 marker;
    Vec4 marker_colour;
    Vec4 memory;
    Vec4 memory_tint;
};

/// Points between the corner's frame and the window's edge, and the frame's width (D2).
constexpr float margin_points = 8;
constexpr float border_points = 2;
/// The whole view's share of the window (D2).
constexpr float whole_share = 0.9f;

SDL_GPUGraphicsPipeline *blended_pipeline(SDL_GPUDevice *device, SDL_GPUTextureFormat format)
{
    SDL_GPUShader *vertex =
            make_shader(device, SDL_GPU_SHADERSTAGE_VERTEX, shaders::fullscreen_vert_spv,
                        shaders::fullscreen_vert_msl, 0, 0);
    SDL_GPUShader *fragment = nullptr;
    try {
        fragment = make_shader(device, SDL_GPU_SHADERSTAGE_FRAGMENT, shaders::minimap_frag_spv,
                               shaders::minimap_frag_msl, 1, 1);
    } catch (...) {
        SDL_ReleaseGPUShader(device, vertex);
        throw;
    }
    SDL_GPUColorTargetDescription target{ };
    target.format = format;
    target.blend_state.enable_blend = true;
    target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    SDL_GPUGraphicsPipelineCreateInfo info{ };
    info.vertex_shader = vertex;
    info.fragment_shader = fragment;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    SDL_GPUGraphicsPipeline *made = SDL_CreateGPUGraphicsPipeline(device, &info);
    SDL_ReleaseGPUShader(device, vertex);
    SDL_ReleaseGPUShader(device, fragment);
    if (made == nullptr)
        fail("SDL_CreateGPUGraphicsPipeline");
    return made;
}

} // namespace

MinimapRenderer::MinimapRenderer(SDL_GPUDevice *device, SDL_GPUTextureFormat format)
    : m_device(device), m_pipeline(blended_pipeline(device, format))
{
    SDL_GPUSamplerCreateInfo sampler{ };
    sampler.min_filter = SDL_GPU_FILTER_NEAREST;
    sampler.mag_filter = SDL_GPU_FILTER_NEAREST;
    sampler.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    sampler.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampler.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampler.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    m_sampler = SDL_CreateGPUSampler(device, &sampler);
    if (m_sampler == nullptr) {
        SDL_ReleaseGPUGraphicsPipeline(device, m_pipeline);
        fail("SDL_CreateGPUSampler");
    }
}

MinimapRenderer::~MinimapRenderer()
{
    if (m_upload != nullptr)
        SDL_ReleaseGPUTransferBuffer(m_device, m_upload);
    if (m_texture != nullptr)
        SDL_ReleaseGPUTexture(m_device, m_texture);
    SDL_ReleaseGPUSampler(m_device, m_sampler);
    SDL_ReleaseGPUGraphicsPipeline(m_device, m_pipeline);
}

void MinimapRenderer::upload(SDL_GPUCopyPass *copy, const World &world)
{
    const MinimapPicture &p = world.minimap_picture();
    if (world.minimap().shown == MinimapShown::hidden || p.width == 0 || p.height == 0)
        return;
    int first = p.first_row;
    int rows = p.rows;
    if (p.width != m_width || p.height != m_height || m_texture == nullptr) {
        if (m_texture != nullptr)
            SDL_ReleaseGPUTexture(m_device, m_texture);
        SDL_GPUTextureCreateInfo info{ };
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        info.width = static_cast<Uint32>(p.width);
        info.height = static_cast<Uint32>(p.height);
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        m_texture = SDL_CreateGPUTexture(m_device, &info);
        if (m_texture == nullptr)
            fail("SDL_CreateGPUTexture");
        m_width = p.width;
        m_height = p.height;
        first = 0; // a new texture holds nothing yet
        rows = p.height;
    }
    if (rows <= 0)
        return;
    const auto bytes = static_cast<std::uint32_t>(rows) * static_cast<std::uint32_t>(p.width) * 4;
    if (bytes > m_upload_bytes) {
        if (m_upload != nullptr)
            SDL_ReleaseGPUTransferBuffer(m_device, m_upload);
        SDL_GPUTransferBufferCreateInfo info{ };
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        info.size = bytes;
        m_upload = SDL_CreateGPUTransferBuffer(m_device, &info);
        if (m_upload == nullptr)
            fail("SDL_CreateGPUTransferBuffer");
        m_upload_bytes = bytes;
    }
    void *mapped = SDL_MapGPUTransferBuffer(m_device, m_upload, true);
    if (mapped == nullptr)
        fail("SDL_MapGPUTransferBuffer");
    std::memcpy(mapped,
                p.rgba.data() + static_cast<std::size_t>(first) * static_cast<std::size_t>(p.width),
                bytes);
    SDL_UnmapGPUTransferBuffer(m_device, m_upload);
    SDL_GPUTextureTransferInfo from{ };
    from.transfer_buffer = m_upload;
    from.pixels_per_row = static_cast<Uint32>(p.width);
    SDL_GPUTextureRegion to{ };
    to.texture = m_texture;
    to.y = static_cast<Uint32>(first);
    to.w = static_cast<Uint32>(p.width);
    to.h = static_cast<Uint32>(rows);
    to.d = 1;
    // Not cycled: a cycled texture keeps only what this upload writes, and the rows not
    // redrawn must stay.
    SDL_UploadToGPUTexture(copy, &from, &to, false);
}

void MinimapRenderer::draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass,
                           const World &world, int pixels_wide, int pixels_high, float density)
{
    const Minimap &m = world.minimap();
    const MinimapPicture &p = world.minimap_picture();
    if (m.shown == MinimapShown::hidden || !world.sight().on() || m_texture == nullptr
        || p.width != m_width || p.height != m_height) {
        return;
    }
    const float border = std::round(border_points * density);
    const auto w = static_cast<float>(pixels_wide);
    const auto h = static_cast<float>(pixels_high);
    const auto pw = static_cast<float>(p.width);
    const auto ph = static_cast<float>(p.height);
    const std::optional<BodyState> player = world.body(world.sight().follow);
    const float px = player ? player->x / static_cast<float>(p.cells) : pw / 2;
    const float py = player ? player->y / static_cast<float>(p.cells) : ph / 2;
    Uniforms u{ };
    float texels_a_pixel = 1;
    float u0 = 0;
    float v0 = 0;
    if (m.shown == MinimapShown::corner) {
        // A block a point, the place round the player, kept inside the place (D5).
        const float fw = std::round(m.width * density);
        const float fh = std::round(m.height * density);
        u.rect = { w - fw - std::round(margin_points * density),
                   std::round(margin_points * density), fw, fh };
        texels_a_pixel = 1 / density;
        const float across = (fw - 2 * border) * texels_a_pixel;
        const float down = (fh - 2 * border) * texels_a_pixel;
        u0 = across >= pw ? (pw - across) / 2 : std::clamp(px - across / 2, 0.0f, pw - across);
        v0 = down >= ph ? (ph - down) / 2 : std::clamp(py - down / 2, 0.0f, ph - down);
    } else {
        // The whole place, scaled to fit (D2).
        const float pixels_a_texel = std::max(
                0.01f,
                std::min((w * whole_share - 2 * border) / pw, (h * whole_share - 2 * border) / ph));
        const float fw = pw * pixels_a_texel + 2 * border;
        const float fh = ph * pixels_a_texel + 2 * border;
        u.rect = { std::round((w - fw) / 2), std::round((h - fh) / 2), fw, fh };
        texels_a_pixel = 1 / pixels_a_texel;
        u.picture[2] = 1; // dim the game round it
    }
    u.view = { u0, v0, texels_a_pixel, border };
    u.picture[0] = pw;
    u.picture[1] = ph;
    if (player) {
        u.marker = { u.rect[0] + border + (px - u0) / texels_a_pixel,
                     u.rect[1] + border + (py - v0) / texels_a_pixel, 2.5f * density, 0 };
    }
    u.marker_colour = { m.marker.r, m.marker.g, m.marker.b, 1 };
    const Memory &memory = m.memory; // the minimap's own (design 0079, D1)
    u.memory = { memory.dim, memory.grey, std::clamp(m.floor, 0.0f, 1.0f), 0 };
    u.memory_tint = { memory.tint.r, memory.tint.g, memory.tint.b, 1 };
    SDL_BindGPUGraphicsPipeline(pass, m_pipeline);
    const SDL_GPUTextureSamplerBinding binding{ m_texture, m_sampler };
    SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
    SDL_PushGPUFragmentUniformData(commands, 0, &u, sizeof(u));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
}

} // namespace mote
