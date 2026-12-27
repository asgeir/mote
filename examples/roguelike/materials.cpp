#include "materials.h"

namespace roguelike {

mote::Materials materials()
{
    mote::Materials m = mote::standard_materials();
    m.add({ .name = "flesh",
            .state = mote::State::solid,
            .density = 0.9f,
            .colours = { mote::rgb(224, 172, 138), mote::rgb(214, 160, 128),
                         mote::rgb(232, 182, 150) } });
    return m;
}

} // namespace roguelike
