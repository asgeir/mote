#include "render/gpu.h"

#include "light/light.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>

namespace mote {

SDL_GPUShader *make_shader(SDL_GPUDevice *device, SDL_GPUShaderStage stage,
                           std::span<const unsigned char> spirv, std::string_view msl,
                           std::uint32_t samplers, std::uint32_t uniform_buffers)
{
    SDL_GPUShaderCreateInfo info{ };
    info.stage = stage;
    info.num_samplers = samplers;
    info.num_uniform_buffers = uniform_buffers;
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);
    if ((formats & SDL_GPU_SHADERFORMAT_SPIRV) != 0) {
        info.format = SDL_GPU_SHADERFORMAT_SPIRV;
        info.code = spirv.data();
        info.code_size = spirv.size();
        info.entrypoint = "main";
    } else if ((formats & SDL_GPU_SHADERFORMAT_MSL) != 0) {
        info.format = SDL_GPU_SHADERFORMAT_MSL;
        // SDL takes MSL as text, which it compiles; NUL-terminated.
        info.code = reinterpret_cast<const std::uint8_t *>(msl.data());
        info.code_size = msl.size();
        info.entrypoint = "main0"; // SPIRV-Cross's name for main
    } else {
        throw std::runtime_error("the GPU takes neither SPIR-V nor MSL");
    }
    SDL_GPUShader *shader = SDL_CreateGPUShader(device, &info);
    if (shader == nullptr)
        throw std::runtime_error(std::string("SDL_CreateGPUShader: ") + SDL_GetError());
    return shader;
}

Readback::~Readback()
{
    if (m_buffer != nullptr)
        SDL_ReleaseGPUTransferBuffer(m_device, m_buffer);
}

void Readback::ask() noexcept
{
    if (m_state == State::idle)
        m_state = State::asked;
}

void Readback::download(SDL_GPUCopyPass *copy, const SDL_GPUTextureRegion &region,
                        SDL_GPUTextureFormat format)
{
    m_half = format == SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    const std::uint32_t bytes = region.w * region.h * (m_half ? 8 : 4);
    if (bytes > m_capacity) {
        if (m_buffer != nullptr)
            SDL_ReleaseGPUTransferBuffer(m_device, m_buffer);
        SDL_GPUTransferBufferCreateInfo info{ };
        info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
        info.size = bytes;
        m_buffer = SDL_CreateGPUTransferBuffer(m_device, &info);
        if (m_buffer == nullptr)
            throw std::runtime_error(std::string("SDL_CreateGPUTransferBuffer: ") + SDL_GetError());
        m_capacity = bytes;
    }
    SDL_GPUTextureTransferInfo to{ };
    to.transfer_buffer = m_buffer;
    SDL_DownloadFromGPUTexture(copy, &region, &to);
    m_width = static_cast<int>(region.w);
    m_height = static_cast<int>(region.h);
    m_bgra = format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM
            || format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB;
    m_state = State::in_flight;
}

void Readback::done()
{
    if (m_state != State::in_flight)
        return;
    const auto *bytes =
            static_cast<const std::uint8_t *>(SDL_MapGPUTransferBuffer(m_device, m_buffer, false));
    if (bytes == nullptr)
        throw std::runtime_error(std::string("SDL_MapGPUTransferBuffer: ") + SDL_GetError());
    const std::size_t n = static_cast<std::size_t>(m_width) * static_cast<std::size_t>(m_height);
    m_image.width = m_width;
    m_image.height = m_height;
    if (m_half) {
        // The light image (design 0020, D8): its colour, clipped to 1, and opaque.
        m_image.rgba.resize(n * 4);
        for (std::size_t i = 0; i < n * 4; ++i) {
            std::uint16_t h = 0;
            std::memcpy(&h, bytes + i * 2, 2);
            const float v = std::clamp(detail::from_half(h), 0.0f, 1.0f);
            m_image.rgba[i] = i % 4 == 3 ? 255 : static_cast<std::uint8_t>(std::lround(v * 255));
        }
    } else {
        // Opaque: the cell image keeps each cell's haze in alpha (design 0021, D4), which a
        // screenshot isn't for.
        m_image.rgba.assign(bytes, bytes + n * 4);
        for (std::size_t i = 0; i < n; ++i)
            m_image.rgba[i * 4 + 3] = 255;
    }
    SDL_UnmapGPUTransferBuffer(m_device, m_buffer);
    if (m_bgra) {
        for (std::size_t i = 0; i < n; ++i)
            std::swap(m_image.rgba[i * 4], m_image.rgba[i * 4 + 2]);
    }
    m_state = State::ready;
}

bool Readback::take(Image &image)
{
    if (m_state != State::ready)
        return false;
    image = std::move(m_image);
    m_image = { };
    m_state = State::idle;
    return true;
}

} // namespace mote
