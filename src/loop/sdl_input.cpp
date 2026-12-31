#include "loop/sdl_input.h"

#include "loop/point_to_cell.h"

#include <mote/input.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cstdio>
#include <map>
#include <optional>
#include <string>
#include <utility>

namespace mote {

namespace {

// As SDL orders them, by the names a binding gives them (design 0045, D5).
constexpr std::array<const char *, SDL_GAMEPAD_BUTTON_COUNT> button_names = {
    "south",          "east",          "west",         "north",         "back",
    "guide",          "start",         "left_stick",   "right_stick",   "left_shoulder",
    "right_shoulder", "dpad_up",       "dpad_down",    "dpad_left",     "dpad_right",
    "misc1",          "right_paddle1", "left_paddle1", "right_paddle2", "left_paddle2",
    "touchpad",       "misc2",         "misc3",        "misc4",         "misc5",
    "misc6",
};
static_assert(SDL_GAMEPAD_BUTTON_SOUTH == 0 && SDL_GAMEPAD_BUTTON_DPAD_LEFT == 13
              && SDL_GAMEPAD_BUTTON_TOUCHPAD == 20 && SDL_GAMEPAD_BUTTON_MISC6 == 25);

constexpr std::array<const char *, SDL_GAMEPAD_AXIS_COUNT> axis_names = {
    "left_x", "left_y", "right_x", "right_y", "left_trigger", "right_trigger",
};
static_assert(SDL_GAMEPAD_AXIS_LEFTX == 0 && SDL_GAMEPAD_AXIS_RIGHT_TRIGGER == 5);

} // namespace

struct SdlInput::Impl
{
    explicit Impl(Input &to) : input(to) { }

    Input &input;
    bool started = false;
    std::map<SDL_JoystickID, SDL_Gamepad *> pads;
    // Where the mouse is in the window, in points, from its motion, over a panel or not:
    // Sonde's moves come the same way. None once it has left the window.
    std::optional<std::pair<float, float>> mouse;
};

SdlInput::SdlInput(Input &input, const std::filesystem::path &folder)
    : d(std::make_unique<Impl>(input))
{
    d->started = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
    if (!d->started) {
        (void)std::fprintf(stderr, "mote: no gamepads: %s\n", SDL_GetError());
        return;
    }
    std::error_code error;
    const std::filesystem::path db = folder / "gamecontrollerdb.txt";
    if (!folder.empty() && std::filesystem::is_regular_file(db, error)
        && SDL_AddGamepadMappingsFromFile(db.string().c_str()) < 0) {
        (void)std::fprintf(stderr, "mote: %s: %s\n", db.string().c_str(), SDL_GetError());
    }
}

SdlInput::~SdlInput()
{
    for (const auto &[id, pad] : d->pads)
        SDL_CloseGamepad(pad);
    if (d->started)
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
}

void SdlInput::point(const PointToCell &mapping)
{
    if (!d->mouse) {
        d->input.point(std::nullopt);
        return;
    }
    Pointer at;
    mapping.map(d->mouse->first, d->mouse->second, at.x, at.y);
    d->input.point(at);
}

void SdlInput::handle(const SDL_Event &event, bool panel_has_keyboard, bool panel_has_mouse)
{
    Input &input = d->input;
    if (event.type == SDL_EVENT_MOUSE_MOTION) {
        d->mouse = std::pair{ event.motion.x, event.motion.y };
    } else if (event.type == SDL_EVENT_WINDOW_MOUSE_LEAVE) {
        d->mouse.reset();
    }
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (event.key.repeat || (event.key.down && panel_has_keyboard))
            return;
        input.key(SDL_GetKeyName(event.key.key), event.key.down);
        return;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (event.button.down && panel_has_mouse)
            return;
        input.mouse(event.button.button, event.button.down);
        return;
    case SDL_EVENT_GAMEPAD_ADDED:
        if (SDL_Gamepad *pad = SDL_OpenGamepad(event.gdevice.which)) {
            d->pads[event.gdevice.which] = pad;
            const char *name = SDL_GetGamepadName(pad);
            input.pad_added(event.gdevice.which, name != nullptr ? name : "gamepad");
        }
        return;
    case SDL_EVENT_GAMEPAD_REMOVED:
        if (const auto it = d->pads.find(event.gdevice.which); it != d->pads.end()) {
            SDL_CloseGamepad(it->second);
            d->pads.erase(it);
        }
        input.pad_removed(event.gdevice.which);
        return;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
        if (event.gbutton.button < button_names.size()) {
            input.pad_button(event.gbutton.which, button_names[event.gbutton.button],
                             event.gbutton.down);
        }
        return;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:
        if (event.gaxis.axis < axis_names.size()) {
            // Sticks from -32768 to 32767, triggers from 0 to 32767.
            const float v =
                    std::clamp(static_cast<float>(event.gaxis.value) / 32767.0f, -1.0f, 1.0f);
            input.pad_axis(event.gaxis.which, axis_names[event.gaxis.axis], v);
        }
        return;
    default:
        return;
    }
}

} // namespace mote
