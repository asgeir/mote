#pragma once

#include <string>

struct lua_State;

namespace mote {

/// Sets the global table `keep` in `to` (design 0010): a copy of `from`'s, or an empty
/// table if `from` is null or has none. The copy has plain data only (D2): nil, booleans,
/// numbers, strings, and tables whose keys are numbers, strings or booleans. A table
/// reached twice is one table in the copy, cycles included; metatables are dropped.
/// Anything else is an error, with the path to it in `error`, and `to`'s `keep` is left
/// unset. `from`'s stack is as it was either way.
bool copy_keep(lua_State *from, lua_State *to, std::string &error);
/// As copy_keep, for the global table `name`: `settings` too (design 0046, D8).
bool copy_plain_global(lua_State *from, lua_State *to, const char *name, std::string &error);

} // namespace mote
