#pragma once

#include <mote/world.h>

#include <cstdint>
#include <deque>
#include <optional>
#include <string_view>

namespace mote {

/// A point or a size in cells.
struct Vec
{
    float x = 0;
    float y = 0;
};

/// A rectangle in cells: from (x0, y0) to (x1, y1).
struct Rect
{
    float x0 = 0;
    float y0 = 0;
    float x1 = 0;
    float y1 = 0;
};

/// How a scripted move eases in and out (design 0019, D7): cubic.
enum class Ease : std::uint8_t { linear, in, out, in_out };

/// "linear", "in", "out" or "in_out"; nullopt for anything else.
std::optional<Ease> ease_named(std::string_view name) noexcept;

/// The ease's curve at `t`, clamped to 0 to 1: how far along a move is (design 0019, D7),
/// and a sound's bus (design 0044, D4).
float eased(Ease ease, float t) noexcept;

/// What the camera looks at, or moves to: a body, or a point.
struct Target
{
    BodyId body = BodyId::none; ///< If not none, the body's centre; else `point`.
    Vec point = { };
};

/// One step of a scripted sequence (D7): a pan, a zoom or both at once, or a hold if
/// neither.
struct Shot
{
    std::optional<Target> pan = std::nullopt;
    std::optional<float> zoom = std::nullopt; ///< A scale, in pixels a cell.
    float seconds = 0;
    Ease ease = Ease::in_out;
};

/// Shake (D8): `trauma` from 0 to 1, which shake() adds to and which decays by `decay` a
/// second. The shake is trauma squared times `distance` (cells) and `angle` (degrees),
/// following smooth noise at `frequency` (a second).
struct Shaking
{
    float distance = 2.0f;
    float angle = 0.0f;
    float frequency = 12.0f;
    float decay = 1.0f;
};

/// Sway (D8): a slow drift, held until set back to 0, for drunkenness or madness.
struct Sway
{
    float distance = 0.0f; ///< Cells.
    float angle = 0.0f; ///< Degrees.
    float period = 4.0f; ///< Seconds.
};

/// A dead zone (D6): the part of the view, as fractions of its width and height, in the
/// middle, in which the target moves without moving the camera.
struct DeadZone
{
    float width = 0.0f;
    float height = 0.0f;
};

/// A colour with an alpha, each from 0 to 1.
struct Tint
{
    float r = 0;
    float g = 0;
    float b = 0;
    float a = 0;
};

/// A darkening towards the screen's edges (design 0026, D6).
struct Vignette
{
    float strength = 0; ///< 0 for none, to 1, its colour at the corners.
    float from = 0.6f; ///< Where it starts, from the centre (0) to a corner (1).
    float softness = 0.4f; ///< How far it takes to reach its strength.
    Colour colour = { 0, 0, 0 };
};

/// How remembered cells are drawn (design 0026, D7; design 0020, D8).
struct Memory
{
    float dim = 0.35f; ///< Their light, times this.
    float grey = 0.6f; ///< From their colour (0) to grey (1).
    Colour tint = { 1, 1, 1 };
};

/// How the picture is finished, after the composite (design 0026, D5, D6, D7).
struct Look
{
    float exposure = 1; ///< The light times this, before the tone curve.
    float glow = 1; ///< The glow's strength; 0 for none.
    float saturation = 1; ///< 0 for grey.
    float contrast = 1; ///< Round the middle grey.
    Colour tint = { 1, 1, 1 }; ///< The picture times this.
    Vignette vignette = { };
    Memory memory = { };
};

/// What the camera shows this frame: what the renderer draws, and input maps through.
struct View
{
    Vec centre = { }; ///< Where it looks, in cells, before shake and sway.
    float scale = 1; ///< Screen pixels a cell.
    Vec size = { }; ///< The view's width and height, in cells.
    Vec shake = { }; ///< Shake and sway's offset, in cells.
    float angle = 0; ///< Shake and sway's turn, in radians, clockwise on screen.
    Tint overlay = { }; ///< A fade's or flash's colour over the view.
    Look look = { }; ///< How the picture is finished (design 0026).

    /// The cell at the window's pixel (px, py), through the shake and the turn.
    Vec cell_at(float px, float py, float pixels_wide, float pixels_high) const noexcept;
    /// The window's pixel at cell position (x, y): cell_at() turned round.
    Vec pixel_at(float x, float y, float pixels_wide, float pixels_high) const noexcept;
};

/// The camera (design 0019): what part of the world the window shows, and how it moves.
/// Plain arithmetic, with no GPU and no window, so tests drive it with update(). It
/// belongs to the Simulation, and moves once a frame, not a tick (D4). Lua reaches it as
/// `camera`, Sonde as the object `camera`.
class Camera
{
public:
    // Zoom (D5).
    /// That many screen pixels a cell.
    void set_scale(float scale) noexcept;
    /// The largest scale that shows at least w × h cells.
    void fit(float w, float h) noexcept;
    /// The smallest scale that fills the window with at most w × h cells.
    void fill(float w, float h) noexcept;
    bool whole = true; ///< Round the scale down to a whole number.
    float min_scale = 1.0f;
    float max_scale = 64.0f;

    // Following (D6).
    /// Follows `target` from where the camera is, smoothly; cancels scripted moves.
    void follow(Target target) noexcept;
    void stop_following() noexcept;
    std::optional<Target> following() const noexcept { return m_follow; }
    Vec offset = { }; ///< Cells, added to the target's centre.
    float lead = 0.0f; ///< Seconds of the target's velocity to look ahead by.
    DeadZone dead_zone = { };
    float smoothing = 0.15f; ///< A half-life in seconds; 0 snaps.
    std::optional<Rect> limits = std::nullopt; ///< The view stays within; none: the world.
    /// Jumps to where it is going: no smoothing this frame, and the lead starts afresh.
    void snap() noexcept;

    // Scripted moves (D7).
    /// Adds a shot to the queue; following pauses while the queue runs, and stays paused
    /// after it, until follow() (D7).
    void add(const Shot &shot);
    void stop_moves() noexcept;
    bool busy() const noexcept { return !m_shots.empty(); }

    // Shake, sway, fades and flashes (D8).
    Shaking shaking = { };
    Sway sway = { };
    void shake(float amount) noexcept; ///< Adds to the trauma, up to 1.
    float trauma() const noexcept { return m_trauma; }
    void set_trauma(float trauma) noexcept;
    /// Moves the overlay towards `colour` at alpha `alpha` over `seconds`, and holds it.
    void fade(Tint colour, float alpha, float seconds) noexcept;
    /// The overlay at `colour`'s alpha at once, fading out over `seconds`.
    void flash(Tint colour, float seconds) noexcept;

    // The look (design 0026, D9).
    /// Eases every part of the look, from what it is now, to `to` over `seconds`.
    void look(const Look &to, float seconds) noexcept;
    /// The look now.
    const Look &look() const noexcept { return m_view.look; }
    /// The look it is easing to, or is at.
    const Look &look_to() const noexcept { return m_look_to; }

    /// Moves the camera by `seconds`, for a window `pixels_wide` × `pixels_high`, over
    /// `world`, and returns the view.
    const View &update(float seconds, const World &world, int pixels_wide, int pixels_high);
    /// The view the last update() gave.
    const View &view() const noexcept { return m_view; }

private:
    enum class Zoom : std::uint8_t { scale, fit, fill };
    float wanted_scale(int pixels_wide, int pixels_high) const noexcept;
    std::optional<Vec> where(const Target &target, const World &world, Vec *velocity) const;
    void run_shots(float seconds, const World &world, int pixels_wide, int pixels_high);
    void chase(float seconds, const World &world, int pixels_wide, int pixels_high);
    void effects(float seconds) noexcept;

    Zoom m_zoom = Zoom::fit;
    Vec m_zoom_size = { 0, 0 }; ///< For fit and fill; 0 × 0 fits the world.
    float m_scale = 1.0f;
    std::optional<float> m_zoomed; ///< A scale a zoom left, until set otherwise.

    std::optional<Target> m_follow;
    bool m_paused = false; ///< Following, paused by shots until follow().
    Vec m_centre = { };
    Vec m_lead = { };
    bool m_started = false; ///< Has a position: the first update snaps.
    bool m_snap = true;

    std::deque<Shot> m_shots;
    float m_shot_time = 0;
    Vec m_shot_from = { };
    float m_shot_scale_from = 0;

    float m_trauma = 0;
    double m_clock = 0;
    Tint m_fade = { }; ///< The fade's colour and alpha now.
    float m_fade_to = 0; ///< The alpha it moves towards.
    float m_fade_rate = 0; ///< Alpha a second.
    Tint m_flash = { };
    float m_flash_rate = 0; ///< Alpha a second, falling.

    Look m_look_from = { };
    Look m_look_to = { };
    float m_look_seconds = 0;
    float m_look_time = 0;

    View m_view;
};

} // namespace mote
