#pragma once

// Input as actions (design 0045): the game names what the player can do, binds keys, mouse
// buttons and gamepads to each, and reads them at the start of each tick.

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mote {

/// An action, as a game defines it (D3, D5).
struct ActionDef
{
    /// An axis, from -1 to 1; otherwise a button.
    bool axis = false;
    /// Its bindings, as text: "key:Space", "mouse:left", "pad:south", "pad:left_x", with
    /// a trailing - or + for half an axis, or a side of an axis action (D5).
    std::vector<std::string> bind = { };
    /// How far a stick or trigger is pushed, 0 to 1, before it counts (D3).
    float dead_zone = 0.2f;
};

/// A place in the world, in cells: where the mouse points (design 0058, D3).
struct Pointer
{
    float x = 0;
    float y = 0;
};

/// The actions, the bindings and the gamepads (design 0045, D2). The loop hands it each
/// input as it comes; take() starts each tick. Everything runs on the loop's thread.
class Input
{
public:
    Input();
    ~Input();
    Input(const Input &) = delete;
    Input &operator=(const Input &) = delete;
    Input(Input &&) = delete;
    Input &operator=(Input &&) = delete;

    /// Defines the action `name`, or replaces it. Throws std::invalid_argument naming a
    /// binding it can't read, or a name that isn't letters, digits and _.
    void define(const std::string &name, ActionDef def);
    bool defined(std::string_view name) const;
    /// The actions' names, in order.
    std::vector<std::string> actions() const;
    /// Replaces an action's bindings (D7); throws as define() does, and for no such action.
    void bind(std::string_view name, std::vector<std::string> bindings);
    std::vector<std::string> bindings(std::string_view name) const;

    /// What the last take() found. Each throws std::invalid_argument for no such action.
    bool down(std::string_view name) const;
    bool pressed(std::string_view name) const;
    bool released(std::string_view name) const;
    /// An axis's value, -1 to 1; a button's is 0 or 1.
    float value(std::string_view name) const;

    /// The binding of the next key, button or axis pressed (an axis pushed past a half)
    /// since listening began, which no action sees; nullopt until there is one (D7). The
    /// first call begins listening, and a binding returned ends it. stop_listening() ends
    /// it with none.
    std::optional<std::string> listen();
    void stop_listening();

    /// The gamepads connected, by name (D6).
    std::vector<std::string> pads() const;

    /// The cell under the mouse at the last take(), through that frame's camera, or
    /// nullopt while the mouse isn't over the window (design 0058, D3).
    std::optional<Pointer> pointer() const;

    // What the loop hands it, as it comes (D4).
    /// A key, by SDL's name ("Space", "A").
    void key(std::string_view name, bool down);
    /// A mouse button: 1 left, 2 middle, 3 right, 4 and 5 the side buttons.
    void mouse(int button, bool down);
    void pad_added(std::uint32_t id, std::string name);
    /// Its buttons and axes are let go.
    void pad_removed(std::uint32_t id);
    /// A button by its name in a binding ("south", "dpad_left").
    void pad_button(std::uint32_t id, std::string_view button, bool down);
    /// An axis by its name in a binding ("left_x"): a stick -1 to 1, a trigger 0 to 1.
    void pad_axis(std::uint32_t id, std::string_view axis, float value);
    /// Where the mouse points now, in cells, or nullopt off the window: the loop says so
    /// each frame, as the camera moves (design 0058, D3). The next take() keeps it.
    void point(std::optional<Pointer> at);

    /// Holds an action at `value` (1 for a button) for the next `ticks` ticks, as a binding
    /// of its own: what Sonde's press and push do (D9). Throws for no such action.
    void hold(std::string_view name, float value, int ticks);

    /// Starts a tick (D4): takes what came since the last, and sets each action's down,
    /// pressed, released and value.
    void take();

    /// Each action as the last take() found it, for Sonde (D9).
    struct State
    {
        std::string name;
        bool axis = false;
        std::vector<std::string> bindings;
        bool down = false;
        float value = 0;
    };
    std::vector<State> states() const;

    /// Whether `binding` is one define() takes; the reason it isn't in `why`, if given.
    static bool readable(std::string_view binding, std::string *why = nullptr);

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace mote
