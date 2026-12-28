// The wind (design 0025, D5): a coarse grid of air round the view, that the breeze sets
// going, walls stop and heat lifts. It moves the visual particles only (D6).

#include "world/world_impl.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace mote {

namespace {

constexpr int square = detail::wind_square;
constexpr float half_square = 0.5f * square;
constexpr int chunk_size = World::chunk_size;
static_assert(chunk_size % square == 0, "a square is in one chunk");
constexpr int margin = 16; ///< Squares round the view.
constexpr float mixing = 0.2f; ///< Of the way to its neighbours' mean, a tick.
constexpr float settle = 0.02f; ///< Of the way back to the breeze, a tick.
constexpr float heat_lift = 0.5f; ///< Cells a second a tick, for a square all of heat 1.
constexpr float breeze_speed = 2; ///< Cells a second, at most.
constexpr float fastest = 30; ///< Cells a second.

} // namespace

/// The breeze (design 0022, D2) as a sideways wind.
float World::Impl::breeze_wind(int x, int y) const noexcept
{
    return breeze(x, y) * breeze_speed;
}

/// Lays the grid over the view and its margin; squares it already had keep their wind,
/// and new ones start as the breeze.
void World::Impl::place_wind()
{
    const int squares_x = (width + square - 1) / square;
    const int squares_y = (height + square - 1) / square;
    int x0 = 0;
    int y0 = 0;
    int x1 = squares_x;
    int y1 = squares_y;
    if (view_w > 0 && view_h > 0) {
        x0 = std::clamp(view_x / square - margin, 0, squares_x);
        y0 = std::clamp(view_y / square - margin, 0, squares_y);
        x1 = std::clamp((view_x + view_w + square - 1) / square + margin, 0, squares_x);
        y1 = std::clamp((view_y + view_h + square - 1) / square + margin, 0, squares_y);
    }
    const int w = x1 - x0;
    const int h = y1 - y0;
    if (x0 == wind_x && y0 == wind_y && w == wind_w && h == wind_h)
        return;
    std::vector<float> vx(static_cast<std::size_t>(w) * static_cast<std::size_t>(h));
    std::vector<float> vy(vx.size());
    for (int j = 0; j < h; ++j) {
        for (int i = 0; i < w; ++i) {
            const int sx = x0 + i;
            const int sy = y0 + j;
            const auto out = static_cast<std::size_t>(j * w + i);
            const int oi = sx - wind_x;
            const int oj = sy - wind_y;
            if (oi >= 0 && oj >= 0 && oi < wind_w && oj < wind_h) {
                const auto in = static_cast<std::size_t>(oj * wind_w + oi);
                vx[out] = wind_vx[in];
                vy[out] = wind_vy[in];
            } else {
                vx[out] = breeze_wind(sx * square + square / 2, sy * square + square / 2);
            }
        }
    }
    wind_x = x0;
    wind_y = y0;
    wind_w = w;
    wind_h = h;
    wind_vx = std::move(vx);
    wind_vy = std::move(vy);
    wind_rescan = true;
}

/// Reads the cells of the square (i, j) of the grid: whether it is still, and its heat.
void World::Impl::scan_square(int i, int j)
{
    const int cx0 = (wind_x + i) * square;
    const int cy0 = (wind_y + j) * square;
    bool blocked = false;
    float warmth = 0;
    for (int y = cy0; y < std::min(cy0 + square, height); ++y) {
        for (int x = cx0; x < std::min(cx0 + square, width); ++x) {
            const MaterialId m = at(x, y).material;
            blocked = blocked || compiled.blocks_wind(m);
            warmth += compiled.heat(m);
        }
    }
    const auto k = static_cast<std::size_t>(j * wind_w + i);
    wind_still[k] = blocked ? 1 : 0;
    wind_heat[k] = warmth / (square * square);
}

/// Reads again the squares whose chunk changed, or that a body covers or covered, and
/// the breeze for a row in eight.
void World::Impl::refresh_squares()
{
    const int w = wind_w;
    const int h = wind_h;
    const std::size_t n = static_cast<std::size_t>(w) * static_cast<std::size_t>(h);
    if (wind_still.size() != n) {
        wind_still.assign(n, 0);
        wind_heat.assign(n, 0);
        wind_breeze.assign(n, 0);
        wind_bodied.assign(n, 0);
        wind_rescan = true;
    }
    for (const detail::Body &body : bodies) {
        if (!body.in_world || body.stamped.empty() || !b2Body_IsAwake(body.b2))
            continue;
        for (const detail::Stamp &st : body.stamped) {
            const int i = (st.world % width) / square - wind_x;
            const int j = (st.world / width) / square - wind_y;
            if (i >= 0 && j >= 0 && i < w && j < h)
                wind_bodied[static_cast<std::size_t>(j * w + i)] = tick + 1;
        }
    }
    for (int j = 0; j < h; ++j) {
        const int cy = (wind_y + j) * square;
        const bool breeze_row = wind_rescan || (static_cast<std::uint64_t>(j) + tick) % 8 == 0;
        for (int i = 0; i < w; ++i) {
            const int cx = (wind_x + i) * square;
            const auto k = static_cast<std::size_t>(j * w + i);
            const detail::Chunk &chunk = chunks[static_cast<std::size_t>(
                    (cy / chunk_size) * chunks_x + cx / chunk_size)];
            if (wind_rescan || !chunk.current.empty() || !chunk.next.empty()
                || wind_bodied[k] >= tick) // covered this tick or the last
                scan_square(i, j);
            if (breeze_row)
                wind_breeze[k] = breeze_wind(cx + square / 2, cy + square / 2);
        }
    }
    wind_rescan = false;
    // A still square's heat, as of coals or embers, which are solid, lifts the air above.
    wind_lift.assign(wind_heat.begin(), wind_heat.end());
    const auto row = static_cast<std::size_t>(w);
    for (std::size_t k = row; k < n; ++k) {
        if (wind_still[k] != 0)
            wind_lift[k - row] += wind_heat[k];
    }
}

bool World::Impl::still_square(int i, int j) const noexcept
{
    return i >= 0 && j >= 0 && i < wind_w && j < wind_h
            && wind_still[static_cast<std::size_t>(j * wind_w + i)] != 0;
}

/// The square (i, j)'s wind in the next tick (D5): part of the way to its neighbours'
/// mean, where a still one counts as still air and one past the grid's edge as the
/// breeze; back towards the breeze; lifted by its heat; and not into a still neighbour.
std::pair<float, float> World::Impl::relaxed(int i, int j) const noexcept
{
    const auto k = static_cast<std::size_t>(j * wind_w + i);
    const float breeze_x = wind_breeze[k];
    float sum_x = 0;
    float sum_y = 0;
    for (const auto &[di, dj] : detail::neighbours) {
        const int ni = i + di;
        const int nj = j + dj;
        if (ni < 0 || nj < 0 || ni >= wind_w || nj >= wind_h) {
            sum_x += breeze_x;
            continue;
        }
        const auto nk = static_cast<std::size_t>(nj * wind_w + ni);
        if (wind_still[nk] == 0) {
            sum_x += wind_vx[nk];
            sum_y += wind_vy[nk];
        }
    }
    float vx = wind_vx[k];
    float vy = wind_vy[k];
    vx += (sum_x / 4 - vx) * mixing;
    vy += (sum_y / 4 - vy) * mixing;
    vx += (breeze_x - vx) * settle;
    vy -= vy * settle;
    vy -= wind_lift[k] * heat_lift;
    if ((vx < 0 && still_square(i - 1, j)) || (vx > 0 && still_square(i + 1, j)))
        vx = 0;
    if ((vy < 0 && still_square(i, j - 1)) || (vy > 0 && still_square(i, j + 1)))
        vy = 0;
    return { std::clamp(vx, -fastest, fastest), std::clamp(vy, -fastest, fastest) };
}

/// The gusts pushed since the last tick, into the next wind.
void World::Impl::blow_gusts()
{
    for (const detail::Gust &g : gusts) {
        if (!(g.radius > 0))
            continue;
        for (int j = 0; j < wind_h; ++j) {
            for (int i = 0; i < wind_w; ++i) {
                const auto k = static_cast<std::size_t>(j * wind_w + i);
                if (wind_still[k] != 0)
                    continue;
                const float dx = static_cast<float>((wind_x + i) * square) + half_square - g.x;
                const float dy = static_cast<float>((wind_y + j) * square) + half_square - g.y;
                const float r = std::sqrt(dx * dx + dy * dy);
                if (r >= g.radius)
                    continue;
                const float f = 1 - r / g.radius;
                wind_next_x[k] = std::clamp(wind_next_x[k] + g.vx * f, -fastest, fastest);
                wind_next_y[k] = std::clamp(wind_next_y[k] + g.vy * f, -fastest, fastest);
            }
        }
    }
    gusts.clear();
}

/// A tick of the wind (D5). A square's cells are read again only when its chunk changed,
/// and the breeze a row in eight a tick.
void World::Impl::step_wind()
{
    if (wind_w <= 0 || wind_h <= 0) {
        gusts.clear();
        return;
    }
    refresh_squares();
    const std::size_t n = static_cast<std::size_t>(wind_w) * static_cast<std::size_t>(wind_h);
    wind_next_x.assign(n, 0);
    wind_next_y.assign(n, 0);
    for (int j = 0; j < wind_h; ++j) {
        for (int i = 0; i < wind_w; ++i) {
            const auto k = static_cast<std::size_t>(j * wind_w + i);
            if (wind_still[k] == 0)
                std::tie(wind_next_x[k], wind_next_y[k]) = relaxed(i, j);
        }
    }
    blow_gusts();
    std::swap(wind_vx, wind_next_x);
    std::swap(wind_vy, wind_next_y);
}

std::pair<float, float> World::Impl::wind_at(float x, float y) const noexcept
{
    const auto cx = static_cast<int>(std::floor(x));
    const auto cy = static_cast<int>(std::floor(y));
    const int i = (cx >= 0 ? cx / square : -1) - wind_x;
    const int j = (cy >= 0 ? cy / square : -1) - wind_y;
    if (i < 0 || j < 0 || i >= wind_w || j >= wind_h)
        return { breeze_wind(cx, cy), 0.0f };
    const auto k = static_cast<std::size_t>(j * wind_w + i);
    return { wind_vx[k], wind_vy[k] };
}

std::pair<float, float> World::wind_at(float x, float y) const noexcept
{
    return d->wind_at(x, y);
}

void World::push_wind(float x, float y, float radius, float vx, float vy)
{
    if (std::isfinite(x) && std::isfinite(y) && std::isfinite(radius) && std::isfinite(vx)
        && std::isfinite(vy)) {
        d->gusts.push_back({ x, y, radius, vx, vy });
    }
}

} // namespace mote
