// The unit tests' main: Catch2's, with the chaos test's options (design 0073, D5 and D6).
//
//   mote-tests --chaos-seeds 200           the chaos test with 200 seeds more, from 21
//   mote-tests --chaos-seeds 200 --chaos-from 1000
//   mote-tests --replay FILE               replays the calls in FILE, and cuts them down
//   mote-tests --cut FILE                  cuts down calls that crash, each try a process

#include "chaos_options.h"

#include <catch2/catch_session.hpp>

namespace mote::chaos {
Options options; // NOLINT(cppcoreguidelines-avoid-non-const-global-variables): set by main alone
} // namespace mote::chaos

int main(int argc, char *argv[])
{
    using Catch::Clara::Opt;
    mote::chaos::Options &o = mote::chaos::options;
    o.program = argv[0];
    Catch::Session session;
    session.cli(session.cli()
                | Opt(o.seeds, "count")["--chaos-seeds"](
                        "the chaos test: run this many seeds more than its own 20")
                | Opt(o.from, "seed")["--chaos-from"]("the chaos test: the first seed more")
                | Opt(o.replay, "file")["--replay"](
                        "the chaos test: replay the calls in the file, and cut them down")
                | Opt(o.cut, "file")["--cut"](
                        "the chaos test: cut down calls that crash, each try in a new process")
                | Opt(o.no_cut)["--no-cut"]("with --replay: don't cut down"));
    if (const int error = session.applyCommandLine(argc, argv); error != 0)
        return error;
    // The replay and the cutting are test cases of their own, hidden from a plain run.
    if (!o.replay.empty())
        session.configData().testsOrTags = { "[.chaos-replay]" };
    if (!o.cut.empty())
        session.configData().testsOrTags = { "[.chaos-cut]" };
    return session.run();
}
