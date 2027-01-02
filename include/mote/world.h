#pragma once

#include <mote/effects.h>
#include <mote/ids.h>
#include <mote/light.h>
#include <mote/figures.h>
#include <mote/materials.h>
#include <mote/minimap.h>
#include <mote/sight.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace mote {

/// Where a body is and how it moves, in cells and seconds.
struct BodyState
{
    float x = 0; ///< Its centre of mass.
    float y = 0;
    float angle = 0; ///< Radians; positive turns clockwise on screen, as y grows downwards.
    float vx = 0; ///< Cells a second.
    float vy = 0;
    float spin = 0; ///< Radians a second.
    std::size_t cells = 0;
    float mass = 0; ///< Its cells' densities added up: a cell of water weighs 1.
    bool awake = false; ///< Box2D hasn't put it to sleep.
    bool character = false; ///< A character's body (design 0008).
    std::uint32_t category = category::body; ///< Its category bits (design 0014, D5).
};

/// A picture far behind the grid (design 0042, D5, D6), shown where a cell and the back
/// layer behind it are both air. It scrolls as Godot's Parallax2D does: a `scroll` of 1
/// moves with the world, 0 stays on the screen.
struct Backdrop
{
    std::string image = { }; ///< A PNG, relative to the scripts folder.
    float scroll_x = 1; ///< How much of the camera's motion it takes, 0 to 1.
    float scroll_y = 1;
    float at_x = 0; ///< The world point its picture's top left corner is at.
    float at_y = 0;
    float texel = 1; ///< Cells a pixel of the picture covers.
    bool repeat_x = true;
    bool repeat_y = false;
    /// Where in the world it shows, in cells, corners included; none for everywhere.
    struct Area
    {
        float x0 = 0;
        float y0 = 0;
        float x1 = 0;
        float y1 = 0;
        bool operator==(const Area &) const = default;
    };
    std::optional<Area> area = { };
    Colour tint = { 1, 1, 1 }; ///< Times the ambient light (D7).
    bool operator==(const Backdrop &) const = default;
};

/// The most backdrops a world has (design 0042, D6).
inline constexpr std::size_t max_backdrops = 4;

/// A character (design 0008): a body that doesn't turn, walks and jumps under control.
/// Its cells are a capsule, `width` across, over legs `step` cells long; its collision
/// shape is the capsule alone, held over the ground by a spring as long as its legs, so
/// it walks up steps lower than `step`. Speeds are in cells a second.
struct CharacterDef
{
    MaterialId material = 0; ///< A solid. Its density decides floating (D4).
    int width = 6;
    int height = 16;
    int step = 4;
    float max_speed = 60;
    float jump_speed = 55;
    /// The fraction of its ground force it has in the air.
    float air_steer = 0.3f;
    /// The speed of a rise, in cells a second, while it is steered to rise (design 0053,
    /// D2); 0 for a character that can't.
    float levitate_speed = 0;
    /// Its figure's name (design 0043), or empty to be drawn as its capsule's cells.
    std::string figure = { };
};

/// How a character stands and moves, in cells and cells a second.
struct CharacterState
{
    float x = 0; ///< Its centre of mass.
    float y = 0;
    float vx = 0;
    float vy = 0;
    float throttle = 0; ///< Its input, from -1 to 1.
    bool on_ground = false; ///< It stands on ground it can walk on.
    bool rising = false; ///< It levitates, steered to rise (design 0053).
    float submerged = 0; ///< The fraction of its cells beside liquid.
    /// Its capsule's box, legs included: its top left corner, in cells, and its
    /// CharacterDef's width and height. Without its figure (design 0059, D6).
    float left = 0;
    float top = 0;
    int width = 0;
    int height = 0;
    /// The cell under the middle of its feet: where spawn_character would make it to put
    /// it back where it is (design 0062, D3).
    int feet_x = 0;
    int feet_y = 0;
    /// The cells beside its cells at its last stamp (design 0009, D2), counted by
    /// material, in the order of their ids; air and its own cells left out.
    std::vector<std::pair<MaterialId, std::uint32_t>> touching;
    /// Its figure's name (design 0043; world.set_figure, design 0055), its animation and the
    /// name of the frame it shows; empty without a figure.
    std::string figure;
    std::string animation;
    std::string frame;
    int facing = 1; ///< 1 to the right, -1 to the left.
};

/// A watched body's impact (design 0009, D3): Box2D's hit event, in cells.
struct Hit
{
    BodyId body = BodyId::none; ///< The watched body.
    BodyId other = BodyId::none; ///< The body it hit, or none for the terrain.
    float x = 0; ///< Where they met.
    float y = 0;
    float speed = 0; ///< How fast they met, in cells a second.
};

/// A body that went while the world went on (design 0076): not one a clear or a load took.
struct BodyGone
{
    enum class Why : std::uint8_t {
        lost, ///< It lost cells until no piece was big enough to be a body.
        left, ///< It left the world.
        removed, ///< remove_body().
        shattered, ///< shatter_body().
    };
    BodyId body = BodyId::none;
    Why why = Why::lost;
    float x = 0; ///< Where it was last: its centre of mass, as body() gave it.
    float y = 0;
};

/// A trigger volume (design 0039): an area that reports the bodies that enter and leave
/// it, and a material that fills it or drains from it. A rectangle, corners included, or,
/// if `radius` is above 0, a circle round (x0, y0), as spawn_circle() fills.
struct TriggerDef
{
    int x0 = 0;
    int y0 = 0;
    int x1 = 0;
    int y1 = 0;
    int radius = 0;
    /// The categories of the bodies it sees (D1): by default bodies and characters.
    std::uint32_t mask = category::body | category::character;
    /// The materials it counts (D2), the cells of bodies left out; none: it counts nothing.
    std::vector<MaterialId> materials;
    /// It is filled while it holds at least this many of them.
    std::uint32_t at_least = 1;
};

/// What is in a trigger at the last tick (design 0039, D5).
struct TriggerState
{
    TriggerDef def;
    std::vector<BodyId> bodies; ///< In the order of their ids.
    std::uint32_t count = 0; ///< Cells of its materials.
    bool filled = false;
};

/// A change in a trigger in the last tick (design 0039, D5).
struct TriggerEvent
{
    enum class Type : std::uint8_t { enter, leave, filled, emptied };
    TriggerId trigger = TriggerId::none;
    Type type = Type::enter;
    BodyId body = BodyId::none; ///< For enter and leave.
    std::uint32_t count = 0; ///< For filled and emptied: the count now.
};

/// What World::cast() sees past (design 0014, D5): cells whose category shares no bit
/// with `mask`, and the cells of `through`.
struct CastFilter
{
    std::uint32_t mask = ~std::uint32_t{ 0 };
    BodyId through = BodyId::none;
};

/// The first cell on a line that blocks sight: World::cast() (design 0013, D3).
struct CastHit
{
    int x = 0;
    int y = 0;
    MaterialId material = 0; ///< Air for a cell outside the world.
    BodyId body = BodyId::none; ///< The body whose cell it is, or none for the terrain.
};

/// The speed visual particles are emitted at (design 0025, D3).
struct EmitSpeed
{
    float vx = 0; ///< Cells a second.
    float vy = 0;
    float spread = 0; ///< Cells a second, at random in each direction.
};

/// The simulated world (design 0003): a grid of cells in 64×64 chunks, with rigid bodies
/// made of cells (design 0005), stepped a tick at a time. y grows downwards; (0, 0) is the top left cell. A tick is deterministic: the same
/// world, seed and calls give the same next world.
class World
{
public:
    static constexpr int chunk_size = 64;

    /// A world of chunks_x × chunks_y chunks, all air. Throws std::invalid_argument for a
    /// size below one chunk, and std::out_of_range for a reaction naming an unknown
    /// material.
    World(const Materials &materials, int chunks_x, int chunks_y, std::uint64_t seed);
    ~World();
    World(World &&) noexcept;
    World &operator=(World &&) noexcept;

    /// Runs one tick: the grid, then the bodies and the particles in flight.
    void step();

    /// Ticks run so far.
    std::uint64_t tick() const noexcept;
    std::uint64_t seed() const noexcept;
    int width() const noexcept; ///< In cells.
    int height() const noexcept; ///< In cells.
    const Materials &materials() const noexcept;
    /// How fast the world pulls things down, in cells a second squared: what a body and a
    /// cell in flight fall by (design 0058, D9).
    static float gravity() noexcept;

    /// Air outside the world.
    MaterialId material_at(int x, int y) const noexcept;

    /// Fills the cells within `radius` of (x, y) with `material`; carve_circle() fills them
    /// with air. Cells outside the world are left out. Throws std::out_of_range for an id
    /// that isn't a material.
    void spawn_circle(int x, int y, int radius, MaterialId material);
    void carve_circle(int x, int y, int radius);
    /// Fills a rectangle, corners included.
    void fill_rect(int x0, int y0, int x1, int y1, MaterialId material);
    /// Air everywhere, with no bodies, particles, triggers or effects in flight: a new
    /// level of the same place, so the backdrops stay.
    void clear();
    /// As clear(), and the world becomes chunks_x × chunks_y chunks (design 0048, D1): a
    /// new place, so it has no backdrops either, even at the same size (design 0062, D2).
    /// What was defined stays: the materials, effects, figures and settings, the seed,
    /// and the tick, which goes on. Throws std::invalid_argument for a size the
    /// constructor refuses.
    void clear(int chunks_x, int chunks_y);
    int chunks_x() const noexcept; ///< Its size in chunks.
    int chunks_y() const noexcept;

    /// Coatings (design 0024). A cell's coating and how thick it is, 1 to its coating's
    /// most; a coating of 0 for none, as outside the world.
    struct CoatingAt
    {
        CoatingId coating = 0;
        int amount = 0;
    };
    /// Coats the cell at (x, y), whatever its material, but not air; an amount of 0 takes
    /// its coating off, and one above the coating's most is its most. False outside the
    /// world or on air. Wakes the cell, so its coating's reactions are tried. Throws
    /// std::out_of_range for an id that isn't a coating.
    bool coat(int x, int y, CoatingId coating, int amount);
    /// Coats the cells of a rectangle, corners included, that the coating grows on; how
    /// many.
    std::size_t coat_rect(int x0, int y0, int x1, int y1, CoatingId coating, int amount);
    CoatingAt coating_at(int x, int y) const noexcept;
    /// Cells picked a tick from each chunk that may hold a coating, to grow (D3): 4 by
    /// default, and from 0 to 4096.
    void set_coating_picks(int picks);
    int coating_picks() const noexcept;
    /// In the last tick: cells picked to grow, and those that grew.
    std::size_t coatings_picked() const noexcept;
    std::size_t coatings_grown() const noexcept;

    /// The back layer (design 0042): a material for each cell, behind it, drawn darker
    /// where the cell is air (D1, D3). Only these calls change its materials (D2), but
    /// coatings grow on it and react with the cell in front. Painting a material that isn't
    /// one throws std::out_of_range; painting clears the painted cells' coatings, and air
    /// clears the back. A world never painted keeps no back layer.
    void paint_back(int x0, int y0, int x1, int y1, MaterialId material);
    void paint_back_circle(int x, int y, int radius, MaterialId material);
    /// The back material at (x, y): air for none, and outside the world.
    MaterialId back_at(int x, int y) const noexcept;
    /// The back cell's coating, as coating_at.
    CoatingAt back_coating_at(int x, int y) const noexcept;
    /// Coats a back cell, as coat() does a front one: false outside the world, or where
    /// the back is air.
    bool coat_back(int x, int y, CoatingId coating, int amount);
    /// How dark the back layer is drawn: its colour times this, 0 to 1; 0.55 unless set.
    /// Throws std::out_of_range outside 0 to 1.
    void set_back_shade(float shade);
    float back_shade() const noexcept;
    /// Whether any back cell has been painted since the world was made, cleared or loaded
    /// without one.
    bool has_back() const noexcept;
    /// Whether the back layer is drawn: true unless set, false to tell it from the front
    /// (D10). Only the drawing changes.
    void set_back_drawn(bool drawn) noexcept;
    bool back_drawn() const noexcept;

    /// Backdrops (design 0042, D5 to D9), far to near; a world keeps them, and a save. The
    /// world doesn't load their pictures: the renderer does. Throws std::invalid_argument
    /// for more than max_backdrops, an empty image, a texel that isn't above 0, or a scroll
    /// outside 0 to 1.
    void set_backdrops(std::vector<Backdrop> backdrops);
    const std::vector<Backdrop> &backdrops() const noexcept;

    /// Visual particles (design 0025): specks a cell in size, only looked at. Nothing in
    /// the simulation reads them, and a save leaves them out (D1).
    /// n specks of a kind at (x, y), in cells; how many. Throws std::out_of_range for an
    /// id that isn't a kind of particle.
    std::size_t emit(float x, float y, ParticleId particle, int n, EmitSpeed speed = { });
    /// One at each cell of a rectangle, corners included, or a circle, with a chance (D3).
    std::size_t emit_rect(int x0, int y0, int x1, int y1, ParticleId particle, float chance,
                          EmitSpeed speed = { });
    std::size_t emit_circle(int x, int y, int radius, ParticleId particle, float chance,
                            EmitSpeed speed = { });
    /// One at each marked cell of rows of text, from (x, y) at the top left: any character
    /// but a space or a '.' marks it.
    std::size_t emit_stencil(int x, int y, std::span<const std::string_view> rows,
                             ParticleId particle, EmitSpeed speed = { });
    /// One, with a chance, at each cell of a material in a rectangle, in the cell's colour.
    std::size_t emit_from(int x0, int y0, int x1, int y1, MaterialId material, ParticleId particle,
                          float chance, EmitSpeed speed = { });
    /// The specks now, in no order: for tests and Sonde.
    struct SpeckAt
    {
        float x = 0;
        float y = 0;
        float vx = 0;
        float vy = 0;
        ParticleId particle = 0;
        std::uint32_t colour = 0;
        int life = 0;
    };
    std::vector<SpeckAt> specks() const;
    std::size_t speck_count() const noexcept;
    /// At most this many (8192 by default); at it, a new one replaces the oldest.
    void set_speck_cap(std::size_t cap);
    std::size_t speck_cap() const noexcept;
    /// Cells picked in the view each tick for materials to emit (D4): 512 by default, from 0
    /// to 65536.
    void set_emit_picks(int picks);
    int emit_picks() const noexcept;
    /// In the last tick, and by calls since it: specks emitted, and those the cap replaced.
    std::size_t specks_emitted() const noexcept;
    std::size_t specks_dropped() const noexcept;
    /// The view, in cells, that the renderer shows (D4, D5): where materials emit and the
    /// wind is worked out. A width or height of 0 is the whole world, as before any call.
    void set_view(int x, int y, int width, int height);
    /// The wind (D5) at (x, y), in cells a second: worked out round the view, and the
    /// breeze elsewhere.
    std::pair<float, float> wind_at(float x, float y) const noexcept;
    /// A gust in the next tick: the wind within `radius` of (x, y) pushed by (vx, vy), in
    /// cells a second, less towards its edge.
    void push_wind(float x, float y, float radius, float vx, float vy);

    /// The whole world as it was when save() made it (design 0016, D2): its grid, its
    /// bodies with their ids, its particles in flight, and its triggers with what was in
    /// them (design 0039, D6). A value: copies are cheap, and
    /// share what they hold, which never changes. Empty when default-made.
    class Saved
    {
    public:
        Saved();
        ~Saved();
        Saved(const Saved &);
        Saved &operator=(const Saved &);
        Saved(Saved &&) noexcept;
        Saved &operator=(Saved &&) noexcept;

        bool empty() const noexcept;
        /// About how much memory it holds.
        std::size_t bytes() const noexcept;
        /// The bodies it holds.
        std::size_t bodies() const noexcept;

    private:
        friend class World;
        friend struct WorldAccess; // written to and read from a file (design 0046)
        struct Data;
        std::shared_ptr<const Data> d;
    };
    /// The world as it is.
    Saved save() const;
    /// Clears the world and puts back what `saved` holds: the cells, the bodies with their
    /// ids, and the particles. The tick count goes on, and an id is never given twice: a
    /// body made after a load has an id no saved body had. Box2D's bodies are made again,
    /// so their contacts start afresh. A saved world of another size gives the world its
    /// size, as clear(chunks_x, chunks_y) does (design 0048, D1). Throws
    /// std::invalid_argument for an empty Saved, or one of other materials.
    void load(const Saved &saved);

    /// A body made of `cells` (width × height of them, row by row; 0 where it has none), its
    /// top left cell at (x, y). The materials must be solid. Cells that aren't joined
    /// side to side make separate bodies; this returns the biggest, or none without cells.
    /// If any of its cells would be on solid or powder terrain, or outside the world, it is
    /// made at the nearest place within 32 cells where none is, up first among places as
    /// near; with none, it isn't made, and this returns none (design 0056). The same holds
    /// for spawn_box, spawn_ball and spawn_character.
    /// Throws std::invalid_argument for a wrong count of cells or a material that isn't
    /// solid, and std::out_of_range for an id that isn't a material.
    BodyId spawn_body(int x, int y, int width, int height, std::span<const MaterialId> cells);
    /// A rectangle of `material`, its top left cell at (x, y).
    BodyId spawn_box(int x, int y, int width, int height, MaterialId material);
    /// A disc of `material`, its centre at (x, y): the cells within `radius` of it.
    BodyId spawn_ball(int x, int y, int radius, MaterialId material);

    /// A character (design 0008), the middle of its feet at (x, y): it stands on the
    /// ground whose top row is y. Its id is a body's: body() and push_body() take it. In
    /// terrain, its capsule's cells and legs are moved, or it isn't made, as spawn_body
    /// says (design 0056).
    /// Throws std::invalid_argument for a material that isn't solid, a shape whose
    /// capsule doesn't fit over its legs, a figure that isn't defined, or one whose width
    /// and the capsule's aren't both odd or both even (design 0043, D7); and
    /// std::out_of_range for an unknown material.
    BodyId spawn_character(int x, int y, const CharacterDef &def);
    /// The character's input from the next tick on, until steered again: `throttle` from
    /// -1 (left) to 1 (right), whether to jump, on the ground, or to swim up, in liquid,
    /// and whether to dive, a stroke down in liquid (design 0014, D1). A jump or a dive
    /// is taken once. `rise` is held, not taken once: while it is, a character with a
    /// `levitate_speed` that isn't swimming rises at that speed (design 0053, D2). False
    /// if the id isn't a character's.
    bool steer(BodyId id, float throttle, bool jump, bool dive = false, bool rise = false);
    /// None if the id isn't a character's.
    std::optional<CharacterState> character(BodyId id) const;
    /// Each character, in an order that depends only on the world.
    void for_each_character(const std::function<void(BodyId, const CharacterState &)> &f) const;

    /// Figures (design 0043): a character's frames, swapped into its cells before each stamp.
    /// Keeps a figure by name, replacing one of that name; a character keeps the figure it was
    /// made with, or given by set_figure. A clear or a load keeps the definitions. Throws std::invalid_argument for
    /// an empty name, a size out of range, a frame of the wrong size or with no cells, a
    /// name used twice, a step naming no frame, or no `stand`; and std::out_of_range for a
    /// cell that isn't a material, or std::invalid_argument for one that isn't solid.
    void define_figure(std::string_view name, FigureDef def);
    /// The definition of that name, or none. Defining that name again frees it.
    const FigureDef *figure_def(std::string_view name) const;
    /// The names of the definitions, in order.
    std::vector<std::string> figure_names() const;
    /// Plays the character's animation of that name over the engine's choice, from its
    /// first frame (D5): a `once` one until it ends, others until animated again; an empty
    /// name gives the choice back to the engine. False if the id isn't a character's with
    /// a figure, or its figure has no such animation.
    bool animate(BodyId id, std::string_view name);
    /// Gives the character the figure of that name in place of its own (design 0055, D8): it
    /// goes on with the animation it was playing if the new figure has one of that name, else
    /// with the engine's choice. An empty name takes its figure away, leaving its capsule's
    /// cells. False if the id isn't a character's, there is no such figure, or the figure
    /// doesn't fit the box of cells the character was made with: as big as its capsule and
    /// the figure it was spawned with, and as odd or even in width.
    bool set_figure(BodyId id, std::string_view name);
    /// Turns the character to the right (`dir` > 0) or left (< 0) (D6). False if the id
    /// isn't a character's, or `dir` is 0.
    bool face(BodyId id, int dir);
    /// What the characters' animations did in the last tick: frames' events and `once`
    /// animations' ends, by character in an order that depends only on the world.
    std::span<const AnimationEvent> animation_events() const noexcept;

    /// Reports the body's impacts at `speed` cells a second or faster in hits(), or stops
    /// reporting them at 0 (design 0009, D3). A body that breaks keeps the watch on its
    /// biggest piece, which keeps its id. False if the body is gone; throws
    /// std::invalid_argument for a speed that is negative or not finite.
    bool watch_hits(BodyId id, float speed);
    /// The watched bodies' impacts in the last tick, in the order Box2D reports them: one
    /// for each pair of bodies, the fastest. A hit between two watched bodies is in it
    /// twice, once for each.
    std::span<const Hit> hits() const noexcept;
    /// The bodies the last step took, after those removed or shattered since the step
    /// before it, each once, in the order they went (design 0076, D3): not those a clear
    /// or a load took (D2).
    std::span<const BodyGone> bodies_gone() const noexcept;
    /// Breaks the body into its cells, each flying off at the body's speed there, with a
    /// little scatter (design 0009, D4). False if the body is gone.
    bool shatter_body(BodyId id);
    /// Takes the body and its cells out of the world. False if the body is gone.
    bool remove_body(BodyId id);
    /// The bodies, characters included, with a cell within `radius` of (x, y), in the
    /// order of their ids (design 0009, D5).
    std::vector<BodyId> bodies_in(int x, int y, int radius) const;
    /// Carves the cells within `radius` of (x, y) that are bodies' and not characters':
    /// the terrain and characters stay whole (design 0009, D5).
    void cut_circle(int x, int y, int radius);

    /// A trigger volume (design 0039). After each tick, each trigger finds the bodies with
    /// a cell in it whose category is in its mask, and counts its materials' cells; what
    /// changed since the tick before is in trigger_events(). What is in it when it is made
    /// enters at the next tick. Throws std::invalid_argument for a negative radius, or
    /// materials with an `at_least` of 0, and std::out_of_range for an id that isn't a
    /// material.
    TriggerId add_trigger(const TriggerDef &def);
    /// Puts the trigger's first corner, or a circle's centre, at (x, y), keeping its size,
    /// from the next tick (D4). False if the trigger is gone.
    bool move_trigger(TriggerId id, int x, int y);
    /// Takes the trigger away, with no events. False if it is gone.
    bool remove_trigger(TriggerId id);
    /// None if the trigger is gone.
    std::optional<TriggerState> trigger(TriggerId id) const;
    /// Each trigger, in the order of their ids.
    void for_each_trigger(const std::function<void(TriggerId, const TriggerState &)> &f) const;
    std::size_t trigger_count() const noexcept;
    /// The triggers' changes in the last tick: by trigger, in the order of their ids;
    /// within one, its bodies that left, then those that entered, each in the order of
    /// their ids, then filled or emptied.
    std::span<const TriggerEvent> trigger_events() const noexcept;

    /// Effects (design 0040): spells, explosions and the like, as data the world runs each
    /// tick, after the bodies are stamped and before the triggers look.
    /// Keeps an effect's definition by name, replacing one of that name: effects in flight
    /// go on as the new one says, and a projectile already fired keeps the part that fired
    /// it. A clear or a load keeps the definitions. Throws std::invalid_argument for an
    /// empty name or a part out of range, and std::out_of_range for an id that isn't a
    /// material or a kind of particle.
    void define_effect(std::string_view name, EffectDef def);
    /// The definition of that name, or none. Defining that name again frees it: copy what
    /// you need before calling define_effect.
    const EffectDef *effect_def(std::string_view name) const;
    /// The names of the definitions, in order.
    std::vector<std::string> effect_names() const;
    /// Starts the effect of that name, from the next tick. None if there is no such
    /// definition, or 4096 effects are in flight.
    EffectId play(std::string_view name, const PlayAt &at);
    /// Ends the effect, its projectiles and its lights, with no event. False if it is gone.
    bool stop_effect(EffectId id);
    /// None once it has ended.
    std::optional<EffectState> effect(EffectId id) const;
    /// Each effect in flight, in the order of their ids.
    void for_each_effect(const std::function<void(EffectId, const EffectState &)> &f) const;
    std::size_t effect_count() const noexcept;
    std::size_t projectile_count() const noexcept;
    /// The effect's projectiles in flight, in the order they were loosed (design 0074, D2);
    /// none once the effect has ended.
    std::optional<std::vector<ProjectileState>> projectiles(EffectId id) const;
    /// What happened to the effects in the last tick (D6): their projectiles' hits and
    /// their signals as they ran, then the effects that ended, each in the order of their
    /// ids.
    std::span<const EffectEvent> effect_events() const noexcept;

    /// The body whose cell is at (x, y), or none.
    BodyId body_at(int x, int y) const noexcept;
    /// The first cell from (x0, y0) to (x1, y1) that blocks sight: a solid cell, the
    /// terrain's or a body's; none if the line is clear (design 0013, D3). (x0, y0) itself
    /// is left out, and (x1, y1) is in. The line rounds max(|dx|, |dy|) evenly spaced
    /// points to their cells, as Red Blob Games' "Line drawing on a grid" does. A diagonal
    /// step is blocked where the cells on both of its sides are, and a cell outside the
    /// world blocks, as the world's edge. `filter` leaves out the cells of a body, and those
    /// whose category isn't in its mask (design 0014, D5); the world's edge always blocks.
    std::optional<CastHit> cast(int x0, int y0, int x1, int y1,
                                const CastFilter &filter = { }) const;
    /// Puts the body in the categories `bits`; a body that breaks keeps them in each piece.
    /// False if the body is gone.
    bool set_category(BodyId id, std::uint32_t bits);
    /// None once the body is gone: burnt, dissolved, or broken into pieces too small.
    std::optional<BodyState> body(BodyId id) const;
    /// An impulse at the body's centre of mass, in density × cells × cells a second (a
    /// cell of water weighs 1). False if the body is gone.
    bool push_body(BodyId id, float ix, float iy);
    /// Moves the body, at once, so that its centre of mass, where body() says it is, is at
    /// (x, y), keeping its angle, its id and, for a character, what follows it. It goes
    /// where it fits, as a body made there would: the nearest place within 32 cells where
    /// none of its cells is on solid or powder terrain or outside the world, up first. It
    /// arrives stopped, and awake (design 0059, D4 and D5). False if the body is gone or
    /// nothing near fits, and then it stays where it was.
    bool move_body(BodyId id, float x, float y);
    /// Each body, in an order that depends only on the world.
    void for_each_body(const std::function<void(BodyId, const BodyState &)> &f) const;
    std::size_t body_count() const noexcept;
    /// Bodies Box2D hasn't put to sleep.
    std::size_t awake_bodies() const noexcept;
    /// Box2D shapes of the bodies (polygons) and of the terrain near them (chain segments).
    std::size_t shape_count() const noexcept;
    /// Cells in flight, out of the grid.
    std::size_t particle_count() const noexcept;

    /// Which cells a count takes in (design 0074, D3): all of them, or only the loose ones,
    /// leaving out the cells of bodies and characters, which are in the grid too.
    enum class Count : std::uint8_t { all, loose };
    /// Cells of `material` within `radius` of (x, y), or in the whole world.
    std::size_t count(int x, int y, int radius, MaterialId material,
                      Count which = Count::all) const noexcept;
    std::size_t count(MaterialId material, Count which = Count::all) const noexcept;

    /// Chunks the last tick visited, and cells it changed.
    std::size_t awake_chunks() const noexcept;
    std::size_t updated_cells() const noexcept;

    /// Light (design 0020). Computed at the end of each tick, from that tick's world: the
    /// ambient light, the glowing materials and the lights.
    LightId add_light(const Light &light);
    /// Moves a light; with a body, its offset from the body's centre. False if it is gone.
    bool move_light(LightId id, float x, float y);
    /// Changes everything about a light but its id. False if it is gone.
    bool set_light(LightId id, const Light &light);
    bool remove_light(LightId id);
    /// None once it is gone: removed, or its body gone.
    std::optional<Light> light(LightId id) const;
    /// The lights there are, smallest id first (design 0074, D1): those light() gives.
    std::vector<LightId> lights() const;
    std::size_t light_count() const noexcept;
    /// The light everywhere, before any source: white by default, so a world is lit until
    /// a game makes it dark.
    void set_ambient(const Colour &colour);
    Colour ambient() const noexcept;
    /// The light at a cell, as the last tick left it; none outside the world.
    LightAt light_at(int x, int y) const noexcept;
    /// Cells that glowed in the last tick.
    std::size_t glowing_cells() const noexcept;
    /// The glowing cells and lights the last tick left out, as they couldn't reach what
    /// the sight sees (design 0063).
    std::size_t light_skipped() const noexcept;
    /// How long the last tick's light and sight took, in seconds.
    double light_seconds() const noexcept;

    /// Whether a looker at (x0, y0) sees the cell (x1, y1) (design 0020, D6): a line
    /// between them that no blocking cell crosses, and the cell lit, through what lies
    /// between, or within darkvision. The line is the same both ways, so with the same
    /// filter, A sees B exactly when B sees A.
    bool sees(int x0, int y0, int x1, int y1, const SeeFilter &filter = { }) const;

    /// The player's sight and memory (design 0020, D5, D7).
    Sight &sight() noexcept;
    const Sight &sight() const noexcept;
    /// Remembers every cell as it is now, as a map would show it.
    void remember_all();

    // ---- Heat (design 0080) ----
    /// A cell's temperature, in degrees Celsius; the ambient outside the world.
    float temperature_at(int x, int y) const noexcept;
    /// Sets a cell's temperature; throws std::invalid_argument for one below −273.15 or
    /// above 100000. Nothing outside the world.
    void set_temperature(int x, int y, float degrees);
    /// Adds `degrees` (or takes them away) to the cells within `radius` of (x, y), kept
    /// within −273.15 and 100000; throws std::invalid_argument for degrees not finite.
    void heat(int x, int y, int radius, float degrees);
    /// The open air's temperature, which gases cool or warm towards (D2): 20 by default.
    /// Setting it moves each cell still at the old one to the new.
    float ambient_temperature() const noexcept;
    void set_ambient_temperature(float degrees);
    /// The cells the last tick's heat pass visited.
    std::size_t warm_cells() const noexcept;

    /// The minimap's settings (design 0078).
    Minimap &minimap() noexcept;
    const Minimap &minimap() const noexcept;
    /// Brings the minimap's picture up to date with the sight's memory: the blocks the
    /// sight saw since the last call, and those it saw then and not now; the whole picture
    /// after a clear, a load, a forget(), remember_all() or a change of `cells` (D4).
    /// Kept up only while the minimap is shown.
    const MinimapPicture &update_minimap();
    /// The picture as the last update_minimap() left it.
    const MinimapPicture &minimap_picture() const noexcept;

    /// What the player is shown, from (x, y), `width` × `height` cells (design 0020, D8):
    /// each cell's colour as seen, or as remembered, or 0 where unknown, with its haze in
    /// alpha where seen (design 0021, D4); and its light, as four half floats: the light's
    /// colour, and from 0.5 to 1 for seen, by how well (design 0021, D6), 0.5 for
    /// remembered, 0 for unknown. With the sight's `outside` dimmed, a cell out of view is
    /// shown as it is now, lit, at 0.5 (D7). With the sight off, every cell is seen. A
    /// material's relief shades its light (design 0023, D4); given `relief`, a byte a cell,
    /// it gets that shading, 128 for none and 0 to 255 for 0 to 2, and 128 where not lit.
    /// Given `glow`, four half floats a cell, it gets what each cell gives off, flickered,
    /// with its coating's and its glowing specks', where it is seen or the field of view
    /// reached it, and black elsewhere (design 0026, D2). Given `offsets`, a byte a cell,
    /// it gets where the composite looks the cell up instead, (dx + 1) + 3 × (dy + 1), 4
    /// for none: the air over heat wavers sideways (D8). A flame's cells are shown as air
    /// (design 0027, D3); given `flames`, four half floats a cell, it gets each flame cell's
    /// colour by its age, flickered, where it shows as glow does, and black elsewhere (D1,
    /// D2), for the renderer to draw as one body. Given `medium`, four half floats a cell,
    /// it gets what covers each cell (design 0031): the covering material's mean colour,
    /// lit, brighter at a liquid's surface, times its covering, and its covering in alpha.
    /// A body's cell is lit as the medium's cell beside it on its row. A material that covers
    /// covers its own cells, and a body's cells along a row where it is on both sides of
    /// the body, or on one side with a solid on the other. Where a cell is seen, or with
    /// the sight off or dimmed outside, as it is now; where remembered, by the remembered
    /// material alone; 0 where unknown. A gas with a covering is not in `medium`: it is
    /// drawn as a cloud (design 0036), its cells as air. Given `cloud`, four half floats a
    /// cell, it gets each such gas cell's mean colour, lit, times its covering, and its
    /// covering in alpha, both pulsing by the cell's churn this tick from 0.15 to 1.85
    /// times (design 0037, D6), where seen as the medium is; 0 for another open cell, one of a
    /// gas or a body; and −1 in alpha for any other cell, which a cloud doesn't cover.
    void shown(int x, int y, int width, int height, std::span<std::uint32_t> rgba,
               std::span<std::uint16_t> light, std::span<std::uint8_t> relief = { },
               std::span<std::uint16_t> glow = { }, std::span<std::uint8_t> offsets = { },
               std::span<std::uint16_t> flames = { }, std::span<std::uint16_t> medium = { },
               std::span<std::uint16_t> cloud = { }) const;

    /// Writes each cell's colour, row by row from the top: width() × height() of them.
    void colour(std::span<std::uint32_t> rgba) const;
    /// Writes the colours of the cells from (x, y), `width` × `height` of them, row by row
    /// from the top (design 0019, D3). The rectangle must be inside the world.
    void colour(int x, int y, int width, int height, std::span<std::uint32_t> rgba) const;

private:
    friend struct WorldAccess;
    struct Impl;
    std::unique_ptr<Impl> d;
};

} // namespace mote
