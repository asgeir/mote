#pragma once

// The World's insides, shared by world.cpp (the grid, design 0003) and bodies.cpp (rigid
// bodies and particles, design 0005).

#include <mote/world.h>

#include "world/cell.h"
#include "world/compiled_materials.h"
#include "base/hash.h"
#include "light/light.h"
#include "bodies/outline.h"

#include <box2d/box2d.h>

#include <algorithm>
#include <cmath>
#include <array>
#include <deque>
#include <map>
#include <memory>
#include <unordered_map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mote::detail {

/// Cells, corners included; empty when x0 > x1.
struct Rect
{
    int x0 = 1, y0 = 1, x1 = 0, y1 = 0;

    bool empty() const noexcept { return x0 > x1; }
    void add(int x, int y) noexcept
    {
        if (empty()) {
            x0 = x1 = x;
            y0 = y1 = y;
            return;
        }
        x0 = std::min(x0, x);
        x1 = std::max(x1, x);
        y0 = std::min(y0, y);
        y1 = std::max(y1, y);
    }
};

/// A 64×64 part of the world (design 0003, D4). Its rectangles are double-buffered: a tick
/// visits `current`, and changes grow `next`.
struct Chunk
{
    Rect current;
    Rect next;
    /// Cells whose moved flag the tick set while visiting this chunk, to clear at its end.
    std::vector<int> moved;
    /// A cell became, or stopped being, terrain for bodies, since its chains were built.
    bool terrain_changed = true;
    /// It may hold a coated cell (design 0024, D3): set when one is coated, and found
    /// again by a scan of a chunk a tick, so a stale true costs picks, never growth.
    bool coated = false;
    /// Cells whose heat is still moving (design 0080, D2): visited by this tick's heat pass,
    /// and gathered for the next.
    Rect heat_current;
    Rect heat_next;
};

constexpr std::array<std::array<int, 2>, 4> neighbours = {
    { { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 } }
};

/// Where one of a body's cells was stamped: the world cell, and the body's own.
struct Stamp
{
    int world = 0;
    int local = 0;
};

/// A cell a stamp displaced, and how fast it would be thrown.
struct Displaced
{
    int x = 0;
    int y = 0;
    Cell cell;
    float vx = 0;
    float vy = 0;
};

/// What makes a body a character (design 0008): its mover's state, after Box2D's
/// dynamic mover sample. In cells, cells a second, and y downwards.
/// A figure as the characters use it (design 0043): its definition, and its animations'
/// frames as indices into its frames.
struct Figure
{
    struct Step
    {
        int frame = 0;
        int ticks = 0;
        std::string event;
    };
    struct Animation
    {
        std::vector<Step> steps;
        float stride = 0;
        Playback play = Playback::loop;
    };
    FigureDef def;
    std::vector<Animation> animations; ///< Those of def.animations, in its order.
    /// The engine's choices (D5) in the order it tries them, swim, jump, fall, walk and
    /// stand, each as an index into `animations`, or the next it has.
    std::array<int, 5> chosen = { };

    int find(std::string_view name) const;
};

/// The engine's choices, as indices into Figure::chosen.
enum Chosen : std::uint8_t { swim, jump, fall, walk, stand };

/// A character's animation (design 0043).
struct Animated
{
    std::shared_ptr<const Figure> figure;
    /// Each frame of its figure as this character's cells, in a grid the size of its body:
    /// the variants are its own, fixed where it was made, so a speckle doesn't crawl.
    std::vector<std::vector<Cell>> frames;
    int animation = -1; ///< Shown, as an index into figure->animations.
    int played = -1; ///< The game's (world.animate), or -1 for the engine's choice.
    int step = 0; ///< Into the animation's steps.
    int ticks = 0; ///< Into the step.
    bool backward = false; ///< A ping-pong on its way back.
    float walked = 0; ///< Over the ground, in cells, for an animation with a stride.
    int shown_frame = -1; ///< What its cells are: a frame and a facing.
    int shown_facing = 0;
};

struct Character
{
    CharacterDef def;
    /// Where its capsule's box of cells sits in its body's grid: (0, 0) without a figure,
    /// and centred along the bottom of a figure bigger than the capsule (design 0043, D7).
    int offset_x = 0;
    int offset_y = 0;
    /// Its mass, its capsule's cells' (design 0008, D2), whatever its frames hold; and the
    /// count of those cells, by which its frames' buoyancy is scaled to match.
    b2MassData mass = { };
    std::size_t capsule_cells = 0;
    int facing = 1; ///< 1 to the right, -1 to the left (design 0043, D6).
    float last_x = 0; ///< Its centre at the last tick's animation.
    std::optional<Animated> animated; ///< None without a figure.
    b2JointId mover = b2_nullJointId;
    b2JointId pogo = b2_nullJointId;
    float pogo_impulse = 0;
    float pogo_velocity = 0;
    float throttle = 0;
    bool jump_wanted = false;
    bool dive_wanted = false;
    bool rise_wanted = false; ///< Held, as steered (design 0053).
    bool rising = false;
    bool on_ground = false;
    bool walkable = false;
    bool jumping = false;
    int jump_ticks = 0;
    int stroke_cooldown = 0;
    /// What its cells touched at its last stamp (design 0009, D2).
    std::vector<std::pair<MaterialId, std::uint32_t>> touching;
};

/// A rigid body made of cells (design 0005, D1).
struct Body
{
    std::uint32_t id = 0; ///< 0 for a free slot.
    b2BodyId b2 = b2_nullBodyId;
    int width = 0;
    int height = 0;
    /// Its own grid, row by row; air where it has no cell. (0, 0)'s top left corner is the
    /// Box2D body's origin.
    std::vector<Cell> cells;
    std::size_t count = 0;
    /// Its cells in the world, while it is stamped.
    std::vector<Stamp> stamped;
    /// The world cells its last stamp covered, kept by the lift for the next stamp: what
    /// it displaces goes into those it left (design 0015, D1).
    std::vector<int> was;
    bool in_world = false;
    /// It lost cells, so its shapes are rebuilt.
    bool damaged = false;
    int shapes = 0;
    /// The fraction of its cells beside liquid, and the densest such liquid, at its last
    /// stamp (design 0005, D6).
    float submerged = 0;
    float liquid_density = 0;
    std::unique_ptr<Character> character; ///< Null for a body that isn't one.
    /// The speed of the impacts reported for it, in cells a second; 0 if it isn't watched
    /// (design 0009, D3).
    float watch = 0;
    /// Its category bits (design 0014, D5).
    std::uint32_t category = category::body;
};

/// A cell in flight (design 0005, D7): in cells, and cells a second.
struct Particle
{
    Cell cell;
    float x = 0;
    float y = 0;
    float vx = 0;
    float vy = 0;
    /// Degrees Celsius: it carries its heat, and cools as it flies (design 0080, D7).
    float temperature = 0;
};

/// The wind's squares, cells a side (design 0025, D5).
constexpr int wind_square = 4;

/// A visual particle (design 0025, D1): only looked at, never saved.
struct Speck
{
    float x = 0; ///< Cells.
    float y = 0;
    float vx = 0; ///< Cells a second.
    float vy = 0;
    std::uint32_t colour = 0;
    std::uint16_t kind = 0;
    std::uint16_t life = 0; ///< Ticks left.
    bool resting = false; ///< It stopped against a cell (Touch::stop).
};

/// A speck the sight shows (design 0025, D7): where in the rectangle, in what colour, and
/// whether its cell is seen.
struct ShownSpeck
{
    std::size_t out = 0;
    std::uint32_t colour = 0;
    bool seen = false;
    Colour glow = { }; ///< What it gives off now (design 0026, D2).
};
void draw_shown(std::span<const ShownSpeck> specks, std::span<const Colour> extra,
                std::span<std::uint32_t> rgba, std::span<std::uint16_t> light) noexcept;

/// A gust from Lua (design 0025, D5), applied in the next tick.
struct Gust
{
    float x, y, radius, vx, vy;
};

/// A chunk's terrain for bodies (design 0005, D5): chains round its solid and powder cells.
struct Terrain
{
    b2BodyId b2 = b2_nullBodyId;
    std::vector<Ring> loops; ///< In world cells.
};

/// Cells a metre, for Box2D (design 0005, D3).
constexpr float cells_per_metre = 10.0f;
/// 9.8 m/s², in cells a second squared.
constexpr float gravity = 9.8f * cells_per_metre;
constexpr float tick_seconds = 1.0f / 60.0f;
/// The largest body spawn_body() makes, or a save holds, each way, in cells.
constexpr int max_body_size = 1024;
/// Box2D's substeps a tick.
constexpr int substeps = 4;
/// The most particles in flight; beyond them, displaced cells land at once.
constexpr std::size_t max_particles = 20000;

/// A body as World::save() keeps it (design 0016, D2): what Mote holds of it, and what
/// Box2D does that a new Box2D body needs to be the same.
/// A trigger volume (design 0039), and what was in it at the last tick.
struct Trigger
{
    TriggerDef def;
    /// Whether each material is one it counts, by id.
    std::vector<std::uint8_t> counts;
    std::vector<std::uint32_t> bodies; ///< Their ids, in order.
    std::uint32_t count = 0;
    bool filled = false;
};

/// A light an effect made (design 0040): its light's id, and the ticks it has left.
struct EffectLight
{
    std::uint32_t light = 0;
    int left = 0;
    LightPart def;
};

/// An effect in flight (design 0040): its definition, by name, and where it is.
struct Effect
{
    std::string name;
    float x = 0;
    float y = 0;
    float vx = 0;
    float vy = 0;
    int age = 0;
    std::uint32_t by = 0; ///< The body that played it.
    std::vector<EffectLight> lights;
};

/// A projectile in flight (D3): a point the world moves, with the part it was fired by.
struct Projectile
{
    std::uint32_t effect = 0; ///< Its effect's id.
    std::shared_ptr<const ProjectilePart> def;
    float x = 0;
    float y = 0;
    float vx = 0;
    float vy = 0;
    int age = 0;
    int bounces = 0;
    std::uint32_t by = 0;
    bool clear_of_by = false; ///< It has been out of the cells of the body that played it.
    std::uint32_t light = 0; ///< Its light's id, or 0.
    std::vector<float> trail; ///< Cells along its path until each trail part runs next.
};

/// An effect to start at the end of the tick.
struct Play
{
    std::string name;
    PlayAt at;
};

struct SavedBody
{
    std::uint32_t slot = 0;
    std::uint32_t id = 0;
    int width = 0;
    int height = 0;
    std::vector<Cell> cells;
    std::vector<Stamp> stamped;
    std::vector<int> was;
    bool in_world = false;
    bool damaged = false;
    float submerged = 0;
    float liquid_density = 0;
    float watch = 0;
    std::uint32_t category = 0;
    b2WorldTransform where{ };
    b2Vec2 velocity{ };
    float spin = 0;
    bool awake = true;
    /// Its character's state, joints aside; none for a body that isn't one.
    std::optional<Character> character;
};

/// Throws std::invalid_argument for a light add_light would refuse.
void check_light(const Light &light);
/// Throws std::invalid_argument for backdrops set_backdrops would refuse.
void check_backdrops(const std::vector<Backdrop> &backdrops);

} // namespace mote::detail

namespace mote {

struct World::Saved::Data
{
    int width = 0;
    int height = 0;
    std::size_t materials = 0;
    std::vector<detail::Cell> cells;
    /// Each chunk's rectangles, to wake what was awake.
    std::vector<std::pair<detail::Rect, detail::Rect>> chunks;
    std::vector<detail::SavedBody> bodies;
    std::vector<detail::Particle> particles;
    // Design 0020: the lights, the ambient light, and the player's memory.
    std::vector<detail::LightSlot> lights;
    std::uint32_t next_light = 1;
    Colour ambient = { 1, 1, 1 };
    std::vector<std::uint32_t> memory;
    // Design 0039: the triggers, with what was in them.
    std::map<std::uint32_t, detail::Trigger> triggers;
    std::uint32_t next_trigger = 1;
    // Design 0040, D7: the effects in flight, with their projectiles.
    std::map<std::uint32_t, detail::Effect> effects;
    std::vector<detail::Projectile> projectiles;
    std::uint32_t next_effect = 1;
    // Design 0042, D9: the back layer and the backdrops.
    std::vector<detail::BackCell> back;
    float back_shade = 0.55f;
    std::vector<Backdrop> backdrops;
    // Design 0080, D9: the ambient temperature, and each cell's that differs from it.
    float ambient_temperature = 20;
    std::vector<std::pair<std::uint32_t, float>> heat;
};

struct World::Impl
{
    Impl(const Materials &m, int cx, int cy, std::uint64_t s);
    ~Impl();
    Impl(const Impl &) = delete;
    Impl &operator=(const Impl &) = delete;

    Materials materials;
    detail::CompiledMaterials compiled;
    /// Per material: solid or powder, so terrain for bodies when not a body's.
    std::vector<std::uint8_t> terrain_material;
    int chunks_x;
    int chunks_y;
    int width;
    int height;
    std::uint64_t seed;
    std::uint64_t tick = 0;
    std::vector<detail::Cell> cells;
    std::vector<detail::Chunk> chunks;
    std::size_t awake = 0;
    std::size_t updated = 0;
    // ---- Heat (design 0080) ----
    /// Each cell's temperature, in degrees Celsius, beside the cells (D1). The open air's,
    /// which gases relax towards (D2), is ambient_temperature, beside back_drawn: packed.
    std::vector<float> temperature;
    /// Cells the last heat pass visited.
    std::size_t warm = 0;
    // ---- Coatings (design 0024) ----
    int coating_picks = 4; ///< Cells picked a tick from each chunk that may hold one.
    float back_shade = 0.55f; ///< The back layer's colour times this (design 0042, D3).
    std::size_t coating_scan = 0; ///< The chunk the next tick scans for coatings.
    std::size_t coatings_picked = 0; ///< In the last tick.
    std::size_t coatings_grown = 0;
    // ---- The back layer and the backdrops (design 0042) ----
    /// A cell's back, by index; empty until one is painted (D1).
    std::vector<detail::BackCell> back;
    std::vector<Backdrop> backdrops;
    // back_shade, beside coating_picks, and back_drawn, beside wind_rescan: packed.
    bool drawing_back() const noexcept { return back_drawn && !back.empty(); }
    // ---- Visual particles and wind (design 0025) ----
    std::deque<detail::Speck> specks;
    std::size_t speck_cap = 8192;
    int emit_picks = 512;
    std::size_t specks_emitted = 0; ///< In the last tick, and since it, by Lua.
    std::size_t specks_dropped = 0;
    std::uint64_t emit_serial = 0; ///< Tells apart the draws of calls within a tick.
    /// The view, in cells, that the renderer last set; a width of 0 for the whole world.
    int view_x = 0;
    int view_y = 0;
    int view_w = 0;
    int view_h = 0;
    /// The wind round the view, in squares of `wind_square` cells, from (wind_x, wind_y).
    int wind_x = 0;
    int wind_y = 0;
    int wind_w = 0;
    int wind_h = 0;
    std::vector<float> wind_vx; ///< Cells a second.
    std::vector<float> wind_vy;
    /// Each square's cells, as of the last time its chunk changed: whether it holds
    /// anything solid or powder, and its heat; and the breeze at its centre, a row in
    /// eight refreshed a tick.
    std::vector<std::uint8_t> wind_still;
    std::vector<float> wind_heat;
    std::vector<float> wind_breeze;
    std::vector<float> wind_next_x; ///< The tick's new wind, kept to save allocating it.
    std::vector<float> wind_next_y;
    std::vector<float> wind_lift;
    bool wind_rescan = true; ///< Every square's cells are read again in the next tick.
    bool back_drawn = true; ///< False to tell the back layer from the front (design 0042).
    /// The open air's temperature (design 0080, D2): here, after the two bools, packed.
    float ambient_temperature = 20;
    /// The tick a body last covered each square, plus 1: a body moves without waking its
    /// chunk, so the squares it covers, and covered, are read again.
    std::vector<std::uint64_t> wind_bodied;
    std::vector<detail::Gust> gusts;

    // ---- Bodies and particles (design 0005) ----
    b2WorldId physics = b2_nullWorldId;
    b2BodyId walls = b2_nullBodyId; ///< The world's edges, a loop facing inwards.
    std::vector<detail::Body> bodies; ///< By slot; slot 0 is never used.
    std::vector<std::uint32_t> free_slots;
    /// Each live body's slot, by its Box2D body's index, to find the bodies in a hit.
    std::unordered_map<std::int32_t, std::uint32_t> slot_of_b2;
    /// The watched bodies' impacts in the last tick (design 0009, D3).
    std::vector<Hit> hits;
    /// The bodies the last step took, after those taken between steps (design 0076, D3).
    std::vector<BodyGone> gone_now;
    /// The bodies taken since the last step, for the next step's list.
    std::vector<BodyGone> gone_waiting;
    std::uint32_t next_id = 1;
    std::unordered_map<std::uint32_t, std::uint32_t> slot_of_id;
    std::size_t live_bodies = 0;
    std::size_t awake_bodies = 0;
    std::size_t shape_count = 0;
    /// Bodies whose cells the grid changed this tick: they are lifted even if asleep.
    std::vector<std::uint32_t> touched;
    std::vector<detail::Particle> particles;
    std::vector<detail::Terrain> terrain; ///< By chunk.
    /// The static body characters' mover joints hold to (design 0008).
    b2BodyId anchor = b2_nullBodyId;
    detail::Lighting lighting; ///< Design 0020.
    Sight sight;
    /// The minimap (design 0078): its settings, its picture, and how the picture is kept.
    Minimap minimap;
    MinimapPicture minimap_picture;
    struct MinimapState
    {
        bool active = false; ///< Shown at the last update: the sight marks blocks.
        int world_width = 0; ///< The world's size the picture was made for.
        int world_height = 0;
        std::uint32_t generation = 0; ///< The sight's, when the picture was made.
        std::vector<std::uint32_t> seen; ///< The sight's mark when a block was last seen.
        std::vector<std::uint8_t> dirty; ///< A block to colour again.
        std::vector<int> touched; ///< The dirty blocks, each once.
        std::vector<int> lit; ///< The blocks drawn as seen in the last tick.
    } minimap_state;
    /// The trigger volumes by id, and their changes in the last tick (design 0039).
    std::map<std::uint32_t, detail::Trigger> triggers;
    std::uint32_t next_trigger = 1;
    std::vector<TriggerEvent> trigger_events;
    std::vector<std::uint32_t> trigger_found; ///< Reused by check_triggers().
    /// Effects (design 0040): the definitions by name, which a clear or a load keeps (D7);
    /// the effects in flight by id, and their projectiles; those to start at the end of
    /// the tick; and what the scripts hear of them from the last tick.
    std::map<std::string, std::shared_ptr<const EffectDef>, std::less<>> effect_defs;
    std::map<std::uint32_t, detail::Effect> effects;
    std::vector<detail::Projectile> projectiles;
    std::vector<detail::Projectile> fired; ///< This tick's, until they are moved in.
    std::uint32_t next_effect = 1;
    std::vector<detail::Play> plays;
    std::vector<EffectEvent> effect_events;
    std::uint64_t effect_draws = 0; ///< Tells apart the draws within a tick.
    /// Figures (design 0043): the definitions by name, which a clear or a load keeps; and
    /// what the scripts hear of the animations from the last tick.
    std::map<std::string, std::shared_ptr<const detail::Figure>, std::less<>> figures;
    std::vector<AnimationEvent> animation_events;

    bool inside(int x, int y) const noexcept { return x >= 0 && y >= 0 && x < width && y < height; }
    int index(int x, int y) const noexcept { return y * width + x; }
    detail::Cell &at(int x, int y) noexcept { return cells[static_cast<std::size_t>(index(x, y))]; }
    const detail::Cell &at(int x, int y) const noexcept
    {
        return cells[static_cast<std::size_t>(index(x, y))];
    }
    detail::Chunk &chunk_of(int x, int y) noexcept
    {
        return chunks[static_cast<std::size_t>((y / chunk_size) * chunks_x + x / chunk_size)];
    }
    bool is_terrain(const detail::Cell &cell) const noexcept
    {
        return terrain_material[cell.material] != 0 && (cell.flags & detail::body_flag) == 0;
    }

    template <typename F>
    void for_each_in_circle(int x, int y, int radius, const F &f) const;

    std::uint64_t draw(int x, int y, detail::Purpose purpose) const noexcept
    {
        return detail::draw(seed, tick, x, y, purpose);
    }

    void wake(int x, int y) noexcept;
    void changed(int x, int y) noexcept;
    void mark_moved(int x, int y, detail::Chunk &visiting);
    /// A cell of `material` as `make` would make it at (x, y): colour and lifetime drawn.
    detail::Cell new_cell(int x, int y, MaterialId material) const noexcept;
    void make(int x, int y, MaterialId material) noexcept;
    /// Makes (x, y) a new cell of `material` that keeps its temperature, as a change by heat
    /// does (design 0080, D3).
    void change_keeping_heat(int x, int y, MaterialId material) noexcept;
    /// The temperature a cell of `material` is made at: its own, or the ambient (D8).
    float made_temperature(MaterialId material) const noexcept
    {
        const detail::Thermal &t = compiled.thermal(material);
        return t.made_hot ? t.temperature : ambient_temperature;
    }
    /// The heat pass after the sweeps (design 0080, D2): conduction, the air's cooling,
    /// changes of state and held temperatures, only where heat is moving.
    void step_heat();
    /// A cell's colour drawn towards the hue of its heat (D4).
    static std::uint32_t hot_colour(std::uint32_t c, float t) noexcept;
    detail::Rect heat_visit(int cx, int cy, bool settling) const noexcept;
    void exchange_heat(int x, int y, int tx, int ty) noexcept;
    void settle_heat(int x, int y) noexcept;
    /// (x, y)'s heat is visited by the next heat pass.
    void warm_up(int x, int y) noexcept { chunk_of(x, y).heat_next.add(x, y); }
    /// Whether cell i glows by its temperature (design 0080, D4). A body's cells don't.
    bool glows_hot(std::size_t i) const noexcept
    {
        const detail::Cell &cell = cells[i];
        return temperature[i] > detail::red_hot && (cell.flags & detail::body_flag) == 0
                && compiled.thermal(cell.material).glows_when_hot && cell.material != 0;
    }
    /// Whether a cell of `material` needs the heat pass from when it is made.
    bool heat_matters(MaterialId material, float t) const noexcept
    {
        const detail::Thermal &th = compiled.thermal(material);
        return th.changes || th.hold || std::abs(t - ambient_temperature) > 0.5f;
    }
    void swap(int x, int y, int tx, int ty, detail::Chunk &visiting);

    // The grid (world.cpp).
    void step_grid();
    void sweep(bool gases);
    void sweep_row(int y, int cy, bool gases);
    void update(int x, int y, detail::Chunk &chunk, bool gases);
    bool react(int x, int y, detail::Chunk &chunk);
    // Coatings (design 0024), in coatings.cpp.
    void grow_coatings();
    bool grow_at(int x, int y);
    bool open_face(int x, int y) const noexcept;
    bool react_coating(int x, int y, detail::Chunk &chunk);
    bool glows(const detail::Cell &cell) const noexcept;
    /// Cell i glows, or the back behind it does where it is open (design 0042, D3).
    bool glows_at(std::size_t i) const noexcept;
    // The back layer (design 0042), in back.cpp.
    /// The back cell at (x, y) shows: it isn't air, and the cell in front is a gas.
    bool back_shows(int x, int y) const noexcept;
    /// The back cell's colour as drawn: its material's, coated, times the shade (D3).
    std::uint32_t back_colour(int x, int y) const noexcept;
    void paint_back_cell(int x, int y, MaterialId material) noexcept;
    void coat_back(int x, int y, std::uint8_t coating, std::uint8_t amount) noexcept;
    /// A picked back cell's coating grows (design 0042, D2): over a back neighbour whose
    /// front is open, or onto a front neighbour. True if it grew.
    bool grow_back_at(int x, int y);
    /// The back cell's coating's reactions, with the cell in front as its neighbour.
    void react_back(int x, int y, detail::Chunk &chunk);
    // Visual particles and wind (design 0025), in specks.cpp and wind.cpp.
    void step_specks();
    void move_speck(detail::Speck &s, const ParticleDef &def, bool &gone) const;
    void emit_in_view();
    void add_speck(float x, float y, ParticleId kind, float vx, float vy, float spread,
                   std::optional<std::uint32_t> colour);
    bool open_for_speck(int x, int y) const noexcept;
    /// How fast the gas round (x, y) rises, on average, in cells a second: what a speck
    /// emitted there starts moving with (design 0027, implementation notes).
    float rising_round(int x, int y) const noexcept;
    void step_wind();
    void scan_square(int i, int j);
    void refresh_squares();
    bool still_square(int i, int j) const noexcept;
    std::pair<float, float> relaxed(int i, int j) const noexcept;
    void blow_gusts();
    void place_wind();
    float breeze_wind(int x, int y) const noexcept;
    std::pair<float, float> wind_at(float x, float y) const noexcept;
    void colour_cells(int x0, int y0, int w, int h, std::span<std::uint32_t> rgba) const;
    /// The visual particles over a rectangle's colours, all of them (design 0025, D8).
    void draw_specks(int x0, int y0, int w, int h, std::span<std::uint32_t> rgba) const;
    /// A speck's colour and glow now, by its flicker.
    std::pair<std::uint32_t, Colour> speck_look(const detail::Speck &s) const noexcept;
    void shown_specks(int x0, int y0, int w, int h, bool on, std::vector<detail::ShownSpeck> &out,
                      std::vector<Colour> &extra) const;
    /// What cell i gives off now: its material's glow, flickered, and its coating's.
    Colour own_glow(std::size_t i) const noexcept;
    /// World::shown's glow and offsets images (design 0026, D2, D8).
    void shown_glow(int x0, int y0, int w, int h, bool on,
                    std::span<const detail::ShownSpeck> drawn, std::span<std::uint16_t> glow) const;
    void shown_offsets(int x0, int y0, int w, int h, std::span<std::uint8_t> offsets) const;
    /// Where the backdrops show, in bit 7 of the offsets image (design 0042).
    static constexpr std::uint8_t open_bit = 0x80;
    void mark_open(int x0, int y0, int w, int h, std::span<std::uint8_t> offsets) const;
    /// The back layer's colours over the whole world's, where the front is air (D3).
    void colour_back(std::span<std::uint32_t> rgba) const;
    /// A remembered cell's colour: its material's, or the back's behind remembered air (D8).
    std::uint32_t remembered_colour(std::uint32_t memory, int x, int y) const;
    /// World::shown's flame image (design 0027, D1, D2), and its flame cells drawn as air
    /// (D3).
    void shown_flames(int x0, int y0, int w, int h, bool on, std::span<std::uint16_t> flames) const;
    /// Draws a flame's cells and a cloud's as air in the cell image (design 0027, D3;
    /// design 0036, D2).
    void drawn_as_air(int x0, int y0, int w, int h, std::span<std::uint32_t> rgba) const;
    /// World::shown's cloud image (design 0036).
    void shown_cloud(int x0, int y0, int w, int h, bool on, std::span<std::uint16_t> cloud) const;
    /// How much a cloud's cell weighs in it this tick, by its churn (design 0037, D6).
    float churn(const detail::Cell &cell) const noexcept;
    /// What covers each cell from (x0, y0), w × h, for World::shown's medium image (design
    /// 0031): the medium's material, or `no_medium`; whether the cell is at a liquid's
    /// surface, with no medium of its own above it; and the x of the cell of the medium on
    /// its row whose light it takes, its own or, for a body's, the one beside the body.
    struct Medium
    {
        MaterialId material;
        bool surface;
        int lit_from;
    };
    static constexpr MaterialId no_medium = 0xffff;
    void media(int x0, int y0, int w, int h, std::vector<Medium> &out) const;
    /// One row of media() from x0, w cells: each cell's medium, or `no_medium`, and the x
    /// it takes its light from.
    void media_row(int x0, int w, int y, std::vector<MaterialId> &row,
                   std::vector<int> &from) const;
    /// The medium, and the x it is lit from, of a run of body cells from x `a` to `b` on
    /// row `y`: `no_medium` unless the run is inside one (D2).
    std::pair<MaterialId, int> run_medium(int a, int b, int y) const;
    /// World::shown's medium image, where the sight shows it (design 0031).
    void shown_medium(int x0, int y0, int w, int h, bool on, std::span<std::uint16_t> medium) const;

    void coat(int x, int y, std::uint8_t coating, std::uint8_t amount) noexcept;
    std::uint32_t coated(int x, int y, std::uint32_t rgba) const noexcept;
    /// A coating's colour over `rgba` at (x, y), patchy by its amount (design 0024, D7).
    std::uint32_t coat_colour(std::uint8_t coating, std::uint8_t amount, int x, int y,
                              std::uint32_t rgba) const noexcept;
    bool fall(int x, int y, detail::Chunk &chunk);
    bool slide(int x, int y, detail::Chunk &chunk);
    /// What a gas did when it tried to rise (design 0037, D1).
    enum class Rise : std::uint8_t {
        rose,
        waited, ///< It had room, but not its turn.
        blocked ///< It had no room above.
    };
    Rise rise(int x, int y, detail::Chunk &chunk);
    float breeze(int x, int y) const noexcept;
    // How a surface is drawn (design 0023), in surface.cpp.
    bool open_to_eye(int x, int y) const noexcept;
    int face(int x, int y, int dx, int dy, int most) const noexcept;
    std::uint32_t rimmed(int x, int y, std::uint32_t rgba) const noexcept;
    float height_at(int x, int y) const noexcept;
    /// The heights round a cell, for its relief.
    struct Around
    {
        float left, right, up, down;
    };
    float shading(int x, int y, const Around &heights) const noexcept;
    void relief_heights(int x, int y, int wide, int high, std::vector<float> &heights) const;
    float shading_in(const std::vector<float> &heights, int x, int y, int wide, int cx,
                     int cy) const noexcept;
    bool spread(int x, int y, int distance, detail::Chunk &chunk);
    bool flow(int x, int y, int distance, detail::Chunk &chunk);
    void restless(int x, int y, int side) noexcept;
    int heading(int x, int y) const noexcept;
    /// What a liquid at (x, y) finds to one side (design 0028).
    struct Reach
    {
        int last = 0; ///< As far as it can go this tick.
        /// How far it goes, to the nearest place it can fall and on while it still could
        /// (design 0034, D3), or 0 where there is none.
        int drop = 0;
    };
    Reach reach(int x, int y, int side, int distance) const noexcept;
    void left_by_liquid(int x, int y, MaterialId left) noexcept;

    // A liquid with a yield, such as lava (lava.cpp; design 0080, D5 to D7).
    void step_thick(int x, int y, detail::Chunk &chunk);
    bool ooze(int x, int y, float grip, detail::Chunk &chunk);
    bool advance(int x, int y, int need, bool clings, detail::Chunk &chunk);
    bool burst(int x, int y, detail::Chunk &chunk);
    bool leap(int x, int y, detail::Chunk &chunk);
    void wear(int x, int y, float t, detail::Chunk &chunk);
    bool touches_ground(int x, int y, bool below) const noexcept;
    int drop_beside(int x, int y, int side, int most) const noexcept;
    int flow_depth(int x, int y, int most) const noexcept;
    bool at_rest(int x, int y, MaterialId becomes) const noexcept;
    bool open_to_gas(int x, int y) const noexcept;

    // Bodies and particles (bodies.cpp).
    void step();
    void lift_bodies();
    void lift(std::uint32_t slot, bool read_back);
    void rebuild(std::uint32_t slot);
    void update_terrain();
    void step_particles();
    void stamp_bodies();
    /// Finds what is in each trigger, and the changes since the last tick (design 0039).
    void check_triggers();
    // Effects (design 0040), in effects.cpp.
    void step_effects();
    void run_due_parts();
    void step_projectiles();
    /// Fades the effects' lights, and ends the effects that are done.
    void end_effects();
    void fade_lights(detail::Effect &effect);
    detail::LightSlot *light_slot(std::uint32_t id) noexcept;
    EffectId start_effect(const detail::Play &play);
    /// Runs a part's action for an effect at (x, y), in the direction (vx, vy); `owner`
    /// keeps the definition the part is in alive, for the projectiles it fires.
    void run_part(const EffectPart::Action &action, const std::shared_ptr<const void> &owner,
                  std::uint32_t effect, float x, float y, float vx, float vy);
    void explode(const ExplodePart &part, float x, float y, std::uint32_t effect);
    /// Adds the cells a ray from (x, y) along (dx, dy) carves, and how far out each is.
    void cast_ray(const ExplodePart &part, float x, float y, float dx, float dy,
                  std::vector<std::pair<int, float>> &carved) const;
    void throw_cell(const ExplodePart &part, int cx, int cy, detail::Cell cell, float x, float y,
                    float t, std::uint32_t effect);
    void push_round(float x, float y, float radius, float speed);
    void spawn_part(const SpawnPart &part, float x, float y, std::uint32_t effect);
    void fire(std::shared_ptr<const ProjectilePart> part, std::uint32_t effect, float x, float y,
              float vx, float vy);
    void move_projectile(detail::Projectile &p, bool &gone);
    void bounce(detail::Projectile &p, int cx, int cy, int nx, int ny) const;
    void hit(detail::Projectile &p, int cx, int cy, int nx, int ny);
    void run_trail(detail::Projectile &p, int x, int y);
    bool blocks(const detail::Projectile &p, int x, int y) const noexcept;
    float effect_unit(std::uint32_t effect) noexcept;
    std::uint32_t new_light(const Light &light);
    void drop_light(std::uint32_t id);
    void stamp(std::uint32_t slot);
    void buoy(std::uint32_t slot, int x0, int y0, int x1, int y1);
    void touch(std::uint32_t slot);
    void collect_hits();

    // Light, sight and memory (design 0020): light.cpp.
    void light_step();
    void light_area();
    bool reaches_area(float x, float y, float reach) const noexcept;
    void glow_fill();
    bool find_glow(std::size_t i);
    int seed_glow(std::size_t i);
    int seed_glows();
    void spread_glow(int i, int bucket);
    void add_glows();
    void see_from_eye();
    void see_cell(int i, float visibility);
    void minimap_saw(int i, std::uint32_t mark);
    void minimap_touch(int block);
    std::uint32_t minimap_colour(int bx, int by) const;
    void minimap_remake();
    void see_into_wall(const detail::Face &face);
    void shine(const detail::LightSlot &slot, float lx, float ly);
    void see();
    float passes(int x, int y, std::uint32_t mask, std::uint32_t through) const noexcept;
    std::uint32_t next_generation(std::uint32_t step) noexcept;
    bool light_position(const detail::LightSlot &slot, float &x, float &y) const;
    std::uint32_t remember(const detail::Cell &cell) const noexcept;
    template <typename Visit>
    void spread_light(int ox, int oy, std::uint32_t visible, std::uint32_t mask,
                      std::uint32_t through, const Visit &visit);
    void watch(std::uint32_t slot, float speed);
    /// A body from its own cells (each island of 4 or more of them), its origin's place,
    /// and the velocity of its centre of mass. Returns its slot.
    std::uint32_t create_body(std::uint32_t id, int piece_width, int piece_height,
                              std::vector<detail::Cell> local, b2WorldTransform where,
                              b2Vec2 velocity, float spin, std::uint32_t wanted = 0);
    /// A free slot for a body: `wanted`, if it isn't 0, or the lowest free one.
    std::uint32_t take_slot(std::uint32_t wanted);
    /// Throws for a character spawn_character would refuse.
    void check_character(const CharacterDef &def) const;
    /// Makes the body in `slot` a character: its capsule and its mover joint (design 0008).
    void make_character(std::uint32_t slot, const CharacterDef &def, int offset_x = 0,
                        int offset_y = 0);
    // Characters (characters.cpp, design 0008).
    BodyId spawn_character(int x, int y, const CharacterDef &def);
    void steer_characters();
    void steer(detail::Body &body, detail::Character &character);
    void jump(detail::Body &body, detail::Character &character);
    void dive(detail::Body &body, detail::Character &character);
    detail::Body *character_body(BodyId id);
    // Their figures (figures.cpp, design 0043): each character's animation for this tick, and
    // its frame in its cells, before the stamp.
    void animate_characters();
    void animate(std::uint32_t slot, detail::Character &character);
    /// The character's cells as its animation's frame, facing its way, if they aren't already.
    void show(std::uint32_t slot, detail::Character &character);
    /// How far to move a body made with its top left corner at (x, y) so that none of its
    /// cells is on terrain (design 0056): (0, 0) where none is, else the nearest offset
    /// within 32 cells where none is, up first among those as near; none if there is none.
    /// `occupied` is its box, `columns` wide, true for each cell it has. The world's cells
    /// outside it count as terrain.
    std::optional<std::pair<int, int>> clear_of_terrain(std::span<const std::uint8_t> occupied,
                                                        int columns, int x, int y) const;
    /// A character's capsule's cells and legs (design 0008), in a box of `box_width` by
    /// `box_height` whose top left corner is at (x0, y0), the capsule at (ox, oy) in it.
    std::vector<detail::Cell> capsule_cells(const CharacterDef &def, int box_width, int box_height,
                                            int ox, int oy, int x0, int y0) const;
    /// The character's figure, or null for none. Throws std::invalid_argument for one that
    /// isn't defined, or whose width and the capsule's aren't both odd or both even.
    std::shared_ptr<const detail::Figure> figure_of(const CharacterDef &def) const;
    /// `def` checked and compiled as the figure `name` (design 0043), without defining it:
    /// for define_figure, and for a character read from a save (design 0046).
    std::shared_ptr<const detail::Figure> compile_figure(std::string_view name,
                                                         FigureDef def) const;
    /// A character's animation with `figure`'s frames as its cells, in a box of `box_width`
    /// by `box_height` whose top left corner is at (x0, y0) in the world.
    detail::Animated animated(std::shared_ptr<const detail::Figure> figure, int box_width,
                              int box_height, int x0, int y0) const;
    void destroy_body(std::uint32_t slot);
    /// Notes that the body in `slot`, still there, is going, and why (design 0076): in
    /// this step's list, or, between steps, the next one's.
    void note_gone(std::uint32_t slot, BodyGone::Why why, bool between_steps);
    void destroy_all_bodies();
    /// Builds the walls at the world's edges, in place of any there were.
    void make_walls();
    /// Gives the world a new size (design 0048, D1): everything sized by its cells or
    /// chunks made again, empty. Its bodies must be gone first, by destroy_all_bodies().
    void resize(int cx, int cy);
    /// Puts a cell displaced from (x, y) back into the world: as a particle with this
    /// velocity, or at the first free cell above: a gas, a slow liquid or powder, or any
    /// cell with too many particles in flight. Lost when there is none.
    void displace(int x, int y, const detail::Cell &cell, float vx, float vy,
                  std::uint32_t from = 0);
    /// At `t` degrees, or its material's temperature for none (design 0080, D7).
    void place(int x, int y, const detail::Cell &cell, std::uint32_t from = 0,
               std::optional<float> t = std::nullopt);
    std::optional<std::pair<int, int>> free_spot(int x, int y, std::uint32_t from, float vx = 0,
                                                 float vy = 0) const;
    void put(int x, int y, const detail::Cell &cell, std::optional<float> t = std::nullopt);
    std::uint32_t flying_colour(const detail::Particle &p) const noexcept;
    bool fluid(const detail::Cell &cell) const;
    std::vector<std::pair<int, int>> left_behind(const detail::Body &body, b2Vec2 u) const;
    void pair_round(std::vector<std::pair<int, int>> &left, std::vector<std::size_t> &flowing,
                    const std::vector<detail::Displaced> &displaced, b2Vec2 u,
                    std::vector<std::uint8_t> &gone);
    void flow_round(detail::Body &body, b2Vec2 v, std::vector<detail::Displaced> &displaced);
    BodyId spawn(int x, int y, int piece_width, int piece_height,
                 std::span<const MaterialId> materials_);
    bool move(std::uint32_t slot, float x, float y);
    b2AABB bounds(const detail::Body &body) const;
};

template <typename F>
void World::Impl::for_each_in_circle(int x, int y, int radius, const F &f) const
{
    if (radius < 0)
        return;
    const std::int64_t r = radius;
    const auto clamp = [](std::int64_t v, int hi) {
        return static_cast<int>(std::clamp<std::int64_t>(v, 0, hi));
    };
    const int y0 = clamp(std::int64_t{ y } - r, height - 1);
    const int y1 = clamp(std::int64_t{ y } + r, height - 1);
    const int x0 = clamp(std::int64_t{ x } - r, width - 1);
    const int x1 = clamp(std::int64_t{ x } + r, width - 1);
    for (int cy = y0; cy <= y1; ++cy) {
        for (int cx = x0; cx <= x1; ++cx) {
            const std::int64_t dx = cx - std::int64_t{ x };
            const std::int64_t dy = cy - std::int64_t{ y };
            if (dx * dx + dy * dy <= r * r)
                f(cx, cy);
        }
    }
}

} // namespace mote
