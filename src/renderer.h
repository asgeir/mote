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
/// with the view's overlay. Today the cell image's colours come from the CPU
/// (World::colour); the next designs add passes at cell resolution there.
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
    /// Downloads what is asked for, in `copy`, after the frame's render pass.
    void capture(SDL_GPUCopyPass *copy);
    /// The cell image's size, in cells, and where it starts in the world.
    int cells_wide() const noexcept { return m_rect_w; }
    int cells_high() const noexcept { return m_rect_h; }

private:
    void grow(int width, int height);

    SDL_GPUDevice *m_device;
    SDL_GPUGraphicsPipeline *m_pipeline = nullptr;
    SDL_GPUSampler *m_sampler = nullptr;
    SDL_GPUTexture *m_texture = nullptr;
    int m_capacity_w = 0;
    int m_capacity_h = 0;
    SDL_GPUTransferBuffer *m_upload = nullptr;
    std::uint32_t m_upload_bytes = 0;
    std::vector<std::uint32_t> m_rgba;
    int m_rect_x = 0; ///< The cell image's origin in the world.
    int m_rect_y = 0;
    int m_rect_w = 0;
    int m_rect_h = 0;
    std::unique_ptr<Readback> m_cells_readback;
};

} // namespace mote
