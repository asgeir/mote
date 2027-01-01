// The user's input as Sonde takes it (design 0065, D3): each kind of SDL event, mapped back
// to the Sonde::InputEvent the surface "window" would have taken. It reaches past the
// public API, into the engine's introspection, so it is a test program of its own, built
// only with Sonde.

#include "introspection/reported.h"

#include <SDL3/SDL.h>
#include <catch2/catch_test_macros.hpp>

using mote::reported;
using Kind = Sonde::InputEvent::Kind;

TEST_CASE("the pointer is reported in the window's points")
{
    SDL_Event e{ };
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.x = 12.5f;
    e.motion.y = 40;
    auto in = reported(e);
    REQUIRE(in);
    CHECK(in->kind == Kind::Move);
    CHECK(in->x == 12.5);
    CHECK(in->y == 40);

    e = { };
    e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.down = true;
    e.button.button = SDL_BUTTON_RIGHT;
    e.button.clicks = 2;
    e.button.x = 3;
    e.button.y = 4;
    in = reported(e);
    REQUIRE(in);
    CHECK(in->kind == Kind::Press);
    CHECK(in->button == 3);
    CHECK(in->clicks == 2);
    CHECK(in->x == 3);
    CHECK(in->y == 4);

    e.type = SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.down = false;
    in = reported(e);
    REQUIRE(in);
    CHECK(in->kind == Kind::Release);
}

TEST_CASE("the wheel is reported in notches, away from the user up, flipped or not")
{
    SDL_Event e{ };
    e.type = SDL_EVENT_MOUSE_WHEEL;
    e.wheel.x = 1;
    e.wheel.y = 2;
    e.wheel.mouse_x = 5;
    e.wheel.mouse_y = 6;
    e.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
    auto in = reported(e);
    REQUIRE(in);
    CHECK(in->kind == Kind::Wheel);
    CHECK(in->deltaX == 1);
    CHECK(in->deltaY == 2);
    CHECK(in->x == 5);
    CHECK(in->y == 6);

    e.wheel.direction = SDL_MOUSEWHEEL_FLIPPED;
    in = reported(e);
    REQUIRE(in);
    CHECK(in->deltaX == -1);
    CHECK(in->deltaY == -2);
}

TEST_CASE("a key is reported by SDL's name, with its modifiers, and its repeats aren't")
{
    SDL_Event e{ };
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.down = true;
    e.key.key = SDLK_S;
    e.key.mod = SDL_KMOD_LCTRL | SDL_KMOD_RSHIFT;
    auto in = reported(e);
    REQUIRE(in);
    CHECK(in->kind == Kind::KeyDown);
    CHECK(in->key == "S");
    CHECK(in->control);
    CHECK(in->shift);
    CHECK_FALSE(in->alt);
    CHECK_FALSE(in->meta);

    e.key.repeat = true;
    CHECK_FALSE(reported(e));

    e.type = SDL_EVENT_KEY_UP;
    e.key.down = false;
    e.key.repeat = false;
    e.key.key = SDLK_SPACE;
    in = reported(e);
    REQUIRE(in);
    CHECK(in->kind == Kind::KeyUp);
    CHECK(in->key == "Space");
}

TEST_CASE("Alt and GUI are named as Sonde names them, which SDL on macOS doesn't")
{
    SDL_Event e{ };
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.down = true;
    for (const auto &[key, name] :
         { std::pair{ SDLK_LALT, "Left Alt" }, std::pair{ SDLK_RALT, "Right Alt" },
           std::pair{ SDLK_LGUI, "Left GUI" }, std::pair{ SDLK_RGUI, "Right GUI" },
           std::pair{ SDLK_LCTRL, "Left Ctrl" } }) {
        e.key.key = key;
        const auto in = reported(e);
        REQUIRE(in);
        CHECK(in->key == name);
    }
}

TEST_CASE("text is reported as it was typed")
{
    SDL_Event e{ };
    e.type = SDL_EVENT_TEXT_INPUT;
    e.text.text = "hé";
    const auto in = reported(e);
    REQUIRE(in);
    CHECK(in->kind == Kind::Text);
    CHECK(in->text == "hé");
}

TEST_CASE("a gamepad is reported by SDL's names for its buttons and axes")
{
    SDL_Event e{ };
    e.type = SDL_EVENT_GAMEPAD_ADDED;
    auto in = reported(e);
    REQUIRE(in);
    CHECK(in->kind == Kind::GamepadAdded);
    CHECK(in->gamepad == 0);

    e.type = SDL_EVENT_GAMEPAD_REMOVED;
    in = reported(e);
    REQUIRE(in);
    CHECK(in->kind == Kind::GamepadRemoved);

    e = { };
    e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    e.gbutton.down = true;
    e.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
    in = reported(e);
    REQUIRE(in);
    CHECK(in->kind == Kind::GamepadDown);
    CHECK(in->gamepadControl == "a");

    e.type = SDL_EVENT_GAMEPAD_BUTTON_UP;
    e.gbutton.down = false;
    in = reported(e);
    REQUIRE(in);
    CHECK(in->kind == Kind::GamepadUp);
}

TEST_CASE("a stick is reported from -1 to 1, and a trigger from 0 to 1")
{
    SDL_Event e{ };
    e.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    e.gaxis.axis = SDL_GAMEPAD_AXIS_LEFTX;
    e.gaxis.value = -32768;
    auto in = reported(e);
    REQUIRE(in);
    CHECK(in->kind == Kind::GamepadAxis);
    CHECK(in->gamepadControl == "leftx");
    CHECK(in->value == -1);

    e.gaxis.value = 32767;
    in = reported(e);
    REQUIRE(in);
    CHECK(in->value == 1);

    e.gaxis.axis = SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
    e.gaxis.value = 0;
    in = reported(e);
    REQUIRE(in);
    CHECK(in->gamepadControl == "righttrigger");
    CHECK(in->value == 0);
}

TEST_CASE("what isn't input isn't reported")
{
    SDL_Event e{ };
    e.type = SDL_EVENT_WINDOW_RESIZED;
    CHECK_FALSE(reported(e));
}
