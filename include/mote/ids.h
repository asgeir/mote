#pragma once

#include <cstdint>

namespace mote {

/// A rigid body's id (design 0005): stable while the body lives, never reused. 0 is none.
enum class BodyId : std::uint32_t { none = 0 };

/// A trigger's id (design 0039): stable while the trigger lives, never reused. 0 is none.
enum class TriggerId : std::uint32_t { none = 0 };

/// The categories a body may be in (design 0014, D5): bits that a query's mask picks
/// out. Bodies start in `body`, characters in `character`; the terrain is `terrain`.
namespace category {
constexpr std::uint32_t terrain = 1;
constexpr std::uint32_t body = 2;
constexpr std::uint32_t character = 4;
} // namespace category

} // namespace mote
