#pragma once

#include <string>

namespace mote::chaos {

/// The chaos test's options, from the command line (tests/main.cpp).
struct Options
{
    std::string program; ///< argv[0], for --cut's processes
    int seeds = 0; ///< seeds more than the test's own 20
    int from = 21; ///< the first of them
    std::string replay; ///< a file of calls to replay
    std::string cut; ///< a file of calls that crash, to cut down
    bool no_cut = false; ///< with replay: only replay
};

extern Options options; // NOLINT(cppcoreguidelines-avoid-non-const-global-variables)

} // namespace mote::chaos
