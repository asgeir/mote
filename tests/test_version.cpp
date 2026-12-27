#include <mote/version.h>

#include <catch2/catch_test_macros.hpp>

TEST_CASE("version() is the project's version from CMakeLists.txt")
{
    CHECK(mote::version() == MOTE_EXPECTED_VERSION);
}
