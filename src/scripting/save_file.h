#pragma once

// A save on disk (design 0046): a header, then sections, each a tag, a compression byte, a
// length and a CRC-32 (D4). Written to a temporary file and renamed over the save (D6).

#include "scripting/lua_world.h"

#include <mote/world.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace mote {

/// Changes whenever what a save holds, or how, changes: a save of another is refused (D5).
constexpr std::uint32_t save_format = 1;

/// What a save holds (D1).
struct SaveData
{
    std::vector<std::byte> info; ///< Plain data, as write_plain makes it.
    std::vector<std::byte> keep;
    std::uint64_t seed = 0;
    std::uint64_t tick = 0;
    /// The id the world's next body gets, from the NEXT section (design 0068, D3); 0 in a
    /// file written before it, which has none.
    std::uint32_t next_body = 0;
    World::Saved world;
    SavedWorlds worlds;
    /// The definitions what is in flight needs, from the EFCT section (design 0075): none
    /// in a file written before it, or with nothing in flight.
    std::map<std::string, EffectDef> effects;
};

/// The save's bytes, with `materials`' palette. Its EFCT section is save.effects.
std::vector<std::byte> encode_save(const SaveData &save, const Materials &materials);
/// Reads a save for `world`. Throws std::runtime_error saying what is wrong: another
/// format, a broken section, a material this game hasn't, a world of another size.
SaveData decode_save(std::span<const std::byte> bytes, const World &world);
/// A world's file (design 0048, D2): its info, the palette, and the world with its seed,
/// tick and next body's id (design 0068). Read with decode_save, which gives it an empty
/// keep and no saved worlds.
std::vector<std::byte> encode_world(std::span<const std::byte> info, std::uint64_t seed,
                                    std::uint64_t tick, std::uint32_t next_body,
                                    const World::Saved &world, const Materials &materials,
                                    const std::map<std::string, EffectDef> &effects);
/// A file of plain data (design 0048, D5): its info and the data, as write_plain makes
/// them.
std::vector<std::byte> encode_data(std::span<const std::byte> info,
                                   std::span<const std::byte> data);
/// The data of a file encode_data made. Throws std::runtime_error saying what is wrong.
std::vector<std::byte> decode_data(std::span<const std::byte> bytes);
/// Only a file's info, read from its start: a save's, a world's or a data file's. Throws
/// as decode_save does.
std::vector<std::byte> read_save_info(const std::filesystem::path &file);

/// Writes `bytes` to `file` so that it is either the old file or the new one, never part
/// of one: to `file`.tmp, synced, then renamed over it (D6). Throws std::runtime_error.
void write_atomically(const std::filesystem::path &file, std::span<const std::byte> bytes);
/// The whole of `file`. Throws std::runtime_error.
std::vector<std::byte> read_whole(const std::filesystem::path &file);

/// Whether `name` can name a save: letters, digits, spaces, - and _ (D3), at most 64.
bool save_name(std::string_view name) noexcept;
/// Whether `name` can name something in the saves folder: one to four save names joined
/// by `/` (design 0048, D3).
bool saves_path(std::string_view name) noexcept;

/// A world file's name split (design 0048, D4): `base.N`, its base a saves_path and N a
/// number from 1.
struct WorldFileName
{
    std::string base;
    std::uint32_t number = 0;
};
std::optional<WorldFileName> world_file_name(std::string_view name) noexcept;

} // namespace mote
