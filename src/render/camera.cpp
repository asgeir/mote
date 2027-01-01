// The camera (design 0019, D4 to D8): plain arithmetic over the world, once a frame.

#include <mote/camera.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mote {

namespace {

/// How fast the lead catches up with the target's velocity: a half-life in seconds.
constexpr float lead_smoothing = 0.25f;

/// The fraction of the way to close in `seconds` with a half-life `half_life`.
float closing(float seconds, float half_life) noexcept
{
    if (half_life <= 0)
        return 1.0f;
    return 1.0f - std::exp2(-seconds / half_life);
}

/// Smooth noise from -1 to 1 along x (gradient noise), one strand for each `strand`, the
/// same for the same arguments: shake and sway follow it rather than random jumps (D8).
float noise(std::uint32_t strand, double x) noexcept
{
    const auto gradient = [strand](std::int64_t i) {
        auto h = static_cast<std::uint32_t>(i) * 0x9e3779b1U ^ strand * 0x85ebca77U;
        h ^= h >> 15;
        h *= 0x2c1b3c6dU;
        h ^= h >> 12;
        h *= 0x297a2d39U;
        h ^= h >> 15;
        return static_cast<float>(h) / 2147483648.0f - 1.0f; // -1 to 1
    };
    const double floor = std::floor(x);
    const auto i = static_cast<std::int64_t>(floor);
    const auto f = static_cast<float>(x - floor);
    const float a = gradient(i) * f;
    const float b = gradient(i + 1) * (f - 1.0f);
    const float s = f * f * (3.0f - 2.0f * f);
    return std::clamp(2.0f * (a + (b - a) * s), -1.0f, 1.0f);
}

float radians(float degrees) noexcept
{
    return degrees * std::numbers::pi_v<float> / 180.0f;
}

} // namespace

float eased(Ease ease, float t) noexcept
{
    t = std::clamp(t, 0.0f, 1.0f);
    switch (ease) {
    case Ease::linear:
        return t;
    case Ease::in:
        return t * t * t;
    case Ease::out:
        return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
    case Ease::in_out:
        break;
    }
    if (t < 0.5f)
        return 4.0f * t * t * t;
    const float u = -2.0f * t + 2.0f;
    return 1.0f - u * u * u / 2.0f;
}

std::optional<Ease> ease_named(std::string_view name) noexcept
{
    if (name == "linear")
        return Ease::linear;
    if (name == "in")
        return Ease::in;
    if (name == "out")
        return Ease::out;
    if (name == "in_out")
        return Ease::in_out;
    return std::nullopt;
}

Vec View::cell_at(float px, float py, float pixels_wide, float pixels_high) const noexcept
{
    const float dx = (px - pixels_wide / 2) / scale;
    const float dy = (py - pixels_high / 2) / scale;
    const float c = std::cos(-angle);
    const float s = std::sin(-angle);
    return { centre.x + shake.x + dx * c - dy * s, centre.y + shake.y + dx * s + dy * c };
}

Vec View::pixel_at(float x, float y, float pixels_wide, float pixels_high) const noexcept
{
    const float dx = x - centre.x - shake.x;
    const float dy = y - centre.y - shake.y;
    const float c = std::cos(angle);
    const float s = std::sin(angle);
    return { pixels_wide / 2 + (dx * c - dy * s) * scale,
             pixels_high / 2 + (dx * s + dy * c) * scale };
}

void Camera::set_scale(float scale) noexcept
{
    m_zoom = Zoom::scale;
    m_scale = std::isfinite(scale) && scale > 0 ? scale : 1.0f;
    m_zoomed.reset();
}

void Camera::fit(float w, float h) noexcept
{
    m_zoom = Zoom::fit;
    m_zoom_size = { std::fmax(0.0f, w), std::fmax(0.0f, h) };
    m_zoomed.reset();
}

void Camera::fill(float w, float h) noexcept
{
    m_zoom = Zoom::fill;
    m_zoom_size = { std::fmax(0.0f, w), std::fmax(0.0f, h) };
    m_zoomed.reset();
}

void Camera::follow(Target target) noexcept
{
    m_follow = target;
    m_paused = false;
    m_shots.clear();
}

void Camera::stop_following() noexcept
{
    m_follow.reset();
}

void Camera::snap() noexcept
{
    m_snap = true;
}

void Camera::add(const Shot &shot)
{
    m_paused = true;
    if (m_shots.empty()) {
        m_shot_time = 0;
        m_shot_from = m_centre;
        m_shot_scale_from = m_view.scale;
    }
    m_shots.push_back(shot);
    // As set_scale: a scale that isn't above 0 would divide by 0 where the view is drawn.
    if (std::optional<float> &zoom = m_shots.back().zoom;
        zoom && (!std::isfinite(*zoom) || *zoom <= 0))
        zoom = 1.0f;
}

void Camera::stop_moves() noexcept
{
    m_shots.clear();
}

void Camera::shake(float amount) noexcept
{
    if (std::isfinite(amount))
        set_trauma(m_trauma + amount);
}

void Camera::set_trauma(float trauma) noexcept
{
    m_trauma = std::isfinite(trauma) ? std::clamp(trauma, 0.0f, 1.0f) : 0.0f;
}

void Camera::fade(Tint colour, float alpha, float seconds) noexcept
{
    m_fade.r = colour.r;
    m_fade.g = colour.g;
    m_fade.b = colour.b;
    m_fade_to = std::clamp(alpha, 0.0f, 1.0f);
    const float distance = std::fabs(m_fade_to - m_fade.a);
    m_fade_rate = seconds > 0 ? distance / seconds : INFINITY;
}

void Camera::flash(Tint colour, float seconds) noexcept
{
    m_flash = colour;
    if (m_flash.a <= 0)
        m_flash.a = 1;
    m_flash_rate = seconds > 0 ? m_flash.a / seconds : INFINITY;
}

namespace {

float between(float a, float b, float t) noexcept
{
    return a + (b - a) * t;
}

Colour between(const Colour &a, const Colour &b, float t) noexcept
{
    return { between(a.r, b.r, t), between(a.g, b.g, t), between(a.b, b.b, t) };
}

/// The look a fraction `t` of the way from `a` to `b`.
Look between(const Look &a, const Look &b, float t) noexcept
{
    Look l;
    l.exposure = between(a.exposure, b.exposure, t);
    l.glow = between(a.glow, b.glow, t);
    l.saturation = between(a.saturation, b.saturation, t);
    l.contrast = between(a.contrast, b.contrast, t);
    l.tint = between(a.tint, b.tint, t);
    l.vignette.strength = between(a.vignette.strength, b.vignette.strength, t);
    l.vignette.from = between(a.vignette.from, b.vignette.from, t);
    l.vignette.softness = between(a.vignette.softness, b.vignette.softness, t);
    l.vignette.colour = between(a.vignette.colour, b.vignette.colour, t);
    l.memory.dim = between(a.memory.dim, b.memory.dim, t);
    l.memory.grey = between(a.memory.grey, b.memory.grey, t);
    l.memory.tint = between(a.memory.tint, b.memory.tint, t);
    return l;
}

} // namespace

void Camera::look(const Look &to, float seconds) noexcept
{
    m_look_from = m_view.look;
    m_look_to = to;
    m_look_seconds = std::isfinite(seconds) ? std::fmax(0.0f, seconds) : 0.0f;
    m_look_time = 0;
    if (m_look_seconds == 0)
        m_view.look = to;
}

float Camera::wanted_scale(int pixels_wide, int pixels_high) const noexcept
{
    float scale = m_scale;
    if (m_zoomed) {
        scale = *m_zoomed;
    } else if (m_zoom != Zoom::scale) {
        const auto w = static_cast<float>(pixels_wide);
        const auto h = static_cast<float>(pixels_high);
        const float cw = m_zoom_size.x > 0 ? m_zoom_size.x : 1.0f;
        const float ch = m_zoom_size.y > 0 ? m_zoom_size.y : 1.0f;
        scale = m_zoom == Zoom::fit ? std::fmin(w / cw, h / ch) : std::fmax(w / cw, h / ch);
    }
    if (whole)
        scale = std::floor(scale);
    return std::clamp(scale, std::fmax(min_scale, 1e-3f), std::fmax(max_scale, min_scale));
}

std::optional<Vec> Camera::where(const Target &target, const World &world, Vec *velocity) const
{
    if (target.body == BodyId::none) {
        if (velocity != nullptr)
            *velocity = { };
        return target.point;
    }
    const auto body = world.body(target.body);
    if (!body)
        return std::nullopt;
    if (velocity != nullptr)
        *velocity = { body->vx, body->vy };
    return Vec{ body->x, body->y };
}

void Camera::run_shots(float seconds, const World &world, int pixels_wide, int pixels_high)
{
    float left = seconds;
    while (!m_shots.empty()) {
        const Shot &shot = m_shots.front();
        m_shot_time += left;
        const float t = shot.seconds > 0 ? m_shot_time / shot.seconds : 1.0f;
        const float e = eased(shot.ease, t);
        if (shot.pan) {
            if (const auto to = where(*shot.pan, world, nullptr)) {
                m_centre.x = m_shot_from.x + (to->x - m_shot_from.x) * e;
                m_centre.y = m_shot_from.y + (to->y - m_shot_from.y) * e;
            }
        }
        // Within the scales allowed, as wanted_scale keeps any other.
        const std::optional<float> zoom = shot.zoom
                ? std::optional(std::clamp(*shot.zoom, std::fmax(min_scale, 1e-3f),
                                           std::fmax(max_scale, min_scale)))
                : std::nullopt;
        if (zoom)
            m_view.scale = m_shot_scale_from + (*zoom - m_shot_scale_from) * e;
        if (t < 1.0f)
            return;
        // Done: the next shot starts from here, with what is left of the frame.
        left = shot.seconds > 0 ? m_shot_time - shot.seconds : 0;
        if (zoom)
            m_zoomed = zoom;
        m_shots.pop_front();
        m_shot_time = 0;
        m_shot_from = m_centre;
        m_shot_scale_from = m_shots.empty() ? 0 : wanted_scale(pixels_wide, pixels_high);
        if (m_zoomed)
            m_shot_scale_from = *m_zoomed;
    }
}

/// Following (D6): the lead, then the dead zone, then smoothing.
void Camera::chase(float seconds, const World &world, int pixels_wide, int pixels_high)
{
    if (!m_follow)
        return;
    Vec velocity;
    const auto at = where(*m_follow, world, &velocity);
    if (!at)
        return;
    const bool snap = m_snap || !m_started;
    const float k = snap ? 1.0f : closing(seconds, lead_smoothing);
    m_lead.x += (velocity.x * lead - m_lead.x) * k;
    m_lead.y += (velocity.y * lead - m_lead.y) * k;
    const Vec wanted{ at->x + offset.x + m_lead.x, at->y + offset.y + m_lead.y };
    // The dead zone: the camera moves only as far as keeps the target in it.
    const float half_w = dead_zone.width * static_cast<float>(pixels_wide) / m_view.scale / 2;
    const float half_h = dead_zone.height * static_cast<float>(pixels_high) / m_view.scale / 2;
    Vec goal = m_centre;
    const float dx = wanted.x - m_centre.x;
    const float dy = wanted.y - m_centre.y;
    if (snap) {
        goal = wanted;
    } else {
        if (std::fabs(dx) > half_w)
            goal.x = wanted.x - std::copysign(half_w, dx);
        if (std::fabs(dy) > half_h)
            goal.y = wanted.y - std::copysign(half_h, dy);
    }
    const float c = snap ? 1.0f : closing(seconds, smoothing);
    m_centre.x += (goal.x - m_centre.x) * c;
    m_centre.y += (goal.y - m_centre.y) * c;
}

const View &Camera::update(float seconds, const World &world, int pixels_wide, int pixels_high)
{
    seconds = std::isfinite(seconds) ? std::fmax(0.0f, seconds) : 0.0f;
    pixels_wide = std::max(1, pixels_wide);
    pixels_high = std::max(1, pixels_high);
    const auto world_w = static_cast<float>(world.width());
    const auto world_h = static_cast<float>(world.height());
    if (!m_started) {
        m_centre = { world_w / 2, world_h / 2 };
        m_view.scale = wanted_scale(pixels_wide, pixels_high);
    }

    // Zoom: fit and fill with no size fit the world.
    if (m_zoom != Zoom::scale && (m_zoom_size.x <= 0 || m_zoom_size.y <= 0))
        m_zoom_size = { world_w, world_h };
    const bool zooming = !m_shots.empty() && m_shots.front().zoom.has_value();
    if (!zooming)
        m_view.scale = wanted_scale(pixels_wide, pixels_high);

    if (!m_shots.empty()) {
        run_shots(seconds, world, pixels_wide, pixels_high);
    } else if (m_follow && !m_paused) {
        chase(seconds, world, pixels_wide, pixels_high);
    }
    m_snap = false;
    m_started = true;

    // Limits: the view stays within them, or is centred on them if it is bigger.
    m_view.size = { static_cast<float>(pixels_wide) / m_view.scale,
                    static_cast<float>(pixels_high) / m_view.scale };
    const Rect within = limits.value_or(Rect{ 0, 0, world_w, world_h });
    const auto keep = [](float centre, float half, float lo, float hi) {
        if (2 * half >= hi - lo)
            return (lo + hi) / 2;
        return std::clamp(centre, lo + half, hi - half);
    };
    m_centre.x = keep(m_centre.x, m_view.size.x / 2, within.x0, within.x1);
    m_centre.y = keep(m_centre.y, m_view.size.y / 2, within.y0, within.y1);
    m_view.centre = m_centre;

    effects(seconds);
    return m_view;
}

void Camera::effects(float seconds) noexcept
{
    m_clock += static_cast<double>(seconds);
    // Shake: trauma squared, along smooth noise; it decays (D8).
    const float strength = m_trauma * m_trauma;
    const double t = m_clock * static_cast<double>(shaking.frequency);
    Vec moved{ shaking.distance * strength * noise(1, t),
               shaking.distance * strength * noise(2, t) };
    float angle = radians(shaking.angle) * strength * noise(3, t);
    m_trauma = std::fmax(0.0f, m_trauma - shaking.decay * seconds);
    // Sway: slower, held.
    if (sway.period > 0 && (sway.distance != 0 || sway.angle != 0)) {
        const double u = m_clock / static_cast<double>(sway.period);
        moved.x += sway.distance * noise(4, u);
        moved.y += sway.distance * noise(5, u);
        angle += radians(sway.angle) * noise(6, u);
    }
    m_view.shake = moved;
    m_view.angle = angle;

    // The fade moves towards its alpha; a flash fades out over it.
    if (m_fade.a < m_fade_to) {
        m_fade.a = std::fmin(m_fade_to, m_fade.a + m_fade_rate * seconds);
    } else if (m_fade.a > m_fade_to) {
        m_fade.a = std::fmax(m_fade_to, m_fade.a - m_fade_rate * seconds);
    }
    Tint out = m_fade;
    if (m_flash.a > 0) {
        const float fa = m_flash.a;
        const float a = fa + m_fade.a * (1 - fa);
        if (a > 0) {
            out.r = (m_flash.r * fa + m_fade.r * m_fade.a * (1 - fa)) / a;
            out.g = (m_flash.g * fa + m_fade.g * m_fade.a * (1 - fa)) / a;
            out.b = (m_flash.b * fa + m_fade.b * m_fade.a * (1 - fa)) / a;
        }
        out.a = a;
        m_flash.a = std::fmax(0.0f, m_flash.a - m_flash_rate * seconds);
    }
    m_view.overlay = out;

    // The look eases to where it is going (design 0026, D9).
    if (m_look_time < m_look_seconds) {
        m_look_time = std::fmin(m_look_seconds, m_look_time + seconds);
        m_view.look = between(m_look_from, m_look_to, m_look_time / m_look_seconds);
    }
}

} // namespace mote
