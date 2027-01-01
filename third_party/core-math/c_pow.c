/* Mote's pow under the C library's name (design 0070, D4): LuaJIT compiles Lua's `^` to a
   call of `pow`, which no Lua code can replace, so the process's `pow` is CORE-MATH's,
   correctly rounded, the same on every platform. In the same object as cr_pow, so that the
   engine's use of cr_pow brings it into the link before LuaJIT's reference to `pow`.
   tests/test_maths.cpp checks that Lua's `^` gets it. */

#include "pow/pow.c"

double pow(double x, double y)
{
    return cr_pow(x, y);
}
