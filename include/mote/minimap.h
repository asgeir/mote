#pragma once

#include <mote/materials.h>
#include <mote/memory_look.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace mote {

/// How the minimap shows (design 0078, D2).
enum class MinimapShown : std::uint8_t {
    hidden, ///< Not drawn, and not kept up.
    corner, ///< A framed corner, the place around the player.
    whole, ///< The whole place, scaled to fit, over the game dimmed.
};

/// How the minimap shows, as the scripts and Sonde name it: "hidden", "corner" or "whole".
constexpr std::string_view minimap_shown_name(MinimapShown shown) noexcept
{
    switch (shown) {
    case MinimapShown::corner:
        return "corner";
    case MinimapShown::whole:
        return "whole";
    case MinimapShown::hidden:
        break;
    }
    return "hidden";
}

/// The way the minimap shows that `name` names, or none.
constexpr std::optional<MinimapShown> minimap_shown(std::string_view name) noexcept
{
    for (const MinimapShown s :
         { MinimapShown::hidden, MinimapShown::corner, MinimapShown::whole }) {
        if (name == minimap_shown_name(s))
            return s;
    }
    return std::nullopt;
}

/// A map of the place, from the sight's memory (design 0078), drawn by the engine: set by
/// the scripts, as the sight is.
struct Minimap
{
    MinimapShown shown = MinimapShown::hidden;
    int cells = 4; ///< Cells a map pixel, across and down: from 1 to 16 (D5).
    float width = 192; ///< The corner's size, in points.
    float height = 144;
    Colour marker{ 1.0f, 0.8f, 0.4f }; ///< The player's dot.
    /// How remembered blocks are drawn: the minimap's own, lighter than a view's usually
    /// is (design 0079, D1).
    Memory memory{ 0.7f, 0.4f, { 1, 1, 1 } };
    /// The least luminance an open block is drawn at, from 0 to 1, lifted in its own hue,
    /// so a passage stands apart from what was never seen (design 0079, D2).
    float floor = 0.16f;
};

/// The minimap's picture (design 0078, D3, D4): a pixel a block of `cells` × `cells` cells,
/// as the player remembers them, row by row from the top. A pixel is RGBA, red in the low
/// byte; its alpha says how it is known: 255 seen in the last tick, 128 remembered, 0
/// never seen.
struct MinimapPicture
{
    int width = 0;
    int height = 0;
    int cells = 0;
    /// A block's colour, and in its alpha how it is known: 255 seen in the last tick, 129
    /// remembered, 0 never seen, with the low bit clear for an open block (254, 128)
    /// (design 0078, D3; design 0079, D2).
    std::vector<std::uint32_t> rgba;
    /// The rows redrawn by the last World::update_minimap(), for an upload of them only.
    int first_row = 0;
    int rows = 0;
    /// The blocks ever seen.
    std::size_t blocks_seen = 0;
};

} // namespace mote
