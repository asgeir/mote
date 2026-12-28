#pragma once

// Pieces of SDL's GPU API the window and the renderer share (design 0019).

#include <SDL3/SDL_gpu.h>

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace mote {

/// An image read back from the GPU, or made on the CPU: RGBA bytes, rows from the top.
struct Image
{
    int width = 0;
    int height = 0;
    std::vector<std::uint8_t> rgba = { };
};

/// A shader from its SPIR-V and MSL (design 0019, D1), in the format the device takes.
/// Throws std::runtime_error with SDL's reason if the device refuses it.
SDL_GPUShader *make_shader(SDL_GPUDevice *device, SDL_GPUShaderStage stage,
                           std::span<const unsigned char> spirv, std::string_view msl,
                           std::uint32_t samplers, std::uint32_t uniform_buffers);

/// A texture read back to the CPU, for Sonde's screenshots (design 0019, D9): asked for
/// with ask(), downloaded in a frame's copy pass, and ready once the window's fence for
/// that frame has signalled. A few frames late, which a screenshot doesn't mind.
class Readback
{
public:
    explicit Readback(SDL_GPUDevice *device) : m_device(device) { }
    ~Readback();
    Readback(const Readback &) = delete;
    Readback &operator=(const Readback &) = delete;

    /// Asks for the next frame's image; nothing if one is already on its way.
    void ask() noexcept;
    /// Whether the frame being drawn should download its image.
    bool asked() const noexcept { return m_state == State::asked; }
    /// Downloads `region` (`format`) in `copy`; the window's fence for this frame then
    /// marks it done().
    void download(SDL_GPUCopyPass *copy, const SDL_GPUTextureRegion &region,
                  SDL_GPUTextureFormat format);
    bool in_flight() const noexcept { return m_state == State::in_flight; }
    /// The GPU has finished the frame that downloaded it: reads it into the image.
    void done();
    /// Takes the image, once done(); false until then.
    bool take(Image &image);

private:
    enum class State : std::uint8_t { idle, asked, in_flight, ready };
    SDL_GPUDevice *m_device;
    SDL_GPUTransferBuffer *m_buffer = nullptr;
    std::uint32_t m_capacity = 0;
    State m_state = State::idle;
    int m_width = 0;
    int m_height = 0;
    bool m_bgra = false;
    bool m_half = false; ///< Four half floats a texel, shown as bytes from 0 to 1.
    Image m_image;
};

} // namespace mote
