#include <mote/version.h>

namespace mote {

std::string_view version() noexcept
{
    return MOTE_VERSION;
}

} // namespace mote
