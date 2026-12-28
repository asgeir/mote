#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace mote::detail {

/// Albert Ford's symmetric shadowcasting (design 0020, D2, D5;
/// https://www.albertford.com/shadowcasting/): calls reveal(x, y) for each cell within
/// `radius` of (ox, oy) that a straight line from it reaches, the origin included. A
/// blocking cell is revealed on the side the line reaches, and stops the line. A floor
/// cell is revealed only if its centre is in view, which makes it symmetric: from a floor
/// cell, the origin is in view too. Slopes are exact fractions.
template <typename Blocks, typename Reveal>
class Shadowcaster
{
public:
    Shadowcaster(int ox, int oy, int radius, const Blocks &blocks, const Reveal &reveal)
        : m_ox(ox), m_oy(oy), m_radius(radius), m_blocks(blocks), m_reveal(reveal)
    {
    }

    void run()
    {
        m_reveal(m_ox, m_oy);
        for (m_quadrant = 0; m_quadrant < 4; ++m_quadrant)
            scan(1, { -1, 1 }, { 1, 1 });
    }

private:
    /// num / den, den > 0.
    struct Slope
    {
        std::int64_t num;
        std::int64_t den;
    };

    static std::int64_t floor_div(std::int64_t a, std::int64_t b) noexcept
    {
        std::int64_t q = a / b;
        if (a % b != 0 && a < 0)
            --q;
        return q;
    }
    static std::int64_t ceil_div(std::int64_t a, std::int64_t b) noexcept
    {
        return -floor_div(-a, b);
    }

    void at(int depth, int col, int &x, int &y) const noexcept
    {
        switch (m_quadrant) {
        case 0: // up
            x = m_ox + col;
            y = m_oy - depth;
            break;
        case 1: // right
            x = m_ox + depth;
            y = m_oy + col;
            break;
        case 2: // down
            x = m_ox + col;
            y = m_oy + depth;
            break;
        default: // left
            x = m_ox - depth;
            y = m_oy + col;
            break;
        }
    }

    void scan(int depth, Slope start, Slope end)
    {
        if (depth > m_radius)
            return;
        const std::int64_t d = depth;
        // Round depth × start half up, and depth × end half down.
        const std::int64_t r2 = std::int64_t{ m_radius } * m_radius;
        // The row's columns within the radius: past it, a cell is never revealed, and a
        // wall there narrows the view only for cells farther out still, which are past it
        // too.
        auto half = static_cast<std::int64_t>(std::sqrt(static_cast<double>(r2 - d * d)));
        while (half * half > r2 - d * d)
            --half;
        while ((half + 1) * (half + 1) <= r2 - d * d)
            ++half;
        const auto min_col =
                std::max(floor_div(2 * d * start.num + start.den, 2 * start.den), -half - 1);
        const auto max_col = std::min(ceil_div(2 * d * end.num - end.den, 2 * end.den), half + 1);
        bool have_previous = false;
        bool previous_wall = false;
        for (std::int64_t col = min_col; col <= max_col; ++col) {
            int x = 0;
            int y = 0;
            at(depth, static_cast<int>(col), x, y);
            const bool wall = m_blocks(x, y);
            const bool centre_in_view =
                    col * start.den >= d * start.num && col * end.den <= d * end.num;
            if ((wall || centre_in_view) && d * d + col * col <= r2)
                m_reveal(x, y);
            if (have_previous && previous_wall && !wall)
                start = { 2 * col - 1, 2 * d };
            if (have_previous && !previous_wall && wall)
                scan(depth + 1, start, { 2 * col - 1, 2 * d });
            have_previous = true;
            previous_wall = wall;
        }
        if (have_previous && !previous_wall)
            scan(depth + 1, start, end);
    }

    int m_ox;
    int m_oy;
    int m_radius;
    const Blocks &m_blocks;
    const Reveal &m_reveal;
    int m_quadrant = 0;
};

template <typename Blocks, typename Reveal>
void field_of_view(int ox, int oy, int radius, const Blocks &blocks, const Reveal &reveal)
{
    Shadowcaster<Blocks, Reveal>(ox, oy, radius, blocks, reveal).run();
}

} // namespace mote::detail
