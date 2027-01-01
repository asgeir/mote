#include "introspection/reported.h"

#if MOTE_WITH_SONDE

#  include <SDL3/SDL.h>

#  include <algorithm>
#  include <string>

namespace mote {

namespace {

using Kind = Sonde::InputEvent::Kind;

/// SDL's name for a key, as Sonde names it. On macOS SDL calls Alt and GUI "Option" and
/// "Command" (SDL_cocoakeyboard.m); Sonde's names are SDL's own elsewhere.
std::string key_name(SDL_Keycode key)
{
    switch (key) {
    case SDLK_LALT:
        return "Left Alt";
    case SDLK_RALT:
        return "Right Alt";
    case SDLK_LGUI:
        return "Left GUI";
    case SDLK_RGUI:
        return "Right GUI";
    default:
        return SDL_GetKeyName(key);
    }
}

void set_modifiers(Sonde::InputEvent &out, SDL_Keymod mod)
{
    out.shift = (mod & SDL_KMOD_SHIFT) != 0;
    out.control = (mod & SDL_KMOD_CTRL) != 0;
    out.alt = (mod & SDL_KMOD_ALT) != 0;
    out.meta = (mod & SDL_KMOD_GUI) != 0;
}

} // namespace

std::optional<Sonde::InputEvent> reported(const SDL_Event &event)
{
    Sonde::InputEvent out;
    switch (event.type) {
    case SDL_EVENT_MOUSE_MOTION:
        out.kind = Kind::Move;
        out.x = event.motion.x;
        out.y = event.motion.y;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        out.kind = event.button.down ? Kind::Press : Kind::Release;
        out.button = event.button.button;
        out.clicks = event.button.clicks;
        out.x = event.button.x;
        out.y = event.button.y;
        set_modifiers(out, SDL_GetModState());
        break;
    case SDL_EVENT_MOUSE_WHEEL: {
        const double flip = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -1 : 1;
        out.kind = Kind::Wheel;
        out.deltaX = flip * event.wheel.x;
        out.deltaY = flip * event.wheel.y;
        out.x = event.wheel.mouse_x;
        out.y = event.wheel.mouse_y;
        set_modifiers(out, SDL_GetModState());
        break;
    }
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        if (event.key.repeat)
            return std::nullopt;
        out.kind = event.key.down ? Kind::KeyDown : Kind::KeyUp;
        out.key = key_name(event.key.key);
        if (out.key.empty())
            return std::nullopt;
        set_modifiers(out, event.key.mod);
        break;
    case SDL_EVENT_TEXT_INPUT:
        out.kind = Kind::Text;
        out.text = event.text.text;
        break;
    case SDL_EVENT_GAMEPAD_ADDED:
        out.kind = Kind::GamepadAdded;
        break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        out.kind = Kind::GamepadRemoved;
        break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP: {
        const char *name =
                SDL_GetGamepadStringForButton(static_cast<SDL_GamepadButton>(event.gbutton.button));
        if (name == nullptr)
            return std::nullopt;
        out.kind = event.gbutton.down ? Kind::GamepadDown : Kind::GamepadUp;
        out.gamepadControl = name;
        break;
    }
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
        const auto axis = static_cast<SDL_GamepadAxis>(event.gaxis.axis);
        const char *name = SDL_GetGamepadStringForAxis(axis);
        if (name == nullptr)
            return std::nullopt;
        out.kind = Kind::GamepadAxis;
        out.gamepadControl = name;
        // A stick from -32768 to 32767, a trigger from 0 to 32767 (SDL_gamepad.h).
        const double lowest =
                axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER
                ? 0.0
                : -1.0;
        out.value = std::clamp(event.gaxis.value / 32767.0, lowest, 1.0);
        break;
    }
    default:
        return std::nullopt;
    }
    return out;
}

} // namespace mote

#endif
