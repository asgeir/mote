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
    // Scrolls (design 0012, D1): light, and quick to burn, straight to flame.
    m.add({ .name = "paper",
            .state = mote::State::solid,
            .density = 0.8f,
            .colours = { mote::rgb(232, 224, 196), mote::rgb(222, 212, 182),
                         mote::rgb(240, 234, 210) } });
    m.add({ .material = "paper",
            .neighbour = "fire",
            .material_becomes = "fire",
            .probability = 0.3f });
    m.add({ .material = "paper",
            .neighbour = "embers",
            .material_becomes = "fire",
            .probability = 0.2f });
    m.add({ .material = "acid",
            .neighbour = "paper",
            .material_becomes = "air",
            .neighbour_becomes = "air",
            .probability = 0.2f });
    // Acid slimes (design 0013, D6): a little heavier than water, and nothing acid eats.
    m.add({ .name = "slime",
            .state = mote::State::solid,
            .density = 1.1f,
            .colours = { mote::rgb(150, 214, 96), mote::rgb(136, 200, 84),
                         mote::rgb(164, 226, 110) } });
    // Drains (design 0014, D4): iron grates in the floor that liquid beside them drains
    // into. Nothing eats or burns them.
    m.add({ .name = "drain",
            .state = mote::State::solid,
            .density = 7.8f,
            .colours = { mote::rgb(70, 74, 80), mote::rgb(60, 64, 70), mote::rgb(82, 86, 92) } });
    // The amulet (design 0016, D5): heavy, and nothing eats or burns it.
    m.add({ .name = "gold",
            .state = mote::State::solid,
            .density = 19.3f,
            .colours = { mote::rgb(230, 190, 60), mote::rgb(244, 210, 90),
                         mote::rgb(210, 168, 44) } });
    for (const char *liquid : { "water", "oil", "acid" }) {
        m.add({ .material = "drain",
                .neighbour = liquid,
                .neighbour_becomes = "air",
                .probability = 0.05f });
    }
    return m;
}

} // namespace roguelike
