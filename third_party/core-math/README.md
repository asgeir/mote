# CORE-MATH

Correctly rounded mathematical functions, from [CORE-MATH](https://core-math.gitlabpages.inria.fr/),
under the MIT licence ([LICENSE](LICENSE)). Mote uses them in place of the C library's,
which give different results on different platforms ([design
0070](../../docs/design/0070-maths-the-same-on-every-platform.md)).

- **From:** <https://gitlab.inria.fr/core-math/core-math>, commit
  `441f0ee772d5643ff21b223ebdaf320505302694` (2026-12-22).
- **What:** `src/binary64/` `sin/sin.c`, `cos/cos.c`, `atan2/atan2.c` and `atan2/tint.h`,
  `exp/exp.c`, `log/log.c` and `log/dint.h`, `pow/pow.c`, `pow/pow.h`, `pow/dint.h` and
  `pow/qint.h`, and the repository's `LICENSE`. Unchanged.
- **Mote's own:** `CMakeLists.txt`, this file, `.clang-format`, which leaves the files
  as they came, and `c_pow.c`, which gives `cr_pow` the C library's name `pow`, so
  LuaJIT's `^` uses it.

To update, copy the same files from a newer commit, and write its hash and date here.
The expected hash of `tests/test_maths.cpp`'s scene doesn't change, unless CORE-MATH had
a bug: each function has one right answer.
