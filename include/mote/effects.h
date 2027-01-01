#pragma once

// Effects (design 0040): spells, explosions and the like, as data the world runs.

#include <mote/ids.h>
#include <mote/light.h>
#include <mote/materials.h>

#include <cstdint>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace mote {

class World;

/// An effect in flight's id: stable while it runs, never reused. 0 is none.
enum class EffectId : std::uint32_t { none = 0 };

/// Carves along rays from the centre, each with `strength`, which each solid or powder
/// cell's hardness uses up (D4). Of what it carves, `throw_fraction` flies off as cells in
/// flight, `leave_chance` becomes `leave`, and the rest becomes air (D5). Pushes the bodies
/// and characters within the radius away from the centre, `push` cells a second at it,
/// less towards the edge.
struct ExplodePart
{
    float radius = 8; ///< Cells.
    float strength = 20;
    float push = 0; ///< Cells a second.
    float throw_fraction = 0;
    float throw_speed = 120; ///< Cells a second, at the centre.
    MaterialId leave = 0; ///< Air for none.
    float leave_chance = 0;

    bool operator==(const ExplodePart &) const = default;
};

/// Fills the cells within `radius` with `material`, each with `chance`: only air cells, or
/// those of `over` too. Never a body's cell.
struct SpawnPart
{
    MaterialId material = 0;
    int radius = 0;
    float chance = 1;
    std::vector<MaterialId> over = { };

    bool operator==(const SpawnPart &) const = default;
};

/// Visual particles, as World::emit.
struct EmitPart
{
    ParticleId particle = 0;
    int n = 1;
    float vx = 0; ///< Cells a second.
    float vy = 0;
    float spread = 0;

    bool operator==(const EmitPart &) const = default;
};

/// A light for `ticks`, fading to nothing if `fade`.
struct LightPart
{
    Colour colour = { 1.0f, 0.85f, 0.6f };
    float radius = 32; ///< Cells.
    int ticks = 10;
    bool fade = true;

    bool operator==(const LightPart &) const = default;
};

/// Pushes the bodies and characters within `radius` away from the centre, `speed` cells a
/// second at it, less towards the edge.
struct PushPart
{
    float radius = 8;
    float speed = 30;

    bool operator==(const PushPart &) const = default;
};

/// Another effect, by name: `count` of them, their directions fanned over `spread`
/// radians round this effect's own, turned by `angle`.
struct PlayPart
{
    std::string name = { };
    int count = 1;
    float angle = 0;
    float spread = 0;
    float speed = 0; ///< Cells a second; 0 keeps this effect's.

    bool operator==(const PlayPart &) const = default;
};

/// Calls the scripts' on_effect with this name (D6).
struct SignalPart
{
    std::string name = { };

    bool operator==(const SignalPart &) const = default;
};

struct EffectPart;

/// A point that flies (D3): from its effect's place, in its effect's direction turned by
/// `angle` and up to `spread` radians either way. It stops at the first cell that blocks
/// it: a solid, a powder, a liquid if `liquids`, a body's or a character's, but not one of
/// `through`, nor, until it has been out of them, those of the body that played it.
struct ProjectilePart
{
    // Declared here and defaulted below EffectPart: `trail` holds parts, which aren't
    // complete yet, and libstdc++ in C++20 would otherwise instantiate the vector's
    // constexpr destructor as soon as EffectPart's variant asks about this type.
    ProjectilePart();
    ProjectilePart(const ProjectilePart &);
    ProjectilePart(ProjectilePart &&) noexcept;
    ProjectilePart &operator=(const ProjectilePart &);
    ProjectilePart &operator=(ProjectilePart &&) noexcept;
    ~ProjectilePart();

    float speed = 0; ///< Cells a second; 0 takes its effect's.
    float angle = 0;
    float spread = 0;
    float gravity = 0; ///< As a cell in flight falls: 1.
    float drag = 0; ///< The fraction of its speed it loses a tick.
    int lifetime = 120; ///< Ticks.
    int bounces = 0;
    float bounce = 0.6f; ///< The speed it keeps off a face.
    bool liquids = false;
    std::vector<MaterialId> through = { };
    /// A light that goes with it; a radius of 0 for none.
    LightPart light = { .colour = { }, .radius = 0, .ticks = 0, .fade = false };
    /// Run along its path, `every` cells (D2): 1 by default. Empty, with no initializer
    /// here: one would need the vector's constructor before EffectPart is complete.
    std::vector<EffectPart> trail;
    std::string on_hit = { }; ///< An effect played where it hits; none if empty.
    std::string on_end = { }; ///< One played where its lifetime ends.

    bool operator==(const ProjectilePart &) const;
};

/// One part of an effect: what it does, and when (D2). A part runs at tick `at` of its
/// effect, then `every` ticks after, `times` in all, each time with `chance`. In a
/// projectile's trail, `every` is in cells along its path instead, and `at` and `times`
/// aren't used.
struct EffectPart
{
    using Action = std::variant<ExplodePart, SpawnPart, EmitPart, LightPart, PushPart,
                                ProjectilePart, PlayPart, SignalPart>;
    Action action;
    int at = 0;
    int every = 0;
    int times = 1;
    float chance = 1;

    bool operator==(const EffectPart &) const = default;
};

inline ProjectilePart::ProjectilePart() = default;
inline ProjectilePart::ProjectilePart(const ProjectilePart &) = default;
inline ProjectilePart::ProjectilePart(ProjectilePart &&) noexcept = default;
inline ProjectilePart &ProjectilePart::operator=(const ProjectilePart &) = default;
inline ProjectilePart &ProjectilePart::operator=(ProjectilePart &&) noexcept = default;
inline ProjectilePart::~ProjectilePart() = default;
inline bool ProjectilePart::operator==(const ProjectilePart &) const = default;

/// An effect (D2): parts, run by the world.
struct EffectDef
{
    std::vector<EffectPart> parts = { };

    bool operator==(const EffectDef &) const = default;
};

/// Where and how an effect is played.
struct PlayAt
{
    float x = 0; ///< Cells.
    float y = 0;
    float vx = 0; ///< Its direction and speed, in cells a second.
    float vy = 0;
    BodyId by = BodyId::none; ///< The body that played it, which its projectiles miss at first.
};

/// An effect in flight, as it is now.
struct EffectState
{
    std::string name = { };
    float x = 0;
    float y = 0;
    int age = 0; ///< Ticks since it started.
    std::size_t projectiles = 0;
};

/// A projectile in flight, as it is now (design 0074, D2).
struct ProjectileState
{
    float x = 0; ///< Cells.
    float y = 0;
    float vx = 0; ///< Cells a second.
    float vy = 0;
    int age = 0; ///< Ticks since it was loosed.
};

/// What the scripts hear of effects (D6).
struct EffectEvent
{
    enum class Type : std::uint8_t {
        hit, ///< A projectile hit `body`, or the terrain's `material`, at (x, y).
        signal, ///< A signal part named `signal` ran at (x, y).
        end ///< The effect ended.
    };
    Type type = Type::end;
    EffectId effect = EffectId::none;
    std::string name = { }; ///< The effect's.
    std::string signal = { };
    float x = 0;
    float y = 0;
    BodyId body = BodyId::none;
    MaterialId material = 0;
    /// Who played the effect: world.play's `by`, or none (design 0062, D1).
    BodyId by = BodyId::none;
};

/// The effect's definition as design 0040's Lua: what the effects editor saves (design
/// 0041, D5), with each field at its default left out, and materials, particles and
/// effects by name. Throws std::out_of_range if no effect has that name.
std::string effect_source(const World &world, std::string_view name);

/// The first line of a file effect_source's text was saved to.
inline constexpr std::string_view effect_source_mark = "-- Written by Mote's effects editor";

} // namespace mote
