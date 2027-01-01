#pragma once

// Plain data, as keep holds it (design 0010): nil, booleans, numbers, strings and tables of
// them, as bytes for a save and as text for the settings (design 0046, D4 and D8).

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

struct lua_State;

namespace mote {

namespace detail {
class ByteWriter;
class ByteReader;
} // namespace detail

/// The value at `index` as bytes. A table reached twice is written once, so shared tables
/// and cycles come back as they were. False, with what is wrong at `path`, for anything
/// else, such as a function.
bool write_plain(lua_State *L, int index, const std::string &path, detail::ByteWriter &out,
                 std::string &error);
/// Pushes the value read from `in`. False, with nothing pushed, if the bytes are wrong.
bool read_plain(lua_State *L, detail::ByteReader &in, std::string &error);

/// The value at `index` as a Lua expression: a table literal, keys in order, a line a field
/// unless `compact`. A table reached twice is an error, a cycle too: text would read it
/// back as two tables, and a chain of them would double the text at each link.
bool plain_text(lua_State *L, int index, const std::string &path, bool compact, std::string &out,
                std::string &error);
/// Runs `text`, a chunk that returns plain data, as data only: in a state of its own with
/// no libraries, the JIT off, and a limit on the instructions it may run. Writes what it
/// returns to `out` as write_plain does.
bool plain_from_text(std::string_view text, const std::string &name, detail::ByteWriter &out,
                     std::string &error);
/// Bytes from write_plain as compact text, for a person: "?" if they can't be read.
std::string describe_plain(std::span<const std::byte> bytes);

} // namespace mote
