#pragma once

#include <string_view>

namespace mote {

/// The engine's version, as "MAJOR.MINOR.PATCH" from CMakeLists.txt.
std::string_view version() noexcept;

} // namespace mote
