// What covers each cell, for World::shown's medium image (design 0031): a liquid's or a
// gas's own cells, and the cells of a body inside it, found along their row (D1, D2).

#include "world/world_impl.h"

namespace mote {

namespace {

/// What a cell beside a body is, to the body: a medium (a material that covers), a wall (a
/// solid or a powder, or the world's edge), or open (air, or a liquid or gas that doesn't
/// cover).
enum class Side : std::uint8_t { medium, wall, open };

} // namespace

std::pair<MaterialId, int> World::Impl::run_medium(int a, int b, int y) const
{
    const auto side = [&](int x, MaterialId &material) {
        if (!inside(x, y))
            return Side::wall;
        material = at(x, y).material;
        // A gas is drawn as a cloud, not as a medium (design 0036): a body in it isn't
        // looked for, and it is open on that side.
        if (compiled.in_medium(material))
            return Side::medium;
        const State state = compiled.def(material).state;
        return state == State::solid || state == State::powder ? Side::wall : Side::open;
    };
    MaterialId left = no_medium;
    MaterialId right = no_medium;
    const Side l = side(a - 1, left);
    const Side r = side(b + 1, right);
    // In it when it is on both sides, or on one side with a wall on the other; lit as the
    // medium's cell beside the run, as the body's own cells are the body's.
    if (l == Side::medium && r != Side::open)
        return { left, a - 1 };
    if (r == Side::medium && l == Side::wall)
        return { right, b + 1 };
    return { no_medium, 0 };
}

void World::Impl::media_row(int x0, int w, int y, std::vector<MaterialId> &row,
                            std::vector<int> &from) const
{
    const auto is_body = [&](int x) { return (at(x, y).flags & detail::body_flag) != 0; };
    std::fill(row.begin(), row.end(), no_medium);
    for (int i = 0; i < w;) {
        const int x = x0 + i;
        const auto k = static_cast<std::size_t>(i);
        if (!is_body(x)) {
            const MaterialId m = at(x, y).material;
            if (compiled.in_medium(m)) {
                row[k] = m;
                from[k] = x;
            }
            ++i;
            continue;
        }
        // The whole run of body cells along the row, past the rectangle if it goes on.
        int a = x;
        while (a - 1 >= 0 && is_body(a - 1))
            --a;
        int b = x;
        while (b + 1 < width && is_body(b + 1))
            ++b;
        const auto [m, lit_from] = run_medium(a, b, y);
        const int end = std::min(b, x0 + w - 1);
        for (int c = x; c <= end; ++c) {
            row[static_cast<std::size_t>(c - x0)] = m;
            from[static_cast<std::size_t>(c - x0)] = lit_from;
        }
        i = end - x0 + 1;
    }
}

void World::Impl::media(int x0, int y0, int w, int h, std::vector<Medium> &out) const
{
    out.assign(static_cast<std::size_t>(w) * static_cast<std::size_t>(h),
               Medium{ no_medium, false, 0 });
    if (!compiled.covers() || w <= 0 || h <= 0)
        return;
    std::vector<MaterialId> row(static_cast<std::size_t>(w));
    std::vector<int> from(static_cast<std::size_t>(w));
    std::vector<MaterialId> above(static_cast<std::size_t>(w), no_medium);
    if (y0 > 0) {
        media_row(x0, w, y0 - 1, row, from);
        above = row;
    }
    for (int j = 0; j < h; ++j) {
        media_row(x0, w, y0 + j, row, from);
        for (int i = 0; i < w; ++i) {
            const auto k = static_cast<std::size_t>(i);
            const MaterialId m = row[k];
            // A liquid's surface: no cell of the same medium above (D3).
            out[static_cast<std::size_t>(j) * static_cast<std::size_t>(w) + k] = {
                m, m != no_medium && above[k] != m && compiled.def(m).state == State::liquid,
                from[k]
            };
        }
        above.swap(row);
    }
}

} // namespace mote
