#pragma once

#include <mote/world.h>

#include <functional>
#include <map>
#include <span>
#include <string>

namespace mote {

/// The engine's own view into a World, for the loop's debug overlay.
namespace detail {
class ByteWriter;
class ByteReader;
struct Remap;
} // namespace detail

struct WorldAccess
{
    /// `saved`, field by field, for a save file (design 0046, D4).
    static void write_saved(detail::ByteWriter &out, const World::Saved &saved);
    /// A saved world read back for `world`, with its materials, particles and coatings
    /// mapped by `remap` (D5). Throws detail::BadBytes, or std::invalid_argument for a
    /// world of another size or a figure that no longer compiles.
    static World::Saved read_saved(detail::ByteReader &in, const detail::Remap &remap,
                                   const World &world);
    /// Effect definitions by name, as a save file's EFCT section holds them (design 0075).
    using EffectDefs = std::map<std::string, EffectDef>;
    /// The definitions `world` has of what is in flight in `saved` (design 0075, D1): each
    /// effect's, each name a projectile plays, and each name those play in turn. A name
    /// the world has no definition of is left out.
    static EffectDefs effects_needed(const World &world,
                                     std::span<const World::Saved *const> saved);
    static void write_effects(detail::ByteWriter &out, const EffectDefs &defs);
    /// Throws detail::BadBytes, as read_saved does.
    static EffectDefs read_effects(detail::ByteReader &in, const detail::Remap &remap);
    /// What a saved world holds, to change: for the tests of what reading a file checks
    /// (design 0069), which break one thing in a file made whole.
    static World::Saved::Data &data(World::Saved &saved);
    /// Sets the world's seed and tick, as a save had them.
    static void set_clock(World &world, std::uint64_t seed, std::uint64_t tick);
    /// The id the world's next body gets (design 0068, D2).
    static std::uint32_t next_body(const World &world);
    /// Makes the next body's id at least `id`: it never goes back, so no id is given twice.
    static void advance_next_body(World &world, std::uint32_t id);

    /// The rectangle (corners included, in cells) each awake chunk visited in the last
    /// tick.
    static void for_each_dirty_rect(const World &world,
                                    const std::function<void(int x0, int y0, int x1, int y1)> &f);
    /// Each Box2D polygon of each body, as x, y pairs in world cells.
    static void for_each_body_shape(const World &world,
                                    const std::function<void(std::span<const float> xy)> &f);
    /// Each chain round the terrain near bodies (design 0005, D5), as x, y pairs.
    static void for_each_terrain_loop(const World &world,
                                      const std::function<void(std::span<const float> xy)> &f);
};

} // namespace mote
