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
    // Potion bottles (design 0009, D7): they shatter into shards that stay.
    m.add({ .name = "glass",
            .state = mote::State::solid,
            .density = 2.5f,
            .colours = { mote::rgb(176, 214, 226), mote::rgb(196, 228, 236),
                         mote::rgb(160, 200, 214) } });
    // A poison potion's cloud: a little heavier than smoke, and it fades.
    m.add({ .name = "poison_gas",
            .state = mote::State::gas,
            .density = 0.0007f,
            .colours = { mote::rgb(120, 180, 60), mote::rgb(140, 196, 70),
                         mote::rgb(104, 160, 52) },
            .spread = 2,
            .lifetime = 200,
            .lifetime_variation = 55 });
    return m;
}

} // namespace roguelike
