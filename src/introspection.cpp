#include <mote/introspection.h>

#if MOTE_WITH_SONDE
#  include <sonde/embedded.h>
#  include <sonde/threadport.h>
#endif

namespace mote {

#if MOTE_WITH_SONDE

struct Introspection::Private
{
    Private(std::string name, std::string version)
        : server(std::move(name), std::move(version)), port("game-loop")
    {
    }

    Sonde::EmbeddedServer server;
    Sonde::ThreadPort port;
    bool running = false;
};

Introspection::Introspection(std::string name, std::string version)
    : d(std::make_unique<Private>(std::move(name), std::move(version)))
{
    d->server.setInstructions(
            "A game built on the Mote engine. The game loop's state is on the port "
            "\"game-loop\", which runs agents' requests once a frame.");
    d->running = d->server.start();
}

Introspection::~Introspection() = default;

bool Introspection::running() const noexcept
{
    return d->running;
}

void Introspection::pump()
{
    d->port.pump();
}

#else

struct Introspection::Private
{
};

Introspection::Introspection(std::string, std::string) { }

Introspection::~Introspection() = default;

bool Introspection::running() const noexcept
{
    return false;
}

void Introspection::pump() { }

#endif

} // namespace mote
