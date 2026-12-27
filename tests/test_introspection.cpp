#include <mote/introspection.h>
#include <mote/marks.h>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>

TEST_CASE("introspection_available() follows MOTE_WITH_SONDE")
{
    STATIC_REQUIRE(mote::introspection_available() == bool(MOTE_WITH_SONDE));
}

TEST_CASE("MOTE_MARK takes a name and a numeric id, as a statement")
{
    const std::uint64_t tick = 7;
    if (tick > 0)
        MOTE_MARK("test.mark", tick);
    else
        MOTE_MARK("test.other", tick);
    SUCCEED();
}

#if !MOTE_WITH_SONDE
TEST_CASE("Without Sonde, Introspection does nothing and isn't running")
{
    mote::Introspection introspection("mote-tests", "0");
    introspection.pump();
    CHECK_FALSE(introspection.running());
}
#endif
