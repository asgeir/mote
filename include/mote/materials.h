#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mote {

/// A material's index in its Materials. 0 is air, which every Materials has.
using MaterialId = std::uint16_t;

/// A colour as RGBA bytes in memory, the order the world texture takes.
constexpr std::uint32_t rgb(std::uint8_t r, std::uint8_t g, std::uint8_t b) noexcept
{
    return std::uint32_t{ r } | std::uint32_t{ g } << 8 | std::uint32_t{ b } << 16
            | std::uint32_t{ 0xff } << 24;
}

/// A colour of light, linear, each part from 0 up: 1 is full, more is brighter (design
/// 0020).
struct Colour
{
    float r = 0;
    float g = 0;
    float b = 0;

    bool operator==(const Colour &) const = default;
};

/// How a glow or a light wavers (design 0020, D4): smooth noise in time and space, from
/// the tick, the place and the world's seed only, so it is the same each run.
struct Flicker
{
    float amount = 0; ///< How far the brightness dips, from 0 (steady) to 1.
    /// What the colour moves towards as it dips; by default it keeps its colour.
    std::optional<Colour> colour = { };
    float rate = 6; ///< Changes a second.
    float size = 4; ///< Cells across a patch that wavers together.
};

/// How a material moves (design 0003, D2): the engine has one routine for each.
enum class State : std::uint8_t { solid, powder, liquid, gas };

/// A rim along a material's exposed faces (design 0023, D3): its cells within `depth`
/// cells of such a face are multiplied by `tint`.
struct Rim
{
    Colour tint = { 1, 1, 1 };
    std::uint8_t depth = 0; ///< Cells, at most 4; 0 for no rim.
};

/// A material's rims, one for each way a face looks: up, to a side, and down.
struct Rims
{
    Rim top = { };
    Rim side = { };
    Rim bottom = { };
};

/// A kind of visual particle's index in its Materials (design 0025).
using ParticleId = std::uint16_t;

/// What a visual particle does when it meets a cell that isn't air or a gas (design 0025,
/// D2): it lies there until its life runs out, it bounces, or it is gone.
enum class Touch : std::uint8_t { stop, bounce, vanish };

/// A kind of visual particle (design 0025, D2): a speck the size of a cell, only looked at.
struct ParticleDef
{
    std::string name = { };
    /// One is picked for each speck, unless it takes a cell's colour (D3).
    std::vector<std::uint32_t> colours = { rgb(255, 255, 255) };
    std::uint16_t life = 60; ///< Ticks, and up to this many more at random.
    std::uint16_t life_variation = 0;
    /// How much gravity pulls it: 1 falls as a cell in flight, 0 floats, below 0 rises.
    float gravity = 0;
    float drag = 0.02f; ///< The fraction of its speed it loses a tick.
    float wind = 1; ///< How much the wind carries it, from 0 to 1.
    Touch touch = Touch::vanish;
    float bounce = 0.4f; ///< For Touch::bounce: the speed it keeps off the face.
    float friction = 0.3f; ///< And the speed along the face it loses.
    Colour glow = { };
    Flicker flicker = { };
};

/// How a material emits visual particles (design 0025, D4), on picks among the cells in
/// view.
struct Emits
{
    std::string particle = { };
    float chance = 0; ///< A pick's chance, from 0 to 1.
    bool open = true; ///< Only where it faces air or a gas.
    float vx = 0; ///< Cells a second.
    float vy = 0;
    float spread = 0; ///< Cells a second, at random in each direction.
};

/// A material drawn as flame (design 0027, D6): as one body, through the renderer's flame
/// image, rather than as cells (D1, D3), coloured by its age (D2), and lighting the world by
/// it (D4).
struct Flame
{
    /// Young to old, in light's units: above 1 is brighter than the world's light, and
    /// the tone curve takes it towards white. A cell is at the first while it has more than
    /// its material's `lifetime` left, and goes along them over its last `lifetime` ticks.
    std::vector<Colour> colours = { };
};

/// The coldest and hottest a cell can be, in degrees Celsius (design 0080, D1).
constexpr float absolute_zero = -273.15f;
constexpr float hottest = 100000.0f;

/// A change a material goes through at a temperature (design 0080, D3, D8): past `at`, in
/// degrees Celsius, a cell of it becomes `becomes`, keeping its temperature.
struct Change
{
    float at = 0;
    std::string becomes = { };
};

/// How thick a liquid with a yield is at a temperature (design 0080, D5, D9): its `yield`
/// and `stickiness` at `at` degrees Celsius.
struct Thickness
{
    float at = 0;
    float yield = 1;
    float stickiness = 0;
};

/// One row of the material table.
// Every member has a default, so designated initializers may leave any out (GCC's
// -Wmissing-field-initializers).
struct MaterialDef
{
    std::string name = { };
    State state = State::solid;
    /// Relative: air is 0.001, water 1. Heavier displaces lighter; gases rise through
    /// heavier ones.
    float density = 1.0f;
    /// Picked by each cell's variant when the cell is made.
    std::vector<std::uint32_t> colours = { rgb(255, 0, 255) };
    /// Cells a tick a liquid or gas moves sideways, at most.
    std::uint8_t spread = 0;
    /// Ticks a cell of it lasts, 0 for ever, and how many more at random; at most 255.
    std::uint8_t lifetime = 0;
    std::uint8_t lifetime_variation = 0;
    /// The chance each tick that a cell's lifetime counts down, above 0 and at most 1, so
    /// it lasts `lifetime / ageing` ticks on average: steam and smoke live longer than 255
    /// ticks (design 0037, D2). A flame's colours go by its life, so it keeps 1.
    float ageing = 1.0f;
    /// What it becomes when its lifetime runs out.
    std::string becomes = "air";
    /// The light it gives off (design 0020, D3, D4); none by default.
    Colour glow = { };
    /// The fraction of light a cell of it passes on, from 0 to 1 (design 0020, D4). By
    /// default, by its state: solids and powders 0, liquids 0.9, gases 1.
    std::optional<float> clarity = { };
    Flicker flicker = { };
    /// How much of the light on a cell of it it scatters back to the eye, from 0 to 1, so
    /// that the air round a fire glows (design 0021, D4). By default, by its state: solids
    /// and powders 0, liquids 0.1, gases 0.08, and gases that dim light (smoke, steam) 0.3.
    std::optional<float> haze = { };
    /// How much a liquid or a gas covers what is in it, from 0 (not at all, the default) to
    /// 1 (hides it): drawn over its own cells and over the cells of a body inside it, in its
    /// mean colour, so the body looks in it (design 0031, D3, D6).
    float covering = 0;
    /// For a gas, the chance a tick that a cell rises, from 0 to 1 (design 0022, D1). By
    /// default, the lighter it is than air the more readily: 1 − its density ÷ air's, at
    /// least 0.2.
    std::optional<float> rise = { };
    /// For a gas, how much the breeze sways it as it rises, from 0 to 1 (design 0022,
    /// D2): 0.3 by default.
    std::optional<float> drift = { };
    /// For a powder, the chance a tick that a grain which could slide holds instead, from
    /// 0 (the default) to 1 (design 0034, D4). It stays awake and slides later, so a
    /// heap's grains don't slide off it in step.
    float friction = 0;
    /// A pattern anchored to the world (design 0023, D1, D2): rows of indices into
    /// `colours`, `0` to `9` then `a` to `z`, all of one length. A cell made at (x, y)
    /// takes the colour at (x mod width, y mod height), and keeps it as it moves. With none,
    /// a cell's colour is drawn at random.
    std::vector<std::string> pattern = { };
    /// How high each of `colours` stands, from 0 to 1, for relief (D4): 1 each by default.
    std::vector<float> heights = { };
    /// How strongly the heights shade the light on it, from 0 (flat) to 1 (D4).
    float relief = 0;
    /// How many cells from an exposed face its heights are lowered, so its edges are
    /// rounded; at most 4 (D4).
    std::uint8_t bevel = 0;
    /// Its rims along exposed faces (D3).
    Rims rim = { };
    /// The visual particles it gives off (design 0025, D4); none by default.
    std::optional<Emits> emits = { };
    /// How much it lifts the wind above it (design 0025, D5): about 1 for a fire.
    float heat = 0;
    /// Drawn as flame (design 0027); a material with one needs a `lifetime`.
    std::optional<Flame> flame = { };
    /// How hard a solid or powder is to carve by an explosion (design 0040, D4): the
    /// strength a ray loses carving one of its cells. 0 carves it freely, and infinity
    /// never; liquids and gases are never carved.
    float hardness = 0;
    /// How well heat passes through it, from 0 to 1 (design 0080, D2): a pair of cells
    /// exchanges heat by the lesser of theirs. By default, by its state: solids 0.1,
    /// powders 0.05, liquids 0.2, gases 0.05. A gas relaxes towards the world's ambient
    /// temperature by it too.
    std::optional<float> conduction = { };
    /// The temperature a cell of it is made at, in degrees Celsius (D8); by default the
    /// world's ambient temperature.
    std::optional<float> temperature = { };
    /// Hotter than `melts.at`, it becomes `melts.becomes`; colder than `freezes.at`,
    /// `freezes.becomes` (D3); hotter than `ignites.at`, it catches fire, becoming
    /// `ignites.becomes` (D8). Each by a chance a tick that grows with how far past it is.
    std::optional<Change> melts = { };
    std::optional<Change> freezes = { };
    std::optional<Change> ignites = { };
    /// Whether a hot cell of it glows by its temperature, from about 500 °C (D4).
    bool glows_when_hot = true;
    /// Its cells keep its `temperature`, which it then needs, and never melt, freeze or
    /// catch fire by heat (design 0080, "Materials that hold their temperature").
    bool hold = false;
    /// For a liquid, a yield strength, in cells, from 1 to 32 (design 0080, D5): it moves
    /// sideways only towards a drop of at least its yield, or when at least its yield of
    /// cells that aren't gases stand on it, so it holds a mound and a slope. With none, it
    /// flows as any liquid (design 0028).
    std::optional<float> yield = { };
    /// For a liquid with a yield, the chance a tick, from 0 to 1, that a cell touching a
    /// solid or a powder holds rather than moving, so it clings to walls and creeps over
    /// the ground (D5).
    float stickiness = 0;
    /// For a liquid with a yield, its yield and stickiness at a hot and a cold temperature,
    /// both or neither, `hot` the hotter: between them they go from one to the other, and
    /// past either they are that one's (D5).
    std::optional<Thickness> hot = { };
    std::optional<Thickness> cold = { };
    /// For a liquid with a yield, the chance a tick, from 0 to 1, that a cell of it at the
    /// open surface, hotter than its `hot`, throws a blob of itself into the air, leaving a
    /// puff of `bursts_gas` (D7).
    float bursts = 0;
    std::string bursts_gas = "air";
};

/// When a cell of `material` is next to one of `neighbour`, with `probability` a tick for
/// each such pair, the cell becomes `material_becomes` and the neighbour
/// `neighbour_becomes`. An empty name leaves that cell as it is.
struct Reaction
{
    std::string material = { };
    std::string neighbour = { };
    std::string material_becomes = { };
    std::string neighbour_becomes = { };
    float probability = 1.0f;
};

/// A coating's index in its Materials: 1 to 7, and 0 for none (design 0024, D2).
using CoatingId = std::uint8_t;

/// A thin layer on a cell, such as moss on bricks (design 0024, D1): the cell keeps its
/// material, and the coating takes no space. It grows over the faces it can reach (D3,
/// D4), goes with its cell, and goes when the cell's material changes (D6).
struct CoatingDef
{
    std::string name = { };
    /// Picked by a hash of the cell's place in the world (D7).
    std::vector<std::uint32_t> colours = { rgb(255, 0, 255) };
    /// The materials it grows on (D4).
    std::vector<std::string> grows_on = { };
    /// The chance, when a cell of it is picked, that it spreads or thickens (D3), from 0 to
    /// 1; 0 for a coating that doesn't grow.
    float growth = 0;
    /// Its thickest, from 1 to 7.
    std::uint8_t most = 7;
    /// The light it gives off at its thickest, scaled by its amount (D7).
    Colour glow = { };
};

/// When a cell coated with `coating` is next to one of `neighbour`, with `probability` a
/// tick, its coating becomes `coating_becomes` and the neighbour `neighbour_becomes`
/// (design 0024, D5). An empty name leaves that as it is; a coating of "none" takes the
/// coating off.
struct CoatingReaction
{
    std::string coating = { };
    std::string neighbour = { };
    std::string coating_becomes = { };
    std::string neighbour_becomes = { };
    float probability = 1.0f;
};

/// The material table and the reactions (design 0003, D2). Names are resolved when a
/// World is made from it, so materials and reactions can be added in any order.
class Materials
{
public:
    Materials();

    /// Adds a material; throws std::invalid_argument for a name already there.
    MaterialId add(MaterialDef material);
    /// Puts `material` in place of the material of the same name, which keeps its id
    /// (design 0067, D1), checked as add() checks it: copy the old one, change it, put it
    /// back. Throws std::out_of_range for a name that isn't there, and
    /// std::invalid_argument for air or a value add() refuses. Before a World is made from
    /// the table, as add().
    void replace(MaterialDef material);
    void add(Reaction reaction);
    /// Adds a coating; throws std::invalid_argument for a name already there or "none",
    /// a `most` outside 1 to 7, or a growth outside 0 to 1, and std::length_error for an
    /// eighth (design 0024, D2). Not an overload of add(): a braced MaterialDef would fit
    /// both.
    CoatingId add_coating(CoatingDef coating);
    /// Adds a kind of visual particle (design 0025, D2); throws std::invalid_argument for a
    /// name already there, no colours, or numbers out of range.
    ParticleId add_particle(ParticleDef particle);
    /// Puts `particle` in place of the kind of the same name, which keeps its id, checked
    /// as add_particle() checks it (design 0067, D2). Throws std::out_of_range for a name
    /// that isn't there, and std::invalid_argument for a value add_particle() refuses.
    void replace_particle(ParticleDef particle);
    void add(CoatingReaction reaction);

    /// Throws std::out_of_range for an unknown name.
    MaterialId id(std::string_view name) const;
    bool contains(std::string_view name) const noexcept;
    const MaterialDef &operator[](MaterialId id) const;
    std::size_t size() const noexcept { return m_materials.size(); }

    const std::vector<MaterialDef> &all() const noexcept { return m_materials; }
    const std::vector<Reaction> &reactions() const noexcept { return m_reactions; }

    /// Throws std::out_of_range for an unknown name.
    CoatingId coating(std::string_view name) const;
    bool contains_coating(std::string_view name) const noexcept;
    /// The coatings, the first being coating 1.
    const std::vector<CoatingDef> &coatings() const noexcept { return m_coatings; }
    const std::vector<CoatingReaction> &coating_reactions() const noexcept
    {
        return m_coating_reactions;
    }

    /// The most coatings a Materials has (design 0024, D2).
    static constexpr std::size_t max_coatings = 7;

    /// Throws std::out_of_range for an unknown name.
    ParticleId particle(std::string_view name) const;
    bool contains_particle(std::string_view name) const noexcept;
    const std::vector<ParticleDef> &particles() const noexcept { return m_particles; }

private:
    std::vector<MaterialDef> m_materials;
    std::vector<Reaction> m_reactions;
    std::vector<CoatingDef> m_coatings;
    std::vector<CoatingReaction> m_coating_reactions;
    std::vector<ParticleDef> m_particles;
};

/// The materials of milestone 1: sand, water, oil, stone, wood, acid and fire, with the
/// embers, smoke and steam they make (design 0003, "The materials" and its implementation
/// notes).
Materials standard_materials();

} // namespace mote
