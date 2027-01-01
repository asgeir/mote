// Plain data as bytes and as text (design 0046): keep, a save's info, and the settings.

#include "scripting/plain.h"

#include "base/bytes.h"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <unordered_map>
#include <variant>
#include <vector>

namespace mote {

namespace {

enum Tag : std::uint8_t {
    tag_nil = 0,
    tag_false = 1,
    tag_true = 2,
    tag_number = 3,
    tag_string = 4,
    tag_table = 5, ///< A new table: its keys and values, then tag_end.
    tag_again = 6, ///< A table written before, by its number in the order they were.
    tag_end = 7,
};

/// Deeper than this is refused, so a cycle of bytes or text can't overflow C's stack.
constexpr int max_depth = 200;

int absolute(lua_State *L, int index)
{
    return index < 0 && index > LUA_REGISTRYINDEX ? lua_gettop(L) + index + 1 : index;
}

bool identifier(std::string_view s)
{
    static constexpr std::array<std::string_view, 21> keywords = {
        "and", "break",    "do",     "else",   "elseif", "end",   "false",
        "for", "function", "goto",   "if",     "in",     "local", "nil",
        "not", "or",       "repeat", "return", "then",   "true",  "until",
    };
    if (s.empty() || (s[0] >= '0' && s[0] <= '9') || s == "while")
        return false;
    if (std::ranges::find(keywords, s) != keywords.end())
        return false;
    return std::ranges::all_of(s, [](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
                || c == '_';
    });
}

std::string number_text(double n)
{
    if (std::isnan(n))
        return "(0/0)";
    if (std::isinf(n))
        return n > 0 ? "1e999" : "-1e999";
    std::array<char, 32> text{ };
    const bool whole = std::floor(n) == n && std::fabs(n) < 1e15;
    (void)std::snprintf(text.data(), text.size(), whole ? "%.0f" : "%.17g", n);
    return text.data();
}

std::string string_text(std::string_view s)
{
    std::string out = "\"";
    for (const char c : s) {
        switch (c) {
        case '\\':
            out += "\\\\";
            break;
        case '"':
            out += "\\\"";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (static_cast<unsigned char>(c) < 32 || c == 127) {
                std::array<char, 8> code{ };
                (void)std::snprintf(code.data(), code.size(), "\\%03u",
                                    static_cast<unsigned>(static_cast<unsigned char>(c)));
                out += code.data();
            } else {
                out += c;
            }
        }
    }
    return out + "\"";
}

/// The path to the key on top of the stack, in `table`: settings.keys, keep.bottles[4].
std::string path_to(lua_State *L, const std::string &table)
{
    switch (lua_type(L, -1)) {
    case LUA_TSTRING: {
        std::size_t length = 0;
        const char *s = lua_tolstring(L, -1, &length);
        const std::string_view key(s, length);
        if (identifier(key))
            return table + "." + std::string(key);
        return table + "[" + string_text(key) + "]";
    }
    case LUA_TNUMBER:
        return table + "[" + number_text(lua_tonumber(L, -1)) + "]";
    case LUA_TBOOLEAN:
        return table + (lua_toboolean(L, -1) != 0 ? "[true]" : "[false]");
    default:
        return table + "[?]";
    }
}

std::string not_plain(lua_State *L, int index, const std::string &path)
{
    return path + " is a " + luaL_typename(L, index)
            + ": only nil, booleans, numbers, strings and tables can be kept";
}

class Writer
{
public:
    Writer(lua_State *L, detail::ByteWriter &out, std::string &error)
        : m_L(L), m_out(out), m_error(error)
    {
    }

    bool value(int index, const std::string &path, int depth)
    {
        index = absolute(m_L, index);
        switch (lua_type(m_L, index)) {
        case LUA_TNIL:
            m_out.put(tag_nil);
            return true;
        case LUA_TBOOLEAN:
            m_out.put(lua_toboolean(m_L, index) != 0 ? tag_true : tag_false);
            return true;
        case LUA_TNUMBER:
            m_out.put(tag_number);
            m_out.put(static_cast<double>(lua_tonumber(m_L, index)));
            return true;
        case LUA_TSTRING: {
            std::size_t length = 0;
            const char *s = lua_tolstring(m_L, index, &length);
            m_out.put(tag_string);
            m_out.put(std::string_view(s, length));
            return true;
        }
        case LUA_TTABLE:
            return table(index, path, depth);
        default:
            m_error = not_plain(m_L, index, path);
            return false;
        }
    }

private:
    bool table(int index, const std::string &path, int depth)
    {
        const void *address = lua_topointer(m_L, index);
        if (const auto it = m_seen.find(address); it != m_seen.end()) {
            m_out.put(tag_again);
            m_out.put(it->second);
            return true;
        }
        if (depth >= max_depth || lua_checkstack(m_L, 4) == 0) {
            m_error = path + " is nested too deep to keep";
            return false;
        }
        m_seen.emplace(address, static_cast<std::uint32_t>(m_seen.size()));
        m_out.put(tag_table);
        lua_pushnil(m_L);
        while (lua_next(m_L, index) != 0) {
            const int key = lua_type(m_L, -2);
            if (key != LUA_TSTRING && key != LUA_TNUMBER && key != LUA_TBOOLEAN) {
                m_error = path + " has a " + lua_typename(m_L, key) + " as a key";
                lua_pop(m_L, 2);
                return false;
            }
            std::string child;
            const int type = lua_type(m_L, -1);
            if (type != LUA_TNIL && type != LUA_TBOOLEAN && type != LUA_TNUMBER
                && type != LUA_TSTRING) {
                lua_pushvalue(m_L, -2);
                child = path_to(m_L, path);
                lua_pop(m_L, 1);
            }
            if (!value(-2, path, depth + 1) || !value(-1, child, depth + 1)) {
                lua_pop(m_L, 2);
                return false;
            }
            lua_pop(m_L, 1);
        }
        m_out.put(tag_end);
        return true;
    }

    lua_State *m_L;
    detail::ByteWriter &m_out;
    std::string &m_error;
    std::unordered_map<const void *, std::uint32_t> m_seen;
};

class Reader
{
public:
    Reader(lua_State *L, detail::ByteReader &in, int tables)
        : m_L(L), m_in(in), m_tables(tables) { }

    /// Pushes the next value.
    void value(int depth)
    {
        std::uint8_t tag = 0;
        m_in.get(tag);
        value(tag, depth);
    }

private:
    void value(std::uint8_t tag, int depth)
    {
        switch (tag) {
        case tag_nil:
            lua_pushnil(m_L);
            return;
        case tag_false:
        case tag_true:
            lua_pushboolean(m_L, tag == tag_true ? 1 : 0);
            return;
        case tag_number: {
            double n = 0;
            m_in.get(n);
            lua_pushnumber(m_L, n);
            return;
        }
        case tag_string: {
            std::string s;
            m_in.get(s);
            lua_pushlstring(m_L, s.data(), s.size());
            return;
        }
        case tag_again: {
            std::uint32_t n = 0;
            m_in.get(n);
            if (n >= m_count)
                throw detail::BadBytes("a table that comes before itself");
            lua_rawgeti(m_L, m_tables, static_cast<int>(n) + 1);
            return;
        }
        case tag_table:
            table(depth);
            return;
        default:
            throw detail::BadBytes("a value of no known kind");
        }
    }

    void table(int depth)
    {
        if (depth >= max_depth || lua_checkstack(m_L, 4) == 0)
            throw detail::BadBytes("tables nested too deep");
        lua_newtable(m_L);
        lua_pushvalue(m_L, -1);
        lua_rawseti(m_L, m_tables, static_cast<int>(++m_count));
        for (;;) {
            std::uint8_t tag = 0;
            m_in.get(tag);
            if (tag == tag_end)
                return;
            value(tag, depth + 1);
            const int key = lua_type(m_L, -1);
            if (key != LUA_TSTRING && key != LUA_TNUMBER && key != LUA_TBOOLEAN)
                throw detail::BadBytes("a key that is neither a string, a number nor a boolean");
            if (key == LUA_TNUMBER && std::isnan(lua_tonumber(m_L, -1)))
                throw detail::BadBytes("a key that is not a number");
            value(depth + 1);
            lua_rawset(m_L, -3);
        }
    }

    lua_State *m_L;
    detail::ByteReader &m_in;
    int m_tables;
    std::uint32_t m_count = 0;
};

using Key = std::variant<double, std::string, bool>;

class Texter
{
public:
    Texter(lua_State *L, bool compact, std::string &out, std::string &error)
        : m_L(L), m_compact(compact), m_out(out), m_error(error)
    {
    }

    bool value(int index, const std::string &path, int depth)
    {
        index = absolute(m_L, index);
        switch (lua_type(m_L, index)) {
        case LUA_TNIL:
            m_out += "nil";
            return true;
        case LUA_TBOOLEAN:
            m_out += lua_toboolean(m_L, index) != 0 ? "true" : "false";
            return true;
        case LUA_TNUMBER:
            m_out += number_text(lua_tonumber(m_L, index));
            return true;
        case LUA_TSTRING: {
            std::size_t length = 0;
            const char *s = lua_tolstring(m_L, index, &length);
            m_out += string_text(std::string_view(s, length));
            return true;
        }
        case LUA_TTABLE:
            return table(index, path, depth);
        default:
            m_error = not_plain(m_L, index, path);
            return false;
        }
    }

private:
    // Keys in order: numbers, then strings, then booleans, so the text is the same each
    // time it is written.
    std::vector<Key> keys(int index)
    {
        std::vector<Key> out;
        lua_pushnil(m_L);
        while (lua_next(m_L, index) != 0) {
            lua_pop(m_L, 1);
            switch (lua_type(m_L, -1)) {
            case LUA_TNUMBER:
                out.emplace_back(static_cast<double>(lua_tonumber(m_L, -1)));
                break;
            case LUA_TSTRING: {
                std::size_t length = 0;
                const char *s = lua_tolstring(m_L, -1, &length);
                out.emplace_back(std::string(s, length));
                break;
            }
            case LUA_TBOOLEAN:
                out.emplace_back(lua_toboolean(m_L, -1) != 0);
                break;
            default:
                out.emplace_back(std::string("?"));
                break;
            }
        }
        std::ranges::sort(out);
        return out;
    }

    void push(const Key &key)
    {
        if (const auto *n = std::get_if<double>(&key)) {
            lua_pushnumber(m_L, *n);
        } else if (const auto *s = std::get_if<std::string>(&key)) {
            lua_pushlstring(m_L, s->data(), s->size());
        } else {
            lua_pushboolean(m_L, std::get<bool>(key) ? 1 : 0);
        }
    }

    std::string key_text(const Key &key)
    {
        if (const auto *n = std::get_if<double>(&key))
            return "[" + number_text(*n) + "]";
        if (const auto *s = std::get_if<std::string>(&key))
            return identifier(*s) ? *s : "[" + string_text(*s) + "]";
        return std::get<bool>(key) ? "[true]" : "[false]";
    }

    void indent(int depth)
    {
        m_out += '\n';
        m_out.append(static_cast<std::size_t>(depth) * 4, ' ');
    }

    bool table(int index, const std::string &path, int depth)
    {
        const void *address = lua_topointer(m_L, index);
        if (std::ranges::find(m_open, address) != m_open.end()) {
            m_error = path + " holds itself, which text can't";
            return false;
        }
        // A table reached twice would be written out each time, and read back as two: a
        // chain of them doubles the text at each link, so a few hundred bytes of a save's
        // info made gigabytes. Text keeps each table once.
        if (const auto it = m_written.find(address); it != m_written.end()) {
            m_error = path + " is the same table as " + it->second + ", which text can't keep";
            return false;
        }
        m_written.emplace(address, path);
        if (depth >= max_depth || lua_checkstack(m_L, 4) == 0) {
            m_error = path + " is nested too deep to keep";
            return false;
        }
        const std::vector<Key> all = keys(index);
        if (all.empty()) {
            m_out += "{}";
            return true;
        }
        m_open.push_back(address);
        m_out += '{';
        bool first = true;
        for (const Key &key : all) {
            if (m_compact) {
                m_out += first ? " " : ", ";
            } else {
                indent(depth + 1);
            }
            first = false;
            push(key);
            const std::string child = path_to(m_L, path);
            lua_rawget(m_L, index);
            m_out += key_text(key) + " = ";
            const bool ok = value(-1, child, depth + 1);
            lua_pop(m_L, 1);
            if (!ok)
                return false;
            if (!m_compact)
                m_out += ',';
        }
        if (m_compact) {
            m_out += " }";
        } else {
            indent(depth);
            m_out += '}';
        }
        m_open.pop_back();
        return true;
    }

    lua_State *m_L;
    bool m_compact;
    std::string &m_out;
    std::string &m_error;
    std::vector<const void *> m_open;
    std::unordered_map<const void *, std::string> m_written; ///< each table, and its path
};

struct CloseState
{
    void operator()(lua_State *L) const noexcept { lua_close(L); }
};
using OwnedState = std::unique_ptr<lua_State, CloseState>;

void too_long(lua_State *L, lua_Debug * /*ar*/)
{
    luaL_error(L, "runs too long to be data");
}

} // namespace

bool write_plain(lua_State *L, int index, const std::string &path, detail::ByteWriter &out,
                 std::string &error)
{
    const int top = lua_gettop(L);
    Writer writer(L, out, error);
    const bool ok = writer.value(index, path, 0);
    lua_settop(L, top);
    return ok;
}

bool read_plain(lua_State *L, detail::ByteReader &in, std::string &error)
{
    const int top = lua_gettop(L);
    if (lua_checkstack(L, 8) == 0) {
        error = "no room on Lua's stack";
        return false;
    }
    lua_newtable(L);
    try {
        Reader reader(L, in, top + 1);
        reader.value(0);
    } catch (const detail::BadBytes &e) {
        error = e.what();
        lua_settop(L, top);
        return false;
    }
    lua_remove(L, top + 1);
    return true;
}

bool plain_text(lua_State *L, int index, const std::string &path, bool compact, std::string &out,
                std::string &error)
{
    const int top = lua_gettop(L);
    Texter texter(L, compact, out, error);
    const bool ok = texter.value(index, path, 0);
    lua_settop(L, top);
    return ok;
}

bool plain_from_text(std::string_view text, const std::string &name, detail::ByteWriter &out,
                     std::string &error)
{
    const OwnedState state(luaL_newstate());
    lua_State *L = state.get();
    if (L == nullptr) {
        error = "no memory for a Lua state";
        return false;
    }
    // No libraries, so nothing to call, and the JIT off, so that the count hook stops a
    // loop: LuaJIT doesn't call hooks from compiled code.
    luaJIT_setmode(L, 0, LUAJIT_MODE_ENGINE | LUAJIT_MODE_OFF);
    const std::string chunk = "=" + name;
    if (luaL_loadbufferx(L, text.data(), text.size(), chunk.c_str(), "t") != 0) {
        error = lua_tostring(L, -1);
        return false;
    }
    lua_sethook(L, too_long, LUA_MASKCOUNT, 1000000);
    if (lua_pcall(L, 0, 1, 0) != 0) {
        error = lua_tostring(L, -1) != nullptr ? lua_tostring(L, -1) : "an error";
        return false;
    }
    lua_sethook(L, nullptr, 0, 0);
    return write_plain(L, -1, name, out, error);
}

std::string describe_plain(std::span<const std::byte> bytes)
{
    const OwnedState state(luaL_newstate());
    lua_State *L = state.get();
    if (L == nullptr)
        return "?";
    detail::ByteReader in(bytes);
    std::string error;
    std::string text;
    if (!read_plain(L, in, error) || !plain_text(L, -1, "info", true, text, error))
        return "?";
    return text;
}

} // namespace mote
