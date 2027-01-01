#pragma once

#include "render/backdrops.h"
#include "render/gpu.h"
#include "render/minimap.h"

#include <mote/camera.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

namespace mote {

class World;

/// Draws the world in steps (design 0019, D3; design 0026, D1): the cells the camera's
/// view shows, at one pixel a cell, into the cell image; then the composite, which draws
/// that image at the view's scale, offset and turn, through sharp bilinear filtering, into
/// the scene, an image of the target's size, lit and not yet toned, and the cells' glow
/// into another; then the glow's passes, a chain of images at half the size each (design
/// 0026, D3); and last, into the target, the scene and its glow, toned and graded by the
/// view's look, with its overlay. The cell image's colours come from the CPU, as the
/// player is shown them (World::shown), and so do the light image beside it, which the
/// composite multiplies in, and which says which cells are seen, remembered or unknown
/// (design 0020, D8), the glow image and the offsets for heat shimmer (design 0026, D8).
/// A flame image, of the flames' colours (design 0027, D1), is kept from frame to frame,
/// fading, and the composite adds it over the scene, smoothly, as one body. A cloud image
/// (design 0036) is blurred in two passes before the composite, which draws the clouds
/// over the medium.
class WorldRenderer
{
public:
    /// For targets of `format`. Throws std::runtime_error if the device refuses a part.
    WorldRenderer(SDL_GPUDevice *device, SDL_GPUTextureFormat format);
    ~WorldRenderer();
    WorldRenderer(const WorldRenderer &) = delete;
    WorldRenderer &operator=(const WorldRenderer &) = delete;

    /// Where the backdrops' pictures are found: the scripts folder (design 0042, D5).
    void set_folder(std::filesystem::path folder) { m_backdrops.set_folder(std::move(folder)); }
    /// Loads the backdrops' pictures again at the next upload, after a reload.
    void forget_backdrops() { m_backdrops.forget(); }
    /// What became of each backdrop's picture, for Sonde (design 0042, D10).
    const std::vector<BackdropImage> &backdrops() const noexcept { return m_backdrops.status(); }
    /// Draws no backdrops, to tell them from the front (design 0042, D10).
    void hide_backdrops(bool hide) noexcept { m_hide_backdrops = hide; }

    /// The cells under `view`, in a target `pixels_wide` × `pixels_high`, and a cell
    /// round them, into the cell image, in `copy`; and the backdrops' new pictures.
    void upload(SDL_GPUCopyPass *copy, const World &world, const View &view, int pixels_wide,
                int pixels_high);
    /// The flame image's keeping, the composite and the glow's passes, in passes of their
    /// own in `commands`, for a target that size, `seconds` after the last frame. Outside
    /// any pass.
    void render(SDL_GPUCommandBuffer *commands, const World &world, const View &view,
                int pixels_wide, int pixels_high, float seconds);
    /// The last pass, in `pass` of `commands`, to the target render() was for; then
    /// `world`'s minimap over it, for a target of `density` pixels a point (design 0078).
    void draw(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const World &world,
              const View &view, float density);

    /// The cell image as the composite last took it, for Sonde's "render.cells" (D9).
    Readback &cells() noexcept { return *m_cells_readback; }
    /// The light image, for Sonde's "render.light" (design 0020, D8).
    Readback &light() noexcept { return *m_light_readback; }
    /// The scene, before the last pass, and the glow added to it, for Sonde's
    /// "render.scene" and "render.glow" (design 0026, D9).
    Readback &scene() noexcept { return *m_scene_readback; }
    Readback &glow() noexcept { return *m_glow_readback; }
    /// The kept flame image, at a texel a cell, for Sonde's "render.flames" (design 0027).
    Readback &flames() noexcept { return *m_flames_readback; }
    /// The medium image, at a texel a cell, for Sonde's "render.medium" (design 0031).
    Readback &medium() noexcept { return *m_medium_readback; }
    /// The clouds, blurred, at a texel a cell, for Sonde's "render.cloud" (design 0036).
    Readback &cloud() noexcept { return *m_cloud_readback; }
    /// The scene's size, in pixels, and the glow's, half that.
    int scene_wide() const noexcept { return m_target_w; }
    int scene_high() const noexcept { return m_target_h; }
    int glow_wide() const noexcept;
    int glow_high() const noexcept;
    /// How many levels the glow has, and the first that adds to it at this zoom.
    int glow_levels() const noexcept { return static_cast<int>(m_down.size()); }
    int glow_first() const noexcept { return m_glow_first; }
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
    void size_targets(int width, int height);
    void release_targets();
    void glow_passes(SDL_GPUCommandBuffer *commands, float scale);
    void keep_flames(SDL_GPUCommandBuffer *commands, float seconds);
    void blur_clouds(SDL_GPUCommandBuffer *commands);

    SDL_GPUDevice *m_device;
    SDL_GPUGraphicsPipeline *m_composite = nullptr;
    SDL_GPUGraphicsPipeline *m_down_pipeline = nullptr;
    SDL_GPUGraphicsPipeline *m_up_pipeline = nullptr;
    SDL_GPUGraphicsPipeline *m_post = nullptr;
    SDL_GPUGraphicsPipeline *m_keep = nullptr;
    SDL_GPUGraphicsPipeline *m_cloud_across = nullptr;
    SDL_GPUGraphicsPipeline *m_cloud_down = nullptr;
    SDL_GPUSampler *m_sampler = nullptr;
    SDL_GPUSampler *m_repeat = nullptr; ///< The backdrops' pictures repeat (design 0042, D6).
    std::vector<Backdrop> m_backdrop_defs; ///< As the world had them at the last upload.
    SDL_GPUTexture *m_texture = nullptr;
    SDL_GPUTexture *m_light = nullptr; ///< Four half floats a cell (design 0020, D8).
    SDL_GPUTexture *m_glow_cells = nullptr; ///< Four half floats a cell (design 0026, D2).
    SDL_GPUTexture *m_offsets = nullptr; ///< A byte a cell (design 0026, D8).
    SDL_GPUTexture *m_flame_cells = nullptr; ///< Four half floats a cell (design 0027, D1).
    SDL_GPUTexture *m_medium = nullptr; ///< Four half floats a cell (design 0031).
    SDL_GPUTexture *m_cloud = nullptr; ///< Four half floats a cell (design 0036).
    /// The cloud's blurs (design 0036, D1): across, its sum and its count; then down, the
    /// same, which the composite reads.
    std::array<SDL_GPUTexture *, 4> m_clouds{ };
    /// The kept flame image, two to swap: `m_kept_now` is this frame's. `m_kept_valid` is
    /// false until one is drawn, and after they are made anew; the previous image's origin
    /// and size, in cells.
    std::array<SDL_GPUTexture *, 2> m_kept{ };
    int m_kept_now = 0;
    bool m_kept_valid = false;
    int m_kept_x = 0;
    int m_kept_y = 0;
    int m_kept_w = 0;
    int m_kept_h = 0;
    // The targets, the window's size: the scene, the cells' glow, and the glow's levels,
    // each half the last, down and back up; and a black texel above the smallest.
    SDL_GPUTexture *m_scene = nullptr;
    SDL_GPUTexture *m_glow0 = nullptr;
    std::vector<SDL_GPUTexture *> m_down;
    std::vector<SDL_GPUTexture *> m_up;
    SDL_GPUTexture *m_black = nullptr;
    bool m_black_cleared = false;
    bool m_hide_backdrops = false; ///< Design 0042, D10.
    int m_target_w = 0;
    int m_target_h = 0;
    int m_glow_first = 1;
    int m_capacity_w = 0;
    int m_capacity_h = 0;
    SDL_GPUTransferBuffer *m_upload = nullptr;
    std::uint32_t m_upload_bytes = 0;
    std::vector<std::uint32_t> m_rgba;
    SDL_GPUTransferBuffer *m_light_upload = nullptr;
    std::uint32_t m_light_upload_bytes = 0;
    std::vector<std::uint16_t> m_halves;
    SDL_GPUTransferBuffer *m_glow_upload = nullptr;
    std::uint32_t m_glow_upload_bytes = 0;
    std::vector<std::uint16_t> m_glow_halves;
    SDL_GPUTransferBuffer *m_offsets_upload = nullptr;
    std::uint32_t m_offsets_upload_bytes = 0;
    std::vector<std::uint8_t> m_offset_codes;
    SDL_GPUTransferBuffer *m_flame_upload = nullptr;
    std::uint32_t m_flame_upload_bytes = 0;
    std::vector<std::uint16_t> m_flame_halves;
    SDL_GPUTransferBuffer *m_medium_upload = nullptr;
    std::uint32_t m_medium_upload_bytes = 0;
    std::uint32_t m_cloud_upload_bytes = 0;
    std::vector<std::uint16_t> m_medium_halves;
    SDL_GPUTransferBuffer *m_cloud_upload = nullptr;
    std::vector<std::uint16_t> m_cloud_halves;
    std::vector<std::uint8_t> m_relief;
    int m_rect_x = 0; ///< The cell image's origin in the world.
    int m_rect_y = 0;
    int m_rect_w = 0;
    int m_rect_h = 0;
    std::unique_ptr<Readback> m_cells_readback;
    std::unique_ptr<Readback> m_light_readback;
    std::unique_ptr<Readback> m_scene_readback;
    std::unique_ptr<Readback> m_glow_readback;
    std::unique_ptr<Readback> m_flames_readback;
    std::unique_ptr<Readback> m_medium_readback;
    std::unique_ptr<Readback> m_cloud_readback;
    BackdropImages m_backdrops; ///< Design 0042, D5.
    MinimapRenderer m_minimap; ///< Design 0078.
};

} // namespace mote
