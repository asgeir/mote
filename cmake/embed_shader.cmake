# Writes a shader's SPIR-V and MSL into a header (design 0019, D1); run by
# mote_add_shaders() with SPV, MSL, ID and OUT set.
file(READ "${SPV}" spv HEX)
string(LENGTH "${spv}" digits)
math(EXPR bytes "${digits} / 2")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," spv "${spv}")
string(REGEX REPLACE "((0x..,){16})" "\\1\n    " spv "${spv}")
file(READ "${MSL}" msl)
file(WRITE "${OUT}" "// Made by cmake/embed_shader.cmake from ${ID}: don't edit.
#pragma once

#include <array>
#include <string_view>

namespace mote::shaders {

inline constexpr std::array<unsigned char, ${bytes}> ${ID}_spv = {
    ${spv}
};

inline constexpr std::string_view ${ID}_msl = R\"msl(${msl})msl\";

} // namespace mote::shaders
")
