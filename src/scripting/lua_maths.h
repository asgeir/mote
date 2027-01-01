#pragma once

struct lua_State;

namespace mote {

/// Gives the scripts' `math` library Mote's maths (design 0070, D3): `sin`, `cos`, `tan`,
/// `atan`, `atan2`, `exp`, `log` and `pow` from CORE-MATH, the same on every platform, in
/// place of LuaJIT's, which call the C library's. `asin`, `acos`, `log10`, `sinh`, `cosh`
/// and `tanh`, which have no such version yet, raise an error saying so. The rest of
/// `math` is exact as it is.
void install_maths(lua_State *L);

} // namespace mote
