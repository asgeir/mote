#pragma once

// SDL's input handed to the actions (design 0045): keys, mouse buttons and gamepads, which
// it opens and closes as they come and go (D6).

#include <SDL3/SDL_events.h>

#include <filesystem>
#include <memory>

namespace mote {

class Input;
struct PointToCell;

class SdlInput
{
public:
    /// Starts SDL's gamepad subsystem, and adds the mappings in `folder`'s
    /// gamecontrollerdb.txt, if there is one (D6). `input` must outlive it.
    SdlInput(Input &input, const std::filesystem::path &folder);
    ~SdlInput();
    SdlInput(const SdlInput &) = delete;
    SdlInput &operator=(const SdlInput &) = delete;
    SdlInput(SdlInput &&) = delete;
    SdlInput &operator=(SdlInput &&) = delete;

    /// Hands `event` to the actions. A press while a panel has the keyboard or the mouse
    /// doesn't reach them; a release always does (D8).
    void handle(const SDL_Event &event, bool panel_has_keyboard, bool panel_has_mouse);
    /// Tells the actions the cell under the mouse, through `mapping`, this frame's camera,
    /// or that the mouse is off the window (design 0058, D3). Called each frame after the
    /// events, so that the cell follows the camera while the mouse is still.
    void point(const PointToCell &mapping);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace mote
