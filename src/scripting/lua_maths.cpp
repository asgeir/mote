#include "scripting/lua_maths.h"

#include "base/maths.h"

#include <lua.hpp>

#include <array>
#include <initializer_list>

namespace mote {

namespace {

int lua_sin(lua_State *L)
{
    lua_pushnumber(L, maths::sin(luaL_checknumber(L, 1)));
    return 1;
}

int lua_cos(lua_State *L)
{
    lua_pushnumber(L, maths::cos(luaL_checknumber(L, 1)));
    return 1;
}

/// sin ÷ cos: not correctly rounded, but made of two that are, so the same everywhere.
int lua_tan(lua_State *L)
{
    const double x = luaL_checknumber(L, 1);
    lua_pushnumber(L, maths::sin(x) / maths::cos(x));
    return 1;
}

/// atan(y) is atan2(y, 1), and atan(y, x), as Lua 5.3 has it, atan2(y, x).
int lua_atan(lua_State *L)
{
    const double y = luaL_checknumber(L, 1);
    lua_pushnumber(L, maths::atan2(y, luaL_optnumber(L, 2, 1.0)));
    return 1;
}

int lua_atan2(lua_State *L)
{
    lua_pushnumber(L, maths::atan2(luaL_checknumber(L, 1), luaL_checknumber(L, 2)));
    return 1;
}

int lua_exp(lua_State *L)
{
    lua_pushnumber(L, maths::exp(luaL_checknumber(L, 1)));
    return 1;
}

/// log(x), or log(x, base) as log(x) ÷ log(base).
int lua_log(lua_State *L)
{
    const double x = maths::log(luaL_checknumber(L, 1));
    if (lua_isnoneornil(L, 2)) {
        lua_pushnumber(L, x);
    } else {
        lua_pushnumber(L, x / maths::log(luaL_checknumber(L, 2)));
    }
    return 1;
}

int lua_pow(lua_State *L)
{
    lua_pushnumber(L, maths::pow(luaL_checknumber(L, 1), luaL_checknumber(L, 2)));
    return 1;
}

/// A function of `math` that gives a different result on each platform: removed, with a
/// message, as math.randomseed is.
int lua_not_here(lua_State *L)
{
    return luaL_error(L,
                      "math.%s isn't offered: the C library's differs from one platform "
                      "to another (design 0070)",
                      lua_tostring(L, lua_upvalueindex(1)));
}

} // namespace

void install_maths(lua_State *L)
{
    lua_getglobal(L, "math");
    const std::array<luaL_Reg, 8> same = { {
            { "sin", lua_sin },
            { "cos", lua_cos },
            { "tan", lua_tan },
            { "atan", lua_atan },
            { "atan2", lua_atan2 },
            { "exp", lua_exp },
            { "log", lua_log },
            { "pow", lua_pow },
    } };
    for (const luaL_Reg &r : same) {
        lua_pushcfunction(L, r.func);
        lua_setfield(L, -2, r.name);
    }
    for (const char *name : { "asin", "acos", "log10", "sinh", "cosh", "tanh" }) {
        lua_pushstring(L, name);
        lua_pushcclosure(L, lua_not_here, 1);
        lua_setfield(L, -2, name);
    }
    lua_pop(L, 1);
}

} // namespace mote
