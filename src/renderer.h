#pragma once

#include "gpu.h"

#include <mote/camera.h>

#include <cstdint>
#include <memory>
#include <vector>

namespace mote {

class World;

/// Draws the world in two steps (design 0019, D3): the cells the camera's view shows, at
/// one pixel a cell, into the cell image; then the composite, which draws that image to
/// the target at the view's scale, offset and turn, through sharp bilinear filtering,
/// with the view's overlay. The cell image's colours come from the CPU, as the player is
/// shown them (World::shown), and so does the light image beside it, which the composite
/// multiplies in, and which says which cells are seen, remembered or unknown (design
/// 0020, D8).
class WorldRenderer
{
public:
    /// For targets of `format`. Throws std::runtime_error if the device refuses a part.
    WorldRenderer(SDL_GPUDevice *device, SDL_GPUTextureFormat format);
    ~WorldRenderer();
    WorldRenderer(const WorldRenderer &) = delete;
    WorldRenderer &operator=(const WorldRenderer &) = delete;

    /// The cells under `view`, in a target `pixels_wide` × `pixels_high`, and a cell
    /// round them, into the cell image, in `copy`.
    void upload(SDL_GPUCopyPass *copy, const World &world, const View &view, int pixels_wide,
                int pixels_high);
    /// The composite, in `pass` of `commands`, to a target that size.
    void draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const World &world,
              const View &view, int pixels_wide, int pixels_high);

    /// The cell image as the composite last took it, for Sonde's "render.cells" (D9).
    Readback &cells() noexcept { return *m_cells_readback; }
    /// The light image, for Sonde's "render.light" (design 0020, D8).
    Readback &light() noexcept { return *m_light_readback; }
    /// How relief shaded each cell's light in the last image, a byte a cell, 128 for none,
    /// for Sonde's "render.relief" (design 0023, D6).
    const std::vector<std::uint8_t> &relief() const noexcept { return m_relief; }
    /// Downloads what is asked for, in `copy`, after the frame's render pass.
    void capture(SDL_GPUCopyPass *copy);
    /// The cell image's size, in cells, and where it starts in the world.
    int cells_wide() const noexcept { return m_rect_w; }
    int cells_high() const noexcept { return m_rect_h; }
    int cells_x() const noexcept { return m_rect_x; }
    int cells_y() const noexcept { return m_rect_y; }

private:
    void grow(int width, int height);

    SDL_GPUDevice *m_device;
    SDL_GPUGraphicsPipeline *m_pipeline = nullptr;
    SDL_GPUSampler *m_sampler = nullptr;
    SDL_GPUTexture *m_texture = nullptr;
    SDL_GPUTexture *m_light = nullptr; ///< Four half floats a cell (design 0020, D8).
    int m_capacity_w = 0;
    int m_capacity_h = 0;
    SDL_GPUTransferBuffer *m_upload = nullptr;
    std::uint32_t m_upload_bytes = 0;
    std::vector<std::uint32_t> m_rgba;
    SDL_GPUTransferBuffer *m_light_upload = nullptr;
    std::uint32_t m_light_upload_bytes = 0;
    std::vector<std::uint16_t> m_halves;
    std::vector<std::uint8_t> m_relief;
    int m_rect_x = 0; ///< The cell image's origin in the world.
    int m_rect_y = 0;
    int m_rect_w = 0;
    int m_rect_h = 0;
    std::unique_ptr<Readback> m_cells_readback;
    std::unique_ptr<Readback> m_light_readback;
};

} // namespace mote
