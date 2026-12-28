# 0029: Faster CI

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Implemented in** | "Implement design 0029: faster CI" (2026-12-28) |
| **Updates** | [0002](0002-layout-build-and-dependencies.md) (the `ci` preset's build, and CI's caches), [0004](0004-macos-checks-from-the-developers-mac.md) (when the hosted macOS job runs) |

## Summary

A pull request's Linux check takes 4 to 7 minutes. Nearly all of that is `check.py
pre-push`, and most of that is the unit tests and clang-tidy. The tests are slow because
the `ci` preset builds them without optimisation: built at `-O1`, the whole suite runs in
8.4 s on a Mac instead of 65 s, and the two slowest tests run ten times faster. This
document builds the `ci` preset at `-O1`, and caches what clang-tidy found clean and what
the compiler built, so that a pull request's check takes about two minutes. A change to
documentation alone skips the build. And the hosted macOS job, which today fails on `main`
more often than it runs because no runner takes it, runs once a week instead of after
every merge.

## Motivation

We wait for CI at every merge: each of today's pull requests waited 4 to 7 minutes for
the Linux check. Six of them, step by step (in seconds):

| Run | Kind | Set-up | Build | Unit tests | clang-tidy | Whole job |
|---|---|---|---|---|---|---|
| #58 | a dependency | 46 | 30 | 86 | 87 | 4.2 min |
| #59 | code | 40 | 36 | 144 | 115 | 5.7 min |
| #60 | documents | 42 | 33 | 99 | 92 | 4.5 min |
| #61 | code | 38 | 35 | 148 | 113 | 5.7 min |
| #62 | documents | 53 | 44 | 182 | 142 | 7.2 min |
| #63 | code | 26 | 30 | 107 | 89 | 4.3 min |

"Set-up" is everything before `check.py`: the apt packages (18–24 s), vcpkg and its
cache (10–13 s), the tools. The other columns are `check.py pre-push`'s own steps.

- **The unit tests' time is two tests.** ctest runs eight at once, and the suite takes as
  long as its slowest test, plus when it started. In #62 "a fountain gives its budget, and
  no more, across a reload" took 138 s and started 44 s in; "A tick is deterministic"
  took 115 s. Run alone on a Mac, they take 46 s and 27.5 s.
- **Those tests spend their time on light.** Sampled on a Mac (`sample`, 8 to 10 s each),
  the fountain test spends 70% of its time in `light_step` and 23% in `step_specks`, and
  the grid 5%; the determinism test 54% in light, 12% in specks and 33% in the grid. Both
  are built at `-O0`, as all of the `ci` preset is (`CMAKE_BUILD_TYPE=Debug`).
- **Built at `-O1`** (a spike, in a scratch build directory): the fountain test takes
  4.5 s, the determinism test 3.6 s, and the whole suite 8.4 s instead of 65 s, with every
  test passing. A clean build of Mote's own code (`-j4`) takes 14.5 s instead of 10.8 s.
- **clang-tidy checks every file, every time:** 87–142 s, for changes that touch a few
  files or none.
- **A pull request that changes only documents runs it all:** #60 and #62, the designs of
  0027 and 0028, took 4½ and 7 minutes to check Markdown.
- **`main` fails when no macOS runner comes.** After a merge, the push to `main` runs the
  hosted macOS job too (design 0004). Today, 3 of its 5 runs never started: each was
  cancelled after 15 minutes with "The job was not acquired by Runner of type hosted even
  after multiple attempts", and GitHub's note that macOS arm64 runners are short. So
  `main`'s commit shows a failed check with nothing wrong, and the two that ran found
  nothing the pull request's `macos-local` hadn't.

### Goals

- A pull request that changes code is checked in about 2 minutes.
- One that changes only documents is checked in under a minute.
- `main` shows a failed check only when something is wrong.
- What the pre-push hook runs is still what CI runs (design 0002), and gets faster too.

### Non-goals

- Faster tests by changing the engine. That light dominates a test that never looks at
  it is worth a look (see open questions), but that is the engine's design, not CI's.
- New platforms or sanitizers in CI.

## Prior art

- **Sonde's CI, [design 0097, "Faster checks"](https://github.com/asgeir/sonde/blob/master/docs/design/0097-faster-checks.md)**
  and its tools: *used* as the model. Read on GitHub:
  - [`tools/tidy_cache.py`](https://github.com/asgeir/sonde/blob/master/tools/tidy_cache.py):
    a cache in front of clang-tidy. A file's key hashes clang-tidy's version, its
    arguments, the `.clang-tidy` files, the compile command and the preprocessed source, so
    a change to any header it includes changes the key. Only a clean result is kept.
    *Used* (D2), copied.
  - [`.github/workflows/ci.yml`](https://github.com/asgeir/sonde/blob/master/.github/workflows/ci.yml):
    ccache through `hendrikmuhs/ccache-action`, keyed by job and platform, 500 MB.
    *Used* (D3).
  - [`tools/ci_changes.py`](https://github.com/asgeir/sonde/blob/master/tools/ci_changes.py):
    a first job that says whether a change is documentation only, so that only lint runs.
    *Used in part* (D4): Mote has one job and `check.py` already knows its code paths, so
    the test can live there.
  - Its implementation notes: a pull request reads only the caches its own branch and the
    default branch saved, never another pull request's, so `main` has to build to keep
    them fresh. *Used* (D3): `main`'s push builds.
  - [`tools/ci_build_report.py`](https://github.com/asgeir/sonde/blob/master/tools/ci_build_report.py):
    the slowest steps from ninja's log and a configure profile. *Not used*: it earned its
    place in Sonde finding what sccache didn't cache on Windows; here `check.py` already
    prints each step's time and ctest each test's.
- **[`hendrikmuhs/ccache-action`](https://github.com/hendrikmuhs/ccache-action)**, its
  README: restores and saves ccache's directory with the Actions cache, under a key you
  give, with a size limit. *Used* (D3).
- **CMake's [`COST`](https://cmake.org/cmake/help/latest/prop_test/COST.html) test
  property:** ctest starts the costliest tests first, learning their cost from earlier runs
  in the same build directory, which a fresh CI build doesn't have. *Not used*: with D1 the
  slowest test takes seconds, so the order no longer matters much.
- **GCC's [`-Og`](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html#index-Og):**
  "optimize debugging experience", which leaves out more than `-O1` does. In Clang, `-Og`
  is `-O1`. *Considered* in D1.

## Decisions

### D1. How the `ci` preset is built

- **A (recommended): Debug with `-O1`.** The preset keeps `CMAKE_BUILD_TYPE=Debug`, so
  assertions stay and so does `-g`, and adds `-O1`. The tests run about 8 times faster on
  the Mac (65 s → 8.4 s). The build costs about a third more. The `dev` preset stays at
  `-O0`, for the debugger. Its cost: CI no longer checks the `-O0` build that `dev`
  makes, though it builds the same code.
- B: `-Og`. GCC optimises less than at `-O1`, so Linux, the slow runner, gains less;
  Clang makes `-Og` into `-O1`.
- C: `RelWithDebInfo`. Faster still, but it defines `NDEBUG`, which takes the assertions
  out, and the tests rely on them.
- D: stay at `-O0`, and shorten the slow tests (fewer ticks, or light off). Each
  test is then a judgement, and new slow tests keep coming.

*Decided (2026-12-28):* A, as recommended.

### D2. clang-tidy

- **A (recommended): a cache of the files it found clean,** Sonde's `tidy_cache.py`
  copied into `tools/`. `run-clang-tidy.py` calls it in place of clang-tidy. A file is
  checked again only when its key, which includes everything it includes, changes. CI
  keeps the cache with `actions/cache`, saved by `main`'s push, and the hook keeps one in
  `.cache/`. A change to a few `.cpp` files checks those; one to a widely included header
  checks what includes it. Findings are never cached.
- B: check only the files the change touches. Misses a file whose header changed, so a
  finding could get into `main`.
- C: run clang-tidy in a job of its own, beside the build and tests. That saves wall time
  but not runner time, and CI would no longer run `check.py pre-push` as the hook does.

*Decided (2026-12-28):* A, as recommended.

### D3. A compiler cache

- **A (recommended): ccache, through `hendrikmuhs/ccache-action`,** keyed by platform,
  500 MB, with `CMAKE_CXX_COMPILER_LAUNCHER=ccache`. A pull request reads `main`'s cache,
  so `main`'s push builds as now, which saves it. The build, 30–44 s now and about a third
  more after D1, goes to a few seconds when little changed. Locally it does nothing unless
  the developer sets the launcher.
- B: no compiler cache. The build is the smallest of the three steps; after D1 and D2 it
  is about half of what is left.

*Decided (2026-12-28):* A, as recommended.

### D4. A change to documentation only

- **A (recommended): `check.py pre-push` skips the code steps when nothing pushed is code.**
  Code is what `checks.toml`'s `code_paths` already names. The steps marked `when_code`
  (configure, build, unit tests, clang-tidy) are skipped when no file differs from the
  default branch inside `code_paths`, as at a commit. The documents' checks, secrets and
  format still run. The workflow asks `check.py` first and skips installing the build
  tools, vcpkg and its cache. In the hook, the same rule skips them at a push. The
  pull request's required check is still the one job, and passes.
- B: a separate workflow for documents, Sonde's way, with a first job that decides. Two
  required checks, or a summary job, for one project with one job.
- C: leave it. A documents-only pull request takes as long as the code's, about 2 minutes
  after D1–D3.

*Decided (2026-12-28):* A, as recommended.

### D5. The hosted macOS job

- **A (recommended): once a week, and by hand,** not after each merge. It runs on `main`
  every Monday, and from "Run workflow" on any branch. A pull request is still checked on a
  Mac by `macos-local` (design 0004), on the tree that is merged. The weekly run keeps
  what 0004 wanted from it, a clean Mac without the developer's setup. Its cost: a
  problem only a clean Mac shows is found up to a week later.
- B: after each merge, as now. `main` shows a failure whenever runners are short: 3 times
  out of 5 today.
- C: after each merge, but not marked failed when no runner came. GitHub has no way to
  say so: a job that was never acquired is cancelled, and a cancelled job fails the run.

*Decided (2026-12-28):* A, as recommended.

### D6. The apt packages

- **A (recommended): leave them.** They take 18–24 s. Once, on 2026-12-28, the mirror was
  slow and they took 556 s; that has not recurred.
- B: cache them (`awalsh128/cache-apt-pkgs-action`). Saves about 15 s, and adds an action
  that restores files into the system's directories.
- C: a container image with them installed. Saves the 20 s and the slow mirror, but the
  image has to be built, published and kept up to date.

*Decided (2026-12-28):* A, as recommended.

## Design

Assuming the recommendations.

**The `ci` preset** sets `CMAKE_CXX_FLAGS_DEBUG` and `CMAKE_C_FLAGS_DEBUG` to `-g -O1`.
Nothing else changes: the same warnings as errors, the same tests, Sonde off.

**clang-tidy** runs through `tools/tidy_cache.py`, given to `run-clang-tidy.py` as its
`-clang-tidy-binary`, with the real clang-tidy and the cache's directory in two
environment variables. The cache is in `.cache/clang-tidy/`, which is ignored. The
`clang-tidy` step in `checks.toml` sets them.

**The workflow:**

1. Checkout, Python.
2. `python3 tools/check.py changes`: prints `code=true` or `code=false` to
   `$GITHUB_OUTPUT`. Code is a file inside `code_paths` that differs from the default
   branch, or on `main`, from the commit before.
3. With code only: the apt packages, ccache (`hendrikmuhs/ccache-action`, key
   `ccache-${{ runner.os }}-${{ runner.arch }}`, 500 MB), the clang-tidy cache
   (`actions/cache`, a key with the commit, restored by prefix), vcpkg and its cache,
   configure with `CMAKE_CXX_COMPILER_LAUNCHER=ccache`.
4. Always: clang-format and gitleaks, then `python3 tools/check.py pre-push`, which skips
   the `when_code` steps itself when there is no code.

**The macOS job** is on `schedule` (Mondays at 06:00 UTC) and `workflow_dispatch`. Pushes
to `main` and pull requests run Linux only. A scheduled run that never gets a runner
fails, and the next week's tries again.

**Expected,** from the spike's ratios applied to the Linux runner: set-up 40 s, build 15 s
with ccache (45 s without), unit tests 20–30 s, clang-tidy a few seconds for a small
change. About 2 minutes for a pull request that changes code, and about 40 s for one that
doesn't. The pre-push hook on the Mac: unit tests about 8 s instead of 45–65 s.

## Alternatives considered

- **A faster runner** (GitHub's larger runners): paid, and it hides the `-O0` cost rather
  than removing it.
- **Splitting the suite** into a fast set for pull requests and a slow one for `main`.
  After D1 the whole suite is fast enough to run every time.
- **Keeping ctest's cost data in the cache,** so the slowest tests start first. After D1
  the slowest takes a few seconds.
- **A report of where the build's time goes**, Sonde's `ci_build_report.py`: see prior
  art.

## Implementation notes

"Implement design 0029: faster CI" (2026-12-28).

- **Measured on the Mac** (12 cores), with the `ci` preset at `-O1`: the unit tests take
  6.8 s, against 45–68 s in the pre-push hook before. clang-tidy takes 31.7 s with an empty
  cache, 2.3 s with nothing changed, 12.5 s after a comment added to `src/light.cpp`, and
  18.8 s after one added to `src/world_impl.h`, which most of the engine includes. A
  documentation-only branch's pre-push takes about a second.
- **The configure step runs again when `CMakePresets.json` changes.** It ran only when
  `build/ci` had no `CMakeCache.txt`, so an existing build would have stayed at `-O0`:
  CMake doesn't watch the presets.
- **`.github/` counts as code.** A change to the workflow alone would otherwise skip the
  build that checks it. It also means such a change needs a changelog entry, or the
  trailer `Changelog: none`.
- **`main` always runs everything,** however little changed: its push saves the caches
  that pull requests read (D3). So does the weekly run, which is on `main`. "Run
  workflow" on a documentation-only branch skips the build, as a push of it does.
- **A launcher stays out of `compile_commands.json`.** `tidy_cache.py` preprocesses each
  file with its compile command, which would break if the command began with `ccache`.
  CMake 4.4 leaves `CMAKE_CXX_COMPILER_LAUNCHER` out of it, so the two caches don't meet.
- **Pull requests don't save ccache's cache,** only read `main`'s (`save: false`): each
  would save 500 MB that no other pull request can read, and push `main`'s out of the
  repository's 10 GB.

## Open questions

- **Light in a world nobody looks at.** Two of the slowest tests spend most of their time
  lighting a world that no test looks at. Light could be worked out only when it is read
  (a frame, a sight test). That is a design of its own for the engine, and might make the
  game faster too.
- **Does `-O1` change what a test sees?** A test that passes only by chance at one level of
  optimisation, through floating point, would show it. All 236 pass at `-O1` on the Mac.
  On Linux with GCC, the implementation's pull request will show it.

## References

- Sonde, [design 0097, "Faster checks"](https://github.com/asgeir/sonde/blob/master/docs/design/0097-faster-checks.md).
- [`hendrikmuhs/ccache-action`](https://github.com/hendrikmuhs/ccache-action).
- CMake, the [`COST`](https://cmake.org/cmake/help/latest/prop_test/COST.html) test property.
- GCC, [Options That Control Optimization](https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html).
