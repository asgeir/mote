#include <mote/input.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>
#include <stdexcept>
#include <utility>

namespace mote {

namespace {

// Names as in a binding: SDL's, in lower case, without SDL_GAMEPAD_BUTTON_ (D5).
constexpr std::array pad_buttons = {
    "south",          "east",          "west",         "north",         "back",
    "guide",          "start",         "left_stick",   "right_stick",   "left_shoulder",
    "right_shoulder", "dpad_up",       "dpad_down",    "dpad_left",     "dpad_right",
    "misc1",          "right_paddle1", "left_paddle1", "right_paddle2", "left_paddle2",
    "touchpad",       "misc2",         "misc3",        "misc4",         "misc5",
    "misc6",
};
constexpr std::array pad_axes = { "left_x",  "left_y",       "right_x",
                                  "right_y", "left_trigger", "right_trigger" };
constexpr std::array mouse_buttons = { "left", "middle", "right", "x1", "x2" };

template <std::size_t N>
bool one_of(const std::array<const char *, N> &names, std::string_view name)
{
    return std::ranges::any_of(names, [&](const char *n) { return name == n; });
}

/// A binding, read (D5).
struct Binding
{
    std::string control; ///< "key:A", "mouse:left", "pad:south", "pad:left_x": no sign.
    int sign = 0; ///< -1 or 1 for a trailing - or +; 0 for none.
    bool analog = false; ///< A gamepad's axis.
};

bool parse(std::string_view text, Binding &out, std::string *why)
{
    const auto fail = [&](std::string reason) {
        if (why != nullptr)
            *why = std::move(reason);
        return false;
    };
    const std::size_t colon = text.find(':');
    if (colon == std::string_view::npos) {
        return fail(R"(a binding is a device and a control, as "key:Space", "mouse:left" or )"
                    R"("pad:south")");
    }
    const std::string_view device = text.substr(0, colon);
    std::string_view control = text.substr(colon + 1);
    int sign = 0;
    // "key:-" and "key:+" are keys, not signs.
    if (control.size() > 1 && (control.back() == '-' || control.back() == '+')) {
        sign = control.back() == '-' ? -1 : 1;
        control.remove_suffix(1);
    }
    bool analog = false;
    std::string name(control);
    if (device == "key") {
        const SDL_Keycode key = control.empty() ? SDLK_UNKNOWN : SDL_GetKeyFromName(name.c_str());
        if (key == SDLK_UNKNOWN)
            return fail("SDL has no key \"" + name + "\"");
        // SDL finds a name in any case, but names the key it sends in one: "space" is
        // "Space". Kept as SDL names it, or it would never match.
        name = SDL_GetKeyName(key);
    } else if (device == "mouse") {
        if (!one_of(mouse_buttons, control))
            return fail("a mouse button is left, middle, right, x1 or x2");
    } else if (device == "pad") {
        analog = one_of(pad_axes, control);
        if (!analog && !one_of(pad_buttons, control)) {
            return fail("a gamepad has no \"" + std::string(control)
                        + "\": its buttons are south, east, west, north, dpad_left and the "
                          "like, its axes left_x, left_y, right_x, right_y, left_trigger "
                          "and right_trigger");
        }
    } else {
        return fail("the device is key, mouse or pad, not \"" + std::string(device) + "\"");
    }
    out.control = std::string(device) + ":" + name;
    out.sign = sign;
    out.analog = analog;
    return true;
}

bool valid_name(std::string_view name)
{
    return !name.empty() && std::ranges::all_of(name, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                || c == '_';
    });
}

/// Past the dead zone, scaled so that its edge is 0 (D3).
float past(float magnitude, float dead_zone)
{
    if (magnitude <= dead_zone)
        return 0;
    return std::min(1.0f, (magnitude - dead_zone) / (1.0f - dead_zone));
}

std::string mouse_name(int button)
{
    if (button < 1 || std::cmp_greater(button, mouse_buttons.size()))
        return { };
    return std::string("mouse:") + mouse_buttons[static_cast<std::size_t>(button - 1)];
}

} // namespace

struct Input::Impl
{
    struct Action
    {
        std::string name;
        ActionDef def;
        std::vector<Binding> bindings;
        bool down = false;
        bool pressed = false;
        bool released = false;
        float value = 0;
    };

    struct Pad
    {
        std::string name;
        std::map<std::string, bool> buttons; ///< By control, "pad:south".
        std::map<std::string, float> axes; ///< By control, "pad:left_x".
    };

    struct Held
    {
        float value = 0;
        int ticks = 0;
    };

    std::vector<Action> actions;
    std::map<std::string, bool> keys; ///< Keys and mouse buttons, by control.
    std::map<std::uint32_t, Pad> pads;
    std::set<std::string> went_down; ///< Controls that went down since the last take().
    std::set<std::string> went_up;
    std::map<std::string, Held> held; ///< By action (D9).
    bool listening = false;
    std::optional<std::string> heard;
    std::optional<Pointer> pointing; ///< As the loop last said (design 0058, D3).
    std::optional<Pointer> pointer; ///< As the last take() found it.

    template <typename Self>
    static auto &find(Self &self, std::string_view name)
    {
        for (auto &a : self.actions) {
            if (a.name == name)
                return a;
        }
        std::string problem = "no action \"";
        problem.append(name).append("\"");
        throw std::invalid_argument(problem);
    }
    Action &action(std::string_view name) { return find(*this, name); }
    const Action &action(std::string_view name) const { return find(*this, name); }

    static std::vector<Binding> read(const std::vector<std::string> &texts, std::string_view action)
    {
        std::vector<Binding> out;
        out.reserve(texts.size());
        for (const std::string &text : texts) {
            Binding b;
            std::string why;
            if (!parse(text, b, &why)) {
                std::string problem = "action \"";
                problem.append(action).append("\": \"").append(text).append("\": ").append(why);
                throw std::invalid_argument(problem);
            }
            out.push_back(std::move(b));
        }
        return out;
    }

    /// Takes the input for a rebinding instead of letting it through (D7).
    bool heard_it(std::string binding)
    {
        if (!listening || heard)
            return false;
        heard = std::move(binding);
        return true;
    }

    void set(std::map<std::string, bool> &states, const std::string &control, bool now)
    {
        bool &was = states[control];
        if (now && !was)
            went_down.insert(control);
        if (!now && was)
            went_up.insert(control);
        was = now;
    }

    bool digital(const std::string &control) const
    {
        if (control.starts_with("pad:")) {
            return std::ranges::any_of(pads, [&](const auto &p) {
                const auto it = p.second.buttons.find(control);
                return it != p.second.buttons.end() && it->second;
            });
        }
        const auto it = keys.find(control);
        return it != keys.end() && it->second;
    }

    /// The axis with the largest magnitude across the pads (D6).
    float analog(const std::string &control) const
    {
        float best = 0;
        for (const auto &[id, pad] : pads) {
            const auto it = pad.axes.find(control);
            if (it != pad.axes.end() && std::fabs(it->second) > std::fabs(best))
                best = it->second;
        }
        return best;
    }

    /// A binding's part, signed: a key down is 1, or -1 on the negative side; an axis is
    /// past the dead zone (D3).
    float part(const Binding &b, float dead_zone) const
    {
        if (!b.analog) {
            const float on = digital(b.control) ? 1.0f : 0.0f;
            return b.sign < 0 ? -on : on;
        }
        const float v = analog(b.control);
        if (b.sign == 0)
            return std::copysign(past(std::fabs(v), dead_zone), v);
        const float half = b.sign < 0 ? std::max(0.0f, -v) : std::max(0.0f, v);
        return static_cast<float>(b.sign) * past(half, dead_zone);
    }

    void take(Action &a)
    {
        float positive = 0;
        float negative = 0;
        bool tapped_down = false;
        bool tapped_up = false;
        for (const Binding &b : a.bindings) {
            const float p = part(b, a.def.dead_zone);
            positive = std::max(positive, p);
            negative = std::max(negative, -p);
            if (!b.analog) {
                tapped_down = tapped_down || went_down.contains(b.control);
                tapped_up = tapped_up || went_up.contains(b.control);
            }
        }
        if (const auto it = held.find(a.name); it != held.end()) {
            positive = std::max(positive, it->second.value);
            negative = std::max(negative, -it->second.value);
        }
        const float strongest = std::max(positive, negative) > 0 ? 1.0f : 0.0f;
        const float value = a.def.axis ? positive - negative : strongest;
        const bool was = a.down;
        const bool now = value != 0;
        // A press and release between two ticks still count (D4), and so does a release
        // and press again.
        const bool again = was && now && tapped_up && tapped_down;
        a.pressed = (!was && (now || tapped_down)) || again;
        a.released = (was && !now) || (!was && !now && tapped_down) || again;
        a.down = now;
        a.value = value;
    }
};

Input::Input() : d(std::make_unique<Impl>()) { }

Input::~Input() = default;

void Input::define(const std::string &name, ActionDef def)
{
    if (!valid_name(name)) {
        throw std::invalid_argument("\"" + name
                                    + "\" isn't an action's name: letters, digits and _");
    }
    if (!std::isfinite(def.dead_zone) || def.dead_zone < 0 || def.dead_zone >= 1) {
        throw std::invalid_argument("action \"" + name
                                    + "\": dead_zone must be 0 or more, below 1");
    }
    std::vector<Binding> bindings = Impl::read(def.bind, name);
    Impl::Action a{ .name = name, .def = std::move(def), .bindings = std::move(bindings) };
    for (Impl::Action &old : d->actions) {
        if (old.name == name) {
            old = std::move(a);
            return;
        }
    }
    d->actions.push_back(std::move(a));
}

bool Input::defined(std::string_view name) const
{
    return std::ranges::any_of(d->actions, [&](const Impl::Action &a) { return a.name == name; });
}

std::vector<std::string> Input::actions() const
{
    std::vector<std::string> out;
    out.reserve(d->actions.size());
    for (const Impl::Action &a : d->actions)
        out.push_back(a.name);
    return out;
}

void Input::bind(std::string_view name, std::vector<std::string> bindings)
{
    Impl::Action &a = d->action(name);
    a.bindings = Impl::read(bindings, name);
    a.def.bind = std::move(bindings);
}

std::vector<std::string> Input::bindings(std::string_view name) const
{
    return d->action(name).def.bind;
}

bool Input::down(std::string_view name) const
{
    return d->action(name).down;
}

bool Input::pressed(std::string_view name) const
{
    return d->action(name).pressed;
}

bool Input::released(std::string_view name) const
{
    return d->action(name).released;
}

float Input::value(std::string_view name) const
{
    return d->action(name).value;
}

std::optional<std::string> Input::listen()
{
    if (d->heard) {
        std::optional<std::string> out = std::move(d->heard);
        d->heard.reset();
        d->listening = false;
        return out;
    }
    d->listening = true;
    return std::nullopt;
}

void Input::stop_listening()
{
    d->listening = false;
    d->heard.reset();
}

std::vector<std::string> Input::pads() const
{
    std::vector<std::string> out;
    out.reserve(d->pads.size());
    for (const auto &[id, pad] : d->pads)
        out.push_back(pad.name);
    return out;
}

void Input::key(std::string_view name, bool down)
{
    const std::string control = "key:" + std::string(name);
    if (down && d->heard_it(control))
        return;
    d->set(d->keys, control, down);
}

void Input::mouse(int button, bool down)
{
    const std::string control = mouse_name(button);
    if (control.empty())
        return;
    if (down && d->heard_it(control))
        return;
    d->set(d->keys, control, down);
}

void Input::pad_added(std::uint32_t id, std::string name)
{
    d->pads[id].name = std::move(name);
}

void Input::pad_removed(std::uint32_t id)
{
    const auto it = d->pads.find(id);
    if (it == d->pads.end())
        return;
    for (auto &[control, down] : it->second.buttons) {
        if (down)
            d->went_up.insert(control);
    }
    d->pads.erase(it);
}

void Input::pad_button(std::uint32_t id, std::string_view button, bool down)
{
    const std::string control = "pad:" + std::string(button);
    if (down && d->heard_it(control))
        return;
    d->set(d->pads[id].buttons, control, down);
}

void Input::pad_axis(std::uint32_t id, std::string_view axis, float value)
{
    const std::string control = "pad:" + std::string(axis);
    float &now = d->pads[id].axes[control];
    // Past a half, newly, is a press for listening (D7).
    if (std::fabs(value) > 0.5f && std::fabs(now) <= 0.5f
        && d->heard_it(control + (value < 0 ? "-" : "+"))) {
        return;
    }
    now = std::clamp(value, -1.0f, 1.0f);
}

void Input::hold(std::string_view name, float value, int ticks)
{
    const Impl::Action &a = d->action(name);
    if (ticks <= 0) {
        d->held.erase(a.name);
        return;
    }
    d->held[a.name] = Impl::Held{ .value = std::clamp(value, -1.0f, 1.0f), .ticks = ticks };
}

std::optional<Pointer> Input::pointer() const
{
    return d->pointer;
}

void Input::point(std::optional<Pointer> at)
{
    d->pointing = at;
}

void Input::take()
{
    d->pointer = d->pointing;
    for (Impl::Action &a : d->actions) {
        d->take(a);
    }
    d->went_down.clear();
    d->went_up.clear();
    for (auto it = d->held.begin(); it != d->held.end();) {
        if (--it->second.ticks <= 0) {
            it = d->held.erase(it);
        } else {
            ++it;
        }
    }
}

std::vector<Input::State> Input::states() const
{
    std::vector<State> out;
    out.reserve(d->actions.size());
    for (const Impl::Action &a : d->actions) {
        out.push_back(State{ .name = a.name,
                             .axis = a.def.axis,
                             .bindings = a.def.bind,
                             .down = a.down,
                             .value = a.value });
    }
    return out;
}

bool Input::readable(std::string_view binding, std::string *why)
{
    Binding b;
    return parse(binding, b, why);
}

} // namespace mote
