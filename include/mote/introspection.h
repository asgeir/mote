#pragma once

#include <memory>
#include <string>

namespace mote {

/// Whether this build of the engine has Sonde in it (design 0002, D4).
constexpr bool introspection_available() noexcept
{
#if MOTE_WITH_SONDE
    return true;
#else
    return false;
#endif
}

/// Sonde in a game: the server an agent connects to, and the port on the game loop's
/// thread through which it sees the engine's state. Make one at the top of main(),
/// before the window, and keep it until main() returns. Call pump() once a frame, at the
/// top, while the game's state is consistent.
///
/// In a build without Sonde every member does nothing, so a game needs no #if.
class Introspection
{
public:
    Introspection(std::string name, std::string version);
    ~Introspection();
    Introspection(const Introspection &) = delete;
    Introspection &operator=(const Introspection &) = delete;

    /// True when Sonde's server started and is listening.
    bool running() const noexcept;

    /// Runs what agents asked of the game loop since the last call.
    void pump();

private:
    struct Private;
    std::unique_ptr<Private> d;
};

} // namespace mote
