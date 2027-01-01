#pragma once

#include <SDL3/SDL_gpu.h>

#include <mote/camera.h>

#include <cstdint>

namespace mote {

class World;

/// Draws the minimap (design 0078): its picture, which World::update_minimap() keeps, in a
/// texture of its own, uploaded a row range at a time (D4); then, over the last pass and
/// before the panels, the frame in the corner or the whole place over the game dimmed (D2).
class MinimapRenderer
{
public:
    /// For targets of `format`. Throws std::runtime_error if the device refuses a part.
    MinimapRenderer(SDL_GPUDevice *device, SDL_GPUTextureFormat format);
    ~MinimapRenderer();
    MinimapRenderer(const MinimapRenderer &) = delete;
    MinimapRenderer &operator=(const MinimapRenderer &) = delete;

    /// The picture's rows the last update redrew, in `copy`; all of it after a new size.
    void upload(SDL_GPUCopyPass *copy, const World &world);
    /// The minimap, in `pass` of `commands`, to a target `pixels_wide` × `pixels_high` of
    /// `density` pixels a point; nothing while it is hidden or the sight is off.
    void draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const World &world,
              const View &view, int pixels_wide, int pixels_high, float density);

private:
    SDL_GPUDevice *m_device;
    SDL_GPUGraphicsPipeline *m_pipeline = nullptr;
    SDL_GPUSampler *m_sampler = nullptr;
    SDL_GPUTexture *m_texture = nullptr;
    SDL_GPUTransferBuffer *m_upload = nullptr;
    std::uint32_t m_upload_bytes = 0;
    int m_width = 0; ///< The texture's size, in texels.
    int m_height = 0;
};

} // namespace mote
