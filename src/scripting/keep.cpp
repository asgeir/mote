// The table `keep`, copied from one Lua state into the next at a reload (design 0010).

#include "scripting/keep.h"

#include <lua.hpp>

#include <array>
#include <cmath>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <vector>

namespace mote {

namespace {

/// A table being copied: where it and its copy are on their stacks, and its path.
struct Frame
{
    int from = 0;
    int to = 0;
    std::string path;
};

bool identifier(const char *s, std::size_t length)
{
    if (length == 0 || (s[0] >= '0' && s[0] <= '9'))
        return false;
    for (std::size_t i = 0; i < length; ++i) {
        const char c = s[i];
        const bool word = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                || c == '_';
        if (!word)
            return false;
    }
    return true;
}

/// The path to the key on top of `L`'s stack, in `table`: keep.game, keep.bottles[4].
std::string path_to(lua_State *L, const std::string &table)
{
    switch (lua_type(L, -1)) {
    case LUA_TSTRING: {
        std::size_t length = 0;
        const char *s = lua_tolstring(L, -1, &length);
        if (identifier(s, length))
            return table + "." + std::string(s, length);
        return table + "[\"" + std::string(s, length) + "\"]";
    }
    case LUA_TNUMBER: {
        const double n = lua_tonumber(L, -1);
        std::array<char, 32> text{ };
        const bool whole = std::floor(n) == n && std::fabs(n) < 1e15;
        (void)std::snprintf(text.data(), text.size(), whole ? "%.0f" : "%.17g", n);
        return table + "[" + text.data() + "]";
    }
    case LUA_TBOOLEAN:
        return table + (lua_toboolean(L, -1) != 0 ? "[true]" : "[false]");
    default:
        return table + "[?]";
    }
}

/// Pushes onto `to` a copy of the value at `index` in `from`, which must be nil, a
/// boolean, a number or a string.
void push_plain(lua_State *from, int index, lua_State *to)
{
    switch (lua_type(from, index)) {
    case LUA_TBOOLEAN:
        lua_pushboolean(to, lua_toboolean(from, index));
        break;
    case LUA_TNUMBER:
        lua_pushnumber(to, lua_tonumber(from, index));
        break;
    case LUA_TSTRING: {
        std::size_t length = 0;
        const char *s = lua_tolstring(from, index, &length);
        lua_pushlstring(to, s, length); // with its length: it may hold zeros
        break;
    }
    default:
        lua_pushnil(to);
        break;
    }
}

bool plain(int type)
{
    return type == LUA_TNIL || type == LUA_TBOOLEAN || type == LUA_TNUMBER || type == LUA_TSTRING;
}

/// The tables copied so far: each original, by its address in `from`, to its copy's index
/// in the table `copies` on `to`'s stack.
struct Memo
{
    int copies = 0;
    std::unordered_map<const void *, int> index;

    void add(lua_State *from, lua_State *to)
    {
        const int n = static_cast<int>(index.size()) + 1;
        lua_pushvalue(to, -1);
        lua_rawseti(to, copies, n);
        index.emplace(lua_topointer(from, -1), n);
    }

    /// Pushes onto `to` the copy of the table on top of `from`, if there is one.
    bool push(lua_State *from, lua_State *to) const
    {
        const auto it = index.find(lua_topointer(from, -1));
        if (it == index.end())
            return false;
        lua_rawgeti(to, copies, it->second);
        return true;
    }
};

/// Copies the table on top of `from` into a new table on top of `to`. Iterative, so a
/// deep table can't overflow C's stack.
// One piece, so it reads as one walk: a frame a table, the keys of each in turn.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
bool copy_table(lua_State *from, lua_State *to, Memo &memo, const char *name, std::string &error)
{
    std::vector<Frame> frames;
    const auto begin = [&](std::string path) {
        // `from`: the table, and its key below it once lua_next starts.
        // `to`: its copy, remembered by the original's address.
        lua_newtable(to);
        memo.add(from, to);
        frames.push_back({ lua_gettop(from), lua_gettop(to), std::move(path) });
        lua_pushnil(from);
    };
    begin(name);
    while (!frames.empty()) {
        const Frame frame = frames.back();
        if (lua_next(from, frame.from) == 0) {
            // Done: its copy is set in its parent's already. The root's stays.
            frames.pop_back();
            if (!frames.empty()) {
                lua_pop(from, 1);
                lua_pop(to, 1);
            }
            continue;
        }
        // `from`: ..., table, key, value.
        const int key_type = lua_type(from, -2);
        if (key_type != LUA_TSTRING && key_type != LUA_TNUMBER && key_type != LUA_TBOOLEAN) {
            error = frame.path + " has a " + lua_typename(from, key_type) + " as a key";
            return false;
        }
        const int value_type = lua_type(from, -1);
        if (plain(value_type)) {
            push_plain(from, -2, to);
            push_plain(from, -1, to);
            lua_rawset(to, frame.to);
            lua_pop(from, 1);
            continue;
        }
        lua_pushvalue(from, -2);
        std::string path = path_to(from, frame.path);
        lua_pop(from, 1);
        if (value_type != LUA_TTABLE) {
            error = path + " is a " + lua_typename(from, value_type) + ": " + name
                    + " holds only nil, booleans, numbers, strings and tables";
            return false;
        }
        // A table copied already: the same copy.
        if (memo.push(from, to)) {
            push_plain(from, -2, to);
            lua_insert(to, -2);
            lua_rawset(to, frame.to);
            lua_pop(from, 1);
            continue;
        }
        // A new one: set in the parent, then walked. Each level takes two slots on each
        // stack, and a few more while a key is copied.
        if (lua_checkstack(from, 4) == 0 || lua_checkstack(to, 4) == 0) {
            error = path + " is nested too deep to keep";
            return false;
        }
        begin(std::move(path));
        push_plain(from, -3, to); // the key, below the table and the new first key
        lua_pushvalue(to, -2);
        lua_rawset(to, frames[frames.size() - 2].to);
    }
    return true;
}

} // namespace

bool copy_keep(lua_State *from, lua_State *to, std::string &error)
{
    return copy_plain_global(from, to, "keep", error);
}

bool copy_plain_global(lua_State *from, lua_State *to, const char *name, std::string &error)
{
    if (from == nullptr) {
        lua_newtable(to);
        lua_setglobal(to, name);
        return true;
    }
    const int from_top = lua_gettop(from);
    const int to_top = lua_gettop(to);
    push_raw_global(from, name);
    if (lua_isnil(from, -1)) {
        lua_settop(from, from_top);
        lua_newtable(to);
        lua_setglobal(to, name);
        return true;
    }
    if (!lua_istable(from, -1)) {
        error = std::string(name) + " is a " + luaL_typename(from, -1) + ", not a table";
        lua_settop(from, from_top);
        return false;
    }
    lua_newtable(to);
    Memo memo;
    memo.copies = lua_gettop(to);
    const bool ok = copy_table(from, to, memo, name, error);
    if (ok)
        lua_setglobal(to, name);
    lua_settop(from, from_top);
    lua_settop(to, to_top);
    return ok;
}

void push_raw_global(lua_State *L, const char *name)
{
    lua_pushstring(L, name);
    lua_rawget(L, LUA_GLOBALSINDEX);
}

void push_raw_field(lua_State *L, int index, const char *name)
{
    if (!lua_istable(L, index)) {
        lua_pushnil(L);
        return;
    }
    if (index < 0 && index > LUA_REGISTRYINDEX)
        index = lua_gettop(L) + index + 1; // before the key is pushed
    lua_pushstring(L, name);
    lua_rawget(L, index);
}

} // namespace mote
