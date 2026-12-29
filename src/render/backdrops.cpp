#include "render/backdrops.h"

#include <SDL3/SDL_log.h>
#include <SDL3/SDL_surface.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <utility>

namespace mote {

BackdropImages::~BackdropImages()
{
    forget();
}

void BackdropImages::forget()
{
    for (auto &[image, loaded] : m_loaded) {
        if (loaded.texture != nullptr)
            SDL_ReleaseGPUTexture(m_device, loaded.texture);
    }
    m_loaded.clear();
    m_status.clear();
}

BackdropImages::Loaded BackdropImages::load(SDL_GPUCopyPass *copy, const std::string &image) const
{
    Loaded out;
    out.status.image = image;
    const std::string path = (m_folder / image).string();
    const auto failed = [&](const char *what) {
        out.status.error = std::string(what) + ": " + SDL_GetError();
        // Once, when it is first loaded (design 0042, D5).
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "backdrop %s: %s", image.c_str(),
                    out.status.error.c_str());
        return out;
    };
    // The game's own files, the trusted case SDL's loader is for (design 0042, D5).
    SDL_Surface *read = SDL_LoadPNG(path.c_str());
    if (read == nullptr)
        return failed("SDL_LoadPNG");
    SDL_Surface *rgba = SDL_ConvertSurface(read, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(read);
    if (rgba == nullptr)
        return failed("SDL_ConvertSurface");
    const int w = rgba->w;
    const int h = rgba->h;
    SDL_GPUTextureCreateInfo info{ };
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = static_cast<Uint32>(w);
    info.height = static_cast<Uint32>(h);
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    SDL_GPUTexture *texture = SDL_CreateGPUTexture(m_device, &info);
    if (texture == nullptr) {
        SDL_DestroySurface(rgba);
        return failed("SDL_CreateGPUTexture");
    }
    const auto row = static_cast<std::size_t>(w) * 4;
    SDL_GPUTransferBufferCreateInfo buffer_info{ };
    buffer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    buffer_info.size = static_cast<Uint32>(row * static_cast<std::size_t>(h));
    SDL_GPUTransferBuffer *buffer = SDL_CreateGPUTransferBuffer(m_device, &buffer_info);
    if (buffer == nullptr) {
        SDL_DestroySurface(rgba);
        SDL_ReleaseGPUTexture(m_device, texture);
        return failed("SDL_CreateGPUTransferBuffer");
    }
    auto *mapped = static_cast<std::uint8_t *>(SDL_MapGPUTransferBuffer(m_device, buffer, false));
    if (mapped != nullptr) {
        const auto *pixels = static_cast<const std::uint8_t *>(rgba->pixels);
        for (int y = 0; y < h; ++y) {
            std::memcpy(mapped + static_cast<std::size_t>(y) * row,
                        pixels + static_cast<std::ptrdiff_t>(y) * rgba->pitch, row);
        }
        SDL_UnmapGPUTransferBuffer(m_device, buffer);
        SDL_GPUTextureTransferInfo from{ };
        from.transfer_buffer = buffer;
        from.pixels_per_row = static_cast<Uint32>(w);
        SDL_GPUTextureRegion to{ };
        to.texture = texture;
        to.w = static_cast<Uint32>(w);
        to.h = static_cast<Uint32>(h);
        to.d = 1;
        SDL_UploadToGPUTexture(copy, &from, &to, false);
    }
    // Released once the upload is done with it.
    SDL_ReleaseGPUTransferBuffer(m_device, buffer);
    SDL_DestroySurface(rgba);
    if (mapped == nullptr) {
        SDL_ReleaseGPUTexture(m_device, texture);
        return failed("SDL_MapGPUTransferBuffer");
    }
    out.texture = texture;
    out.status.width = w;
    out.status.height = h;
    return out;
}

void BackdropImages::sync(SDL_GPUCopyPass *copy, const std::vector<Backdrop> &backdrops)
{
    // Those no longer named go.
    for (auto it = m_loaded.begin(); it != m_loaded.end();) {
        const bool named = std::ranges::any_of(
                backdrops, [&](const Backdrop &b) { return b.image == it->first; });
        if (named) {
            ++it;
            continue;
        }
        if (it->second.texture != nullptr)
            SDL_ReleaseGPUTexture(m_device, it->second.texture);
        it = m_loaded.erase(it);
    }
    m_status.clear();
    for (const Backdrop &b : backdrops) {
        auto found = m_loaded.find(b.image);
        if (found == m_loaded.end())
            found = m_loaded.emplace(b.image, load(copy, b.image)).first;
        m_status.push_back(found->second.status);
    }
}

BackdropImages::Texture BackdropImages::texture(const std::string &image) const
{
    const auto found = m_loaded.find(image);
    if (found == m_loaded.end() || found->second.texture == nullptr)
        return { };
    return { found->second.texture, found->second.status.width, found->second.status.height };
}

} // namespace mote
