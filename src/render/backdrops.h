#pragma once

// The backdrops' pictures (design 0042, D5): loaded from PNG files in the scripts folder
// with SDL's own loader, kept as textures by path, and loaded again after a reload.

#include <mote/world.h>

#include <SDL3/SDL_gpu.h>

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace mote {

/// What became of a backdrop's picture, for Sonde's `backdrops` (design 0042, D10).
struct BackdropImage
{
    std::string image;
    int width = 0; ///< Pixels; 0 when it didn't load.
    int height = 0;
    std::string error; ///< Why it didn't load; empty when it did.
};

class BackdropImages
{
public:
    explicit BackdropImages(SDL_GPUDevice *device) : m_device(device) { }
    ~BackdropImages();
    BackdropImages(const BackdropImages &) = delete;
    BackdropImages &operator=(const BackdropImages &) = delete;

    /// Where the pictures' paths start: the scripts folder.
    void set_folder(std::filesystem::path folder) { m_folder = std::move(folder); }
    /// Loads, in `copy`, the pictures of `backdrops` not loaded yet, and lets go of those
    /// no longer named.
    void sync(SDL_GPUCopyPass *copy, const std::vector<Backdrop> &backdrops);
    /// Forgets every picture, so the next sync() loads them again (after a reload).
    void forget();
    /// The texture of a backdrop's picture and its size, or null if it didn't load.
    struct Texture
    {
        SDL_GPUTexture *texture = nullptr;
        int width = 0;
        int height = 0;
    };
    Texture texture(const std::string &image) const;
    /// What became of each backdrop's picture, in the order of the last sync().
    const std::vector<BackdropImage> &status() const noexcept { return m_status; }

private:
    struct Loaded
    {
        SDL_GPUTexture *texture = nullptr;
        BackdropImage status;
    };
    Loaded load(SDL_GPUCopyPass *copy, const std::string &image) const;

    SDL_GPUDevice *m_device;
    std::filesystem::path m_folder;
    std::map<std::string, Loaded, std::less<>> m_loaded;
    std::vector<BackdropImage> m_status;
};

} // namespace mote
