#pragma once

// A save on disk (design 0046): a header, then sections, each a tag, a compression byte, a
// length and a CRC-32 (D4). Written to a temporary file and renamed over the save (D6).

#include "scripting/lua_world.h"

#include <mote/world.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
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
    World::Saved world;
    SavedWorlds worlds;
};

/// The save's bytes, with `materials`' palette.
std::vector<std::byte> encode_save(const SaveData &save, const Materials &materials);
/// Reads a save for `world`. Throws std::runtime_error saying what is wrong: another
/// format, a broken section, a material this game hasn't, a world of another size.
SaveData decode_save(std::span<const std::byte> bytes, const World &world);
/// Only a save's info, read from the start of its file. Throws as decode_save does.
std::vector<std::byte> read_save_info(const std::filesystem::path &file);

/// Writes `bytes` to `file` so that it is either the old file or the new one, never part
/// of one: to `file`.tmp, synced, then renamed over it (D6). Throws std::runtime_error.
void write_atomically(const std::filesystem::path &file, std::span<const std::byte> bytes);
/// The whole of `file`. Throws std::runtime_error.
std::vector<std::byte> read_whole(const std::filesystem::path &file);

/// Whether `name` can name a save: letters, digits, spaces, - and _ (D3), at most 64.
bool save_name(std::string_view name) noexcept;

} // namespace mote
