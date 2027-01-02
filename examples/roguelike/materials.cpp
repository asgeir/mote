#include "materials.h"

#include <cstdint>
#include <utility>
#include <vector>

namespace roguelike {

namespace {

void add_brazier(mote::Materials &m)
{
    // A brazier's coals (design 0022, D5): they glow as embers do and never burn away,
    // and give off fire into the air above them, so its flames start at random.
    m.add({ .name = "coals",
            .state = mote::State::solid,
            .density = 1.2f,
            .colours = { mote::rgb(200, 70, 25), mote::rgb(240, 120, 35), mote::rgb(150, 45, 20) },
            .glow = { 0.7f, 0.28f, 0.06f },
            .flicker = { .amount = 0.3f, .rate = 3, .size = 2 },
            // Now and then a spark flies up off them (design 0025, D10): the engine's,
            // a visual particle that glows, rises on their heat and dies out.
            .emits = mote::Emits{ .particle = "spark", .chance = 1, .vy = -8, .spread = 4 },
            .heat = 0.6f,
            .hardness = 3 });
    m.add({ .material = "coals",
            .neighbour = "air",
            .neighbour_becomes = "fire",
            .probability = 0.35f });
    // A wisp of smoke now and then, rather than a room full of it: the fuel gives off
    // smoke, not the fire (design 0037, D4).
    m.add({ .material = "coals",
            .neighbour = "air",
            .neighbour_becomes = "smoke",
            .probability = 0.002f });
    m.add({ .material = "coals",
            .neighbour = "water",
            .material_becomes = "stone",
            .probability = 0.3f });
}

/// Visual particles (design 0025, D10): dust in the light, drips from wet ceilings, a
/// broken bottle's glass, and the aim (design 0058). The floor script drips, and the potions' break throws shards.
void add_particles(mote::Materials &m)
{
    m.add_particle({ .name = "mote",
                     .colours = { mote::rgb(200, 190, 160), mote::rgb(176, 168, 146),
                                  mote::rgb(214, 206, 180) },
                     .life = 240,
                     .life_variation = 240,
                     .gravity = 0.01f,
                     .drag = 0.05f,
                     .wind = 1,
                     .touch = mote::Touch::stop });
    m.add_particle({ .name = "drip",
                     .colours = { mote::rgb(90, 140, 214), mote::rgb(120, 166, 226) },
                     .life = 180,
                     .gravity = 1,
                     .drag = 0.01f,
                     .wind = 0.05f,
                     .touch = mote::Touch::vanish });
    // The aim's arrow and a held throw's arc (design 0058, D7, D8): made again each tick,
    // still, a little glow so that they are seen in the dark.
    m.add_particle({ .name = "aim",
                     .colours = { mote::rgb(214, 226, 240) },
                     .life = 1,
                     .gravity = 0,
                     .drag = 0,
                     .wind = 0,
                     .touch = mote::Touch::vanish,
                     .glow = { 0.10f, 0.11f, 0.13f } });
    m.add_particle({ .name = "shard",
                     .colours = { mote::rgb(176, 214, 226), mote::rgb(196, 228, 236),
                                  mote::rgb(160, 200, 214) },
                     .life = 50,
                     .life_variation = 40,
                     .gravity = 1,
                     .drag = 0.01f,
                     .wind = 0.1f,
                     .touch = mote::Touch::bounce,
                     .bounce = 0.4f,
                     .friction = 0.4f });
    // Mist off a pool's face (design 0025, D10; design 0067, D3): pale, rising slowly on
    // the air and carried by the wind, gone in a few seconds.
    m.add_particle({ .name = "mist",
                     .colours = { mote::rgb(176, 190, 204), mote::rgb(196, 206, 216),
                                  mote::rgb(160, 176, 192) },
                     .life = 90,
                     .life_variation = 90,
                     .gravity = -0.2f,
                     .drag = 0.04f,
                     .wind = 1,
                     .touch = mote::Touch::vanish });
}

/// The standard water, changed (design 0067, D3): it mists over its open face.
void mist_water(mote::Materials &m)
{
    mote::MaterialDef water = m[m.id("water")];
    water.emits = mote::Emits{ .particle = "mist", .chance = 0.1f, .vy = -3, .spread = 1.5f };
    m.replace(std::move(water));
}

/// The dungeon's built walls (design 0023, D7): courses of bricks, a shade each, in
/// mortar that stands lower, with their edges rounded.
void add_brick(mote::Materials &m)
{
    m.add({ .name = "brick",
            .state = mote::State::solid,
            .density = 2.2f,
            .colours = { mote::rgb(62, 58, 56), mote::rgb(112, 82, 70), mote::rgb(100, 74, 64),
                         mote::rgb(122, 90, 76) },
            .pattern = { "1111111033333330", "1131111033333330", "0000000000000000",
                         "2220111111102222", "2220111111102222", "0000000000000000" },
            .heights = { 0.15f, 1, 1, 0.95f },
            .relief = 0.6f,
            .bevel = 1,
            .rim = { .top = { .tint = { 1.12f, 1.1f, 1.08f }, .depth = 1 },
                     .bottom = { .tint = { 0.75f, 0.75f, 0.78f }, .depth = 1 } },
            // Dust motes drift off its faces (design 0025, D10), seen only in the light.
            .emits = mote::Emits{ .particle = "mote", .chance = 0.02f, .spread = 0.5f },
            .hardness = 30 });
    m.add({ .material = "acid",
            .neighbour = "brick",
            .material_becomes = "air",
            .neighbour_becomes = "air",
            .probability = 0.04f });
}

/// Moss and glowcaps (design 0024, D9): coatings on the walls. Moss spreads from where the
/// floor seeds it, near water, and burns quickly: it smoulders, giving off flames, and
/// burns out. Glowcaps light the deeper floors faintly; water drowns them into moss.
void add_coatings(mote::Materials &m)
{
    m.add_coating(
            { .name = "moss",
              .colours = { mote::rgb(70, 112, 52), mote::rgb(86, 128, 60), mote::rgb(58, 96, 46) },
              .grows_on = { "brick", "stone" },
              .growth = 0.25f });
    m.add_coating(
            { .name = "smoulder",
              .colours = { mote::rgb(255, 140, 50), mote::rgb(200, 70, 30), mote::rgb(90, 40, 30) },
              .glow = { 0.9f, 0.4f, 0.12f } });
    m.add_coating({ .name = "glowcap",
                    .colours = { mote::rgb(150, 200, 230), mote::rgb(120, 180, 220),
                                 mote::rgb(176, 216, 240) },
                    .grows_on = { "brick", "stone" },
                    .growth = 0.1f,
                    .most = 5,
                    .glow = { 0.12f, 0.24f, 0.4f } });
    for (const char *coating : { "moss", "glowcap" }) {
        m.add({ .coating = coating,
                .neighbour = "fire",
                .coating_becomes = "smoulder",
                .probability = 0.3f });
        m.add({ .coating = coating,
                .neighbour = "embers",
                .coating_becomes = "smoulder",
                .probability = 0.1f });
    }
    // Beside the air it burns out, in about 3 seconds, and gives off flames.
    m.add({ .coating = "smoulder",
            .neighbour = "air",
            .coating_becomes = "none",
            .probability = 0.005f });
    m.add({ .coating = "smoulder",
            .neighbour = "air",
            .neighbour_becomes = "fire",
            .probability = 0.2f });
    m.add({ .coating = "smoulder",
            .neighbour = "water",
            .coating_becomes = "none",
            .probability = 0.5f });
    m.add({ .coating = "glowcap",
            .neighbour = "water",
            .coating_becomes = "moss",
            .probability = 0.01f });
}

/// What lasts of what was carried: the amulet's gold, and a dead adventurer's bones.
void add_keepsakes(mote::Materials &m)
{
    // The amulet (design 0016, D5): heavy, and nothing eats or burns it.
    m.add({ .name = "gold",
            .state = mote::State::solid,
            .density = 19.3f,
            .colours = { mote::rgb(230, 190, 60), mote::rgb(244, 210, 90),
                         mote::rgb(210, 168, 44) },
            .hardness = 40 });
    // A dead adventurer's remains (design 0051, D5): pale, and hard enough to last.
    m.add({ .name = "bone",
            .state = mote::State::solid,
            .density = 1.9f,
            .colours = { mote::rgb(226, 218, 196), mote::rgb(212, 204, 182),
                         mote::rgb(236, 230, 210) },
            .hardness = 30 });
    // Acid eats bone, slowly (design 0072, D4): a heap the necromancer would raise the dead
    // from can be taken from him.
    m.add({ .material = "acid",
            .neighbour = "bone",
            .material_becomes = "air",
            .neighbour_becomes = "air",
            .probability = 0.04f });
}

/// The mountain's snow and ice (design 0052, D6). Loose snow is a powder that piles; beside
/// packed snow, stone or ice it packs, now and then, into a solid of the same look, so a
/// pile packs from the ground up and fresh snow sticks to a packed edge, and overhangs.
/// All three melt to water beside fire, embers, a brazier's coals or a torch.
void add_snow(mote::Materials &m)
{
    m.add({ .name = "snow",
            .state = mote::State::powder,
            .density = 0.4f,
            .colours = { mote::rgb(236, 240, 246), mote::rgb(224, 230, 240),
                         mote::rgb(244, 246, 250) },
            .friction = 0.5f,
            .hardness = 1 });
    m.add({ .name = "packed snow",
            .state = mote::State::solid,
            .density = 0.6f,
            .colours = { mote::rgb(226, 232, 242), mote::rgb(214, 222, 234),
                         mote::rgb(234, 238, 246) },
            .hardness = 4 });
    m.add({ .name = "ice",
            .state = mote::State::solid,
            .density = 0.92f,
            .colours = { mote::rgb(170, 206, 230), mote::rgb(156, 196, 224),
                         mote::rgb(186, 216, 236) },
            .clarity = 0.6f,
            .hardness = 10 });
    for (const char *under : { "packed snow", "stone", "ice" }) {
        m.add({ .material = "snow",
                .neighbour = under,
                .material_becomes = "packed snow",
                .probability = 0.004f });
    }
    for (const char *cold : { "snow", "packed snow", "ice" }) {
        for (const auto &[hot, chance] :
             { std::pair{ "fire", 0.2f }, std::pair{ "embers", 0.1f }, std::pair{ "coals", 0.1f },
               std::pair{ "pitch", 0.05f } }) {
            m.add({ .material = cold,
                    .neighbour = hot,
                    .material_becomes = "water",
                    .probability = chance });
        }
    }
}

/// Drains (design 0014, D4): iron grates in the floor that liquid beside them drains into.
/// Nothing eats or burns them.
/// The volcano's (design 0081, D2): lava in a pool that holds its heat, so it lights the
/// hall and never sets, and throws no blobs, which would land as more of it; and ash, on
/// the flank where snow lies on the mountain.
void add_volcano(mote::Materials &m)
{
    mote::MaterialDef held = m[m.id("lava")];
    held.name = "held lava";
    held.hold = true;
    held.bursts = 0;
    m.add(held);
    m.add({ .material = "held lava",
            .neighbour = "water",
            .material_becomes = "held lava",
            .neighbour_becomes = "steam",
            .probability = 0.05f });
    m.add({ .name = "ash",
            .state = mote::State::powder,
            .density = 0.6f,
            .colours = { mote::rgb(92, 90, 88), mote::rgb(80, 78, 77), mote::rgb(104, 101, 98) },
            .friction = 0.4f,
            .hardness = 1 });
}

void add_drain(mote::Materials &m)
{
    m.add({ .name = "drain",
            .state = mote::State::solid,
            .density = 7.8f,
            .colours = { mote::rgb(70, 74, 80), mote::rgb(60, 64, 70), mote::rgb(82, 86, 92) },
            .hardness = 60 });
    for (const char *liquid : { "water", "oil", "acid" }) {
        m.add({ .material = "drain",
                .neighbour = liquid,
                .neighbour_becomes = "air",
                .probability = 0.05f });
    }
}

/// The lost city's vines (design 0071, D5): thin strands of a green solid, hanging from
/// the canopy and the ruins' ceilings. They burn quickly, as moss does, flaring into fire,
/// and acid eats them. A swing cuts them (sword.lua). Light and sight pass through.
void add_vines(mote::Materials &m)
{
    m.add({ .name = "vine",
            .state = mote::State::solid,
            .density = 0.6f,
            .colours = { mote::rgb(58, 118, 44), mote::rgb(74, 134, 52), mote::rgb(46, 100, 38) },
            // Strands, with gaps between them: the eye and the light see through a curtain.
            .clarity = 0.8f,
            .hardness = 2 });
    for (const auto &[hot, chance] : { std::pair{ "fire", 0.3f }, std::pair{ "embers", 0.1f } }) {
        m.add({ .material = "vine",
                .neighbour = hot,
                .material_becomes = "fire",
                .probability = chance });
    }
    m.add({ .material = "acid",
            .neighbour = "vine",
            .material_becomes = "air",
            .neighbour_becomes = "air",
            .probability = 0.06f });
}

} // namespace

/// The world map's tiles (design 0049, D1): solids that neither fall nor react, a colour
/// each, drawn a tile to 4 x 4 cells. Named "map ..." so no other material is taken for
/// one.
void add_map(mote::Materials &m)
{
    const auto tile = [&m](const char *name, std::vector<std::uint32_t> colours) {
        m.add({ .name = name,
                .state = mote::State::solid,
                .density = 3,
                .colours = std::move(colours),
                .hardness = 1000 });
    };
    tile("map water", { mote::rgb(40, 72, 120), mote::rgb(44, 78, 128) });
    tile("map sand", { mote::rgb(214, 196, 140), mote::rgb(204, 186, 130) });
    tile("map grass", { mote::rgb(104, 150, 72), mote::rgb(96, 142, 66), mote::rgb(112, 158, 78) });
    tile("map forest", { mote::rgb(48, 98, 52), mote::rgb(40, 88, 46), mote::rgb(58, 108, 58) });
    tile("map jungle", { mote::rgb(30, 110, 60), mote::rgb(24, 96, 52), mote::rgb(40, 124, 66) });
    tile("map marsh", { mote::rgb(84, 108, 88), mote::rgb(70, 96, 92), mote::rgb(92, 116, 82) });
    tile("map hills",
         { mote::rgb(140, 130, 90), mote::rgb(128, 118, 82), mote::rgb(150, 140, 98) });
    tile("map mountain",
         { mote::rgb(120, 116, 116), mote::rgb(104, 100, 102), mote::rgb(136, 132, 130) });
    tile("map snow", { mote::rgb(232, 236, 240), mote::rgb(220, 226, 232) });
    tile("map road", { mote::rgb(150, 112, 72), mote::rgb(140, 104, 66) });
    tile("map dungeon", { mote::rgb(30, 26, 30), mote::rgb(70, 30, 30) });
    tile("map camp", { mote::rgb(230, 140, 40), mote::rgb(250, 190, 70) });
    tile("map temple", { mote::rgb(200, 150, 230), mote::rgb(170, 110, 210) });
    tile("map city", { mote::rgb(230, 214, 120), mote::rgb(196, 176, 90) });
    // The necromancer's tower, and the land its blight has taken (design 0072, D5).
    tile("map tower", { mote::rgb(90, 40, 110), mote::rgb(60, 24, 80) });
    tile("map blight", { mote::rgb(76, 56, 88), mote::rgb(66, 48, 78), mote::rgb(86, 64, 98) });
    tile("map party", { mote::rgb(250, 250, 250) });
}

mote::Materials materials()
{
    mote::Materials m = mote::standard_materials();
    m.add({ .name = "flesh",
            .state = mote::State::solid,
            .density = 0.9f,
            .colours = { mote::rgb(224, 172, 138), mote::rgb(214, 160, 128),
                         mote::rgb(232, 182, 150) },
            .hardness = 4 });
    // What the characters' figures are drawn in (design 0043), besides flesh and slime: the
    // player's tunic, the people's leather, the dark of eyes, hair and boots, a goblin's
    // skin and a rat's fur. A character's cells are its capsule's weight whatever they
    // are; these matter once it shatters, as its pieces.
    const auto cloth = [&m](const char *name, std::uint32_t a, std::uint32_t b, std::uint32_t c) {
        m.add({ .name = name,
                .state = mote::State::solid,
                .density = 0.9f,
                .colours = { a, b, c },
                .hardness = 4 });
    };
    cloth("cloth", mote::rgb(70, 96, 168), mote::rgb(62, 86, 156), mote::rgb(80, 108, 180));
    cloth("leather", mote::rgb(132, 92, 56), mote::rgb(120, 82, 50), mote::rgb(144, 102, 64));
    cloth("eye", mote::rgb(40, 30, 28), mote::rgb(34, 26, 24), mote::rgb(46, 36, 32));
    cloth("goblin skin", mote::rgb(118, 156, 76), mote::rgb(106, 144, 68), mote::rgb(128, 168, 86));
    cloth("fur", mote::rgb(124, 112, 100), mote::rgb(112, 100, 90), mote::rgb(136, 124, 110));
    cloth("robe", mote::rgb(56, 34, 72), mote::rgb(48, 28, 62), mote::rgb(66, 42, 84));
    // Mail, blades and axe heads (design 0055): grey, heavy, and nothing eats or burns it.
    m.add({ .name = "iron",
            .state = mote::State::solid,
            .density = 7.8f,
            .colours = { mote::rgb(150, 156, 166), mote::rgb(132, 138, 148),
                         mote::rgb(168, 174, 182) },
            .hardness = 20 });
    // Potion bottles (design 0009, D7): they shatter into shards that stay. Light passes
    // them (design 0020).
    m.add({ .name = "glass",
            .state = mote::State::solid,
            .density = 2.5f,
            .colours = { mote::rgb(176, 214, 226), mote::rgb(196, 228, 236),
                         mote::rgb(160, 200, 214) },
            .clarity = 0.9f,
            .hardness = 4 });
    // A torch's head (design 0020): it glows and flickers like fire, and never burns away.
    m.add({ .name = "pitch",
            .state = mote::State::solid,
            .density = 1.1f,
            .colours = { mote::rgb(255, 190, 90), mote::rgb(255, 150, 60),
                         mote::rgb(240, 120, 40) },
            .glow = { 1.4f, 0.8f, 0.35f },
            .flicker = { .amount = 0.5f,
                         .colour = mote::Colour{ 1.2f, 0.4f, 0.1f },
                         .rate = 6,
                         .size = 4 },
            .hardness = 3 });
    add_particles(m);
    mist_water(m);
    add_brazier(m);
    add_brick(m);
    add_coatings(m);
    add_map(m);
    // A potion of darkvision (design 0020): a pale liquid with a faint glow of its own.
    // Touching it gives darkvision, as drinking it does.
    m.add({ .name = "elixir",
            .state = mote::State::liquid,
            .density = 1.0f,
            .colours = { mote::rgb(170, 150, 220), mote::rgb(180, 162, 228),
                         mote::rgb(158, 140, 210) },
            .spread = 4,
            .glow = { 0.12f, 0.1f, 0.25f },
            .clarity = 0.9f });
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
                         mote::rgb(240, 234, 210) },
            .hardness = 1 });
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
                         mote::rgb(164, 226, 110) },
            .hardness = 2 });
    add_drain(m);
    add_keepsakes(m);
    add_snow(m);
    add_volcano(m);
    add_vines(m);
    return m;
}

} // namespace roguelike
