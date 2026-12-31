#include "introspection/introspection.h"

#include "loop/point_to_cell.h"
#include "render/renderer.h"
#include "scripting/save_file.h"
#include "scripting/scripts.h"
#include "scripting/plain.h"
#include "render/window.h"

#include <mote/camera.h>
#include <mote/input.h>
#include <mote/sound.h>
#include <mote/world.h>

#if MOTE_WITH_SONDE
#  include <sonde/embedded.h>
#  include <sonde/threadport.h>

#  include <SDL3/SDL.h>

#  include <algorithm>
#  include <chrono>
#  include <ctime>
#  include <filesystem>
#  include <array>

#  include <cmath>
#  include <cstdio>
#  include <cstring>
#  include <deque>
#  include <functional>
#  include <memory>
#  include <numbers>
#  include <optional>
#  include <stdexcept>
#endif

namespace mote {

#if MOTE_WITH_SONDE

namespace {

const char *state_name(State state)
{
    switch (state) {
    case State::solid:
        return "solid";
    case State::powder:
        return "powder";
    case State::liquid:
        return "liquid";
    case State::gas:
        return "gas";
    }
    return "?";
}

const Sonde::Value &argument(const Sonde::Values &arguments, const std::string &name)
{
    const auto it = arguments.find(name);
    if (it == arguments.end())
        throw std::invalid_argument("missing argument \"" + name + "\"");
    return it->second;
}

int int_argument(const Sonde::Values &arguments, const std::string &name)
{
    const auto &value = argument(arguments, name).variant();
    // Within ±1,000,000: far beyond any world, and safe to add and square as an int.
    constexpr double limit = 1'000'000;
    double number = 0;
    if (const auto *i = std::get_if<std::int64_t>(&value))
        number = static_cast<double>(*i);
    else if (const auto *d = std::get_if<double>(&value); d && std::floor(*d) == *d)
        number = *d;
    else
        throw std::invalid_argument("\"" + name + "\" must be a whole number");
    if (number < -limit || number > limit)
        throw std::invalid_argument("\"" + name + "\" must be within ±1000000");
    return static_cast<int>(number);
}

/// The wind as a colour: its direction the hue, its speed the brightness (design 0025, D9).
std::array<std::uint8_t, 3> wind_colour(float vx, float vy)
{
    constexpr float full = 10; // cells a second
    const float speed = std::sqrt(vx * vx + vy * vy);
    const float value = std::min(1.0f, speed / full);
    const float turn = (std::atan2(vy, vx) + std::numbers::pi_v<float>)
            / (2 * std::numbers::pi_v<float>); // 0 to 1
    const float h6 = turn * 6;
    const float f = h6 - std::floor(h6);
    const auto sector = static_cast<int>(std::floor(h6)) % 6;
    const float rising = value * f;
    const float falling = value * (1 - f);
    float r = 0;
    float g = 0;
    float b = 0;
    switch (sector) {
    case 0:
        r = value;
        g = rising;
        break;
    case 1:
        r = falling;
        g = value;
        break;
    case 2:
        g = value;
        b = rising;
        break;
    case 3:
        g = falling;
        b = value;
        break;
    case 4:
        r = rising;
        b = value;
        break;
    default:
        r = value;
        b = falling;
        break;
    }
    const auto byte = [](float c) { return static_cast<std::uint8_t>(std::lround(c * 255)); };
    return { byte(r), byte(g), byte(b) };
}

float float_argument(const Sonde::Values &arguments, const std::string &name)
{
    const auto &value = argument(arguments, name).variant();
    double number = 0;
    if (const auto *i = std::get_if<std::int64_t>(&value))
        number = static_cast<double>(*i);
    else if (const auto *d = std::get_if<double>(&value))
        number = *d;
    else
        throw std::invalid_argument("\"" + name + "\" must be a number");
    constexpr double limit = 1e9;
    if (!std::isfinite(number) || number < -limit || number > limit)
        throw std::invalid_argument("\"" + name + "\" must be within ±1e9");
    return static_cast<float>(number);
}

MaterialId material_argument(const World &world, const Sonde::Values &arguments)
{
    const auto &value = argument(arguments, "material").variant();
    const auto *name = std::get_if<std::string>(&value);
    if (!name)
        throw std::invalid_argument("\"material\" must be a material's name, such as \"sand\"");
    if (!world.materials().contains(*name))
        throw std::invalid_argument("no material \"" + *name + "\"");
    return world.materials().id(*name);
}

/// The most ticks sim_stats's step runs in one call: an hour at 60 a second.
constexpr int max_steps = 60 * 60 * 60;

Sonde::PortObject sim_stats(World &world, LoopState &state)
{
    Sonde::PortObject object{ "mote::SimStats", "sim_stats", [&world, &state] {
                                 return Sonde::Values{
                                     { "tick", world.tick() },
                                     { "paused", state.paused },
                                     { "show_chunks", state.show_chunks },
                                     { "show_shapes", state.show_shapes },
                                     { "show_triggers", state.show_triggers },
                                     { "ticks_per_frame", state.ticks_last_frame },
                                     { "awake_chunks", world.awake_chunks() },
                                     { "updated_cells", world.updated_cells() },
                                     { "bodies", world.body_count() },
                                     { "awake_bodies", world.awake_bodies() },
                                     { "shapes", world.shape_count() },
                                     { "particles", world.particle_count() },
                                     { "hits", world.hits().size() },
                                     { "trigger_events", world.trigger_events().size() },
                                     { "light_ms", world.light_seconds() * 1000.0 },
                                     { "light_skipped", world.light_skipped() }, // design 0063
                                     { "coatings_picked", world.coatings_picked() },
                                     { "coatings_grown", world.coatings_grown() },
                                     { "specks", world.speck_count() },
                                     { "specks_emitted", world.specks_emitted() },
                                     { "specks_dropped", world.specks_dropped() },
                                 };
                             } };
    object.write = [&state](const std::string &name, const Sonde::Value &value) {
        const auto *on = std::get_if<bool>(&value.variant());
        if (!on)
            return false;
        bool *target = name == "paused"   ? &state.paused
                : name == "show_chunks"   ? &state.show_chunks
                : name == "show_shapes"   ? &state.show_shapes
                : name == "show_triggers" ? &state.show_triggers
                                          : nullptr;
        if (!target)
            return false;
        *target = *on;
        return true;
    };
    object.methods.push_back({ "step_once", { }, [&world, &state](const Sonde::Values &) {
                                  state.paused = true;
                                  state.step();
                                  return Sonde::Value(world.tick());
                              } });
    // Many ticks in one call, for a shot taken at a given tick (design 0032, D5).
    object.methods.push_back({ "step", { "ticks" }, [&world, &state](const Sonde::Values &a) {
                                  const int ticks = int_argument(a, "ticks");
                                  if (ticks < 1 || ticks > max_steps)
                                      throw std::invalid_argument("\"ticks\" must be from 1 to "
                                                                  + std::to_string(max_steps));
                                  state.paused = true;
                                  for (int i = 0; i < ticks; ++i)
                                      state.step();
                                  return Sonde::Value(world.tick());
                              } });
    return object;
}

/// The worlds the scripts saved (design 0016, D2): "name (bytes, bodies)", by name.
std::string saved_worlds(const Scripts &scripts)
{
    std::string text;
    for (const auto &[name, saved] : scripts.saves()) {
        if (!text.empty())
            text += ", ";
        text += name + " (" + std::to_string(saved.bytes()) + " bytes, "
                + std::to_string(saved.bodies()) + " bodies)";
    }
    return text;
}

Sonde::PortObject world_debug(World &world, const Scripts &scripts)
{
    Sonde::PortObject object{ "mote::WorldDebug", "world_debug", [&world, &scripts] {
                                 return Sonde::Values{
                                     { "width", world.width() },
                                     { "height", world.height() },
                                     { "seed", world.seed() },
                                     { "materials", world.materials().size() },
                                     { "saved", saved_worlds(scripts) },
                                 };
                             } };
    object.rows = [&world](int first, int count) -> std::optional<Sonde::PortRows> {
        const auto &all = world.materials().all();
        Sonde::PortRows rows{ static_cast<int>(all.size()),
                              { "id", "name", "state", "density", "spread", "friction", "lifetime",
                                "becomes" } };
        for (int i = std::max(0, first); i < static_cast<int>(all.size()) && i < first + count;
             ++i) {
            const MaterialDef &m = all[static_cast<std::size_t>(i)];
            rows.rows.push_back(
                    { { std::to_string(i), m.name, state_name(m.state), std::to_string(m.density),
                        std::to_string(m.spread), std::to_string(m.friction),
                        std::to_string(m.lifetime), m.lifetime ? m.becomes : "" } });
        }
        return rows;
    };
    using Args = const Sonde::Values &;
    object.methods = {
        { "spawn_circle",
          { "x", "y", "radius", "material" },
          [&world](Args a) {
              world.spawn_circle(int_argument(a, "x"), int_argument(a, "y"),
                                 int_argument(a, "radius"), material_argument(world, a));
              return Sonde::Value(true);
          } },
        { "carve_circle",
          { "x", "y", "radius" },
          [&world](Args a) {
              world.carve_circle(int_argument(a, "x"), int_argument(a, "y"),
                                 int_argument(a, "radius"));
              return Sonde::Value(true);
          } },
        { "material_at",
          { "x", "y" },
          [&world](Args a) {
              return Sonde::Value(world.materials()[world.material_at(int_argument(a, "x"),
                                                                      int_argument(a, "y"))]
                                          .name);
          } },
        // Coatings (design 0024, D8): what coats a cell, as "moss 3", or "" for none; and
        // coat one, so an agent can try growth.
        { "coating_at",
          { "x", "y" },
          [&world](Args a) {
              const World::CoatingAt c =
                      world.coating_at(int_argument(a, "x"), int_argument(a, "y"));
              if (c.coating == 0)
                  return Sonde::Value(std::string());
              return Sonde::Value(world.materials().coatings()[c.coating - 1U].name + " "
                                  + std::to_string(c.amount));
          } },
        { "coat",
          { "x", "y", "coating", "amount" },
          [&world](Args a) {
              const auto &value = argument(a, "coating").variant();
              const auto *name = std::get_if<std::string>(&value);
              if (!name || !world.materials().contains_coating(*name))
                  throw std::invalid_argument("\"coating\" must be a coating's name");
              return Sonde::Value(world.coat(int_argument(a, "x"), int_argument(a, "y"),
                                             world.materials().coating(*name),
                                             int_argument(a, "amount")));
          } },
        // The back layer (design 0042, D10): its material and coating at a cell, as
        // "brick, moss 3", "brick", or "air"; and paint and coat it, so an agent can try
        // it.
        { "back_at",
          { "x", "y" },
          [&world](Args a) {
              const int x = int_argument(a, "x");
              const int y = int_argument(a, "y");
              std::string text = world.materials()[world.back_at(x, y)].name;
              const World::CoatingAt c = world.back_coating_at(x, y);
              if (c.coating != 0) {
                  text += ", " + world.materials().coatings()[c.coating - 1U].name + " "
                          + std::to_string(c.amount);
              }
              return Sonde::Value(text);
          } },
        // Figures (design 0043, D8): play a character's animation, as world.animate does; an
        // empty name gives the choice back to the engine.
        { "animate",
          { "id", "name" },
          [&world](Args a) {
              const auto &value = argument(a, "name").variant();
              const auto *name = std::get_if<std::string>(&value);
              if (name == nullptr)
                  throw std::invalid_argument("\"name\" must be an animation's name, or empty");
              const int id = int_argument(a, "id");
              return Sonde::Value(world.animate(BodyId{ static_cast<std::uint32_t>(id) }, *name));
          } },
        { "paint_back",
          { "x0", "y0", "x1", "y1", "material" },
          [&world](Args a) {
              world.paint_back(int_argument(a, "x0"), int_argument(a, "y0"), int_argument(a, "x1"),
                               int_argument(a, "y1"), material_argument(world, a));
              return Sonde::Value(true);
          } },
        { "coat_back",
          { "x", "y", "coating", "amount" },
          [&world](Args a) {
              const auto &value = argument(a, "coating").variant();
              const auto *name = std::get_if<std::string>(&value);
              if (!name || !world.materials().contains_coating(*name))
                  throw std::invalid_argument("\"coating\" must be a coating's name");
              return Sonde::Value(world.coat_back(int_argument(a, "x"), int_argument(a, "y"),
                                                  world.materials().coating(*name),
                                                  int_argument(a, "amount")));
          } },
        // Visual particles and the wind (design 0025, D9): the wind at a point, as
        // "vx vy" in cells a second; and emit specks, so an agent can watch them.
        { "wind_at",
          { "x", "y" },
          [&world](Args a) {
              const auto [vx, vy] = world.wind_at(float_argument(a, "x"), float_argument(a, "y"));
              char text[64];
              std::snprintf(text, sizeof text, "%.2f %.2f", static_cast<double>(vx),
                            static_cast<double>(vy));
              return Sonde::Value(std::string(text));
          } },
        { "emit",
          { "x", "y", "particle", "n" },
          [&world](Args a) {
              const auto &value = argument(a, "particle").variant();
              const auto *name = std::get_if<std::string>(&value);
              if (!name || !world.materials().contains_particle(*name))
                  throw std::invalid_argument("\"particle\" must be a particle's name");
              const int n = int_argument(a, "n");
              if (n < 0 || n > 65536)
                  throw std::invalid_argument("\"n\" must be from 0 to 65536");
              return Sonde::Value(static_cast<std::uint64_t>(
                      world.emit(float_argument(a, "x"), float_argument(a, "y"),
                                 world.materials().particle(*name), n)));
          } },
        { "count_material",
          { "x", "y", "radius", "material" },
          [&world](Args a) {
              return Sonde::Value(world.count(int_argument(a, "x"), int_argument(a, "y"),
                                              int_argument(a, "radius"),
                                              material_argument(world, a)));
          } },
        { "spawn_box",
          { "x", "y", "width", "height", "material" },
          [&world](Args a) {
              return Sonde::Value(static_cast<std::uint64_t>(world.spawn_box(
                      int_argument(a, "x"), int_argument(a, "y"), int_argument(a, "width"),
                      int_argument(a, "height"), material_argument(world, a))));
          } },
        { "spawn_ball",
          { "x", "y", "radius", "material" },
          [&world](Args a) {
              return Sonde::Value(static_cast<std::uint64_t>(
                      world.spawn_ball(int_argument(a, "x"), int_argument(a, "y"),
                                       int_argument(a, "radius"), material_argument(world, a))));
          } },
        { "push_body",
          { "id", "ix", "iy" },
          [&world](Args a) {
              const int id = int_argument(a, "id");
              if (id < 1)
                  throw std::invalid_argument("\"id\" must be a body's id, from 1");
              return Sonde::Value(world.push_body(BodyId{ static_cast<std::uint32_t>(id) },
                                                  float_argument(a, "ix"),
                                                  float_argument(a, "iy")));
          } },
        { "move_body",
          { "id", "x", "y" },
          [&world](Args a) {
              const int id = int_argument(a, "id");
              if (id < 1)
                  throw std::invalid_argument("\"id\" must be a body's id, from 1");
              return Sonde::Value(world.move_body(BodyId{ static_cast<std::uint32_t>(id) },
                                                  float_argument(a, "x"), float_argument(a, "y")));
          } },
        { "clear",
          { },
          [&world](Args) {
              world.clear();
              return Sonde::Value(true);
          } },
        // To a new size (design 0048, D8). A name of its own: a port method's arguments
        // can't be left out, and a second "clear" is never called (docs/rough-edges.md).
        { "clear_to",
          { "chunks_x", "chunks_y" },
          [&world](Args a) {
              world.clear(int_argument(a, "chunks_x"), int_argument(a, "chunks_y"));
              return Sonde::Value(true);
          } },
    };
    return object;
}

/// The bodies (design 0005, D10): a row each, in the order World::for_each_body gives.
Sonde::PortObject pixel_bodies(World &world)
{
    Sonde::PortObject object{ "mote::PixelBodies", "pixel_bodies", [&world] {
                                 return Sonde::Values{
                                     { "count", world.body_count() },
                                     { "awake", world.awake_bodies() },
                                 };
                             } };
    object.rows = [&world](int first, int count) -> std::optional<Sonde::PortRows> {
        Sonde::PortRows rows{ static_cast<int>(world.body_count()),
                              { "id", "x", "y", "angle", "vx", "vy", "spin", "cells", "mass",
                                "awake", "character" } };
        const auto number = [](float v) {
            char text[32];
            std::snprintf(text, sizeof text, "%.2f", static_cast<double>(v));
            return std::string(text);
        };
        int i = 0;
        world.for_each_body([&](BodyId id, const BodyState &b) {
            if (i >= first && i < first + count)
                rows.rows.push_back({ { std::to_string(static_cast<std::uint32_t>(id)), number(b.x),
                                        number(b.y), number(b.angle), number(b.vx), number(b.vy),
                                        number(b.spin), std::to_string(b.cells), number(b.mass),
                                        b.awake ? "yes" : "no", b.character ? "yes" : "no" } });
            ++i;
        });
        return rows;
    };
    return object;
}

/// The trigger volumes (design 0039, D7): a row each, in the order of their ids.
Sonde::PortObject triggers(World &world)
{
    Sonde::PortObject object{ "mote::Triggers", "triggers", [&world] {
                                 return Sonde::Values{
                                     { "count", world.trigger_count() },
                                     { "events", world.trigger_events().size() },
                                 };
                             } };
    object.rows = [&world](int first, int count) -> std::optional<Sonde::PortRows> {
        Sonde::PortRows rows{ static_cast<int>(world.trigger_count()),
                              { "id", "shape", "mask", "materials", "at_least", "bodies", "count",
                                "filled" } };
        int i = 0;
        world.for_each_trigger([&](TriggerId id, const TriggerState &t) {
            if (i >= first && i < first + count) {
                const TriggerDef &d = t.def;
                char shape[96];
                if (d.radius > 0)
                    std::snprintf(shape, sizeof shape, "circle %d,%d r%d", d.x0, d.y0, d.radius);
                else
                    std::snprintf(shape, sizeof shape, "rect %d,%d to %d,%d", d.x0, d.y0, d.x1,
                                  d.y1);
                std::string materials;
                for (const MaterialId m : d.materials)
                    materials += (materials.empty() ? "" : " ") + world.materials()[m].name;
                std::string bodies;
                for (const BodyId b : t.bodies)
                    bodies += (bodies.empty() ? "" : " ")
                            + std::to_string(static_cast<std::uint32_t>(b));
                rows.rows.push_back(
                        { { std::to_string(static_cast<std::uint32_t>(id)), shape,
                            std::to_string(d.mask), materials, std::to_string(d.at_least), bodies,
                            std::to_string(t.count), t.filled ? "yes" : "no" } });
            }
            ++i;
        });
        return rows;
    };
    return object;
}

/// A method's "name" argument: an effect's name.
std::string effect_name(const Sonde::Values &a)
{
    const auto *name = std::get_if<std::string>(&argument(a, "name").variant());
    if (!name)
        throw std::invalid_argument("\"name\" must be a string");
    return *name;
}

/// The effects (design 0040, D9): a row for each in flight, in the order of their ids; the
/// names of those defined; and methods to play one, and to read and save its source
/// (design 0041, D9).
Sonde::PortObject effects(World &world, const Scripts &scripts)
{
    Sonde::PortObject object{ "mote::Effects", "effects", [&world] {
                                 std::string names;
                                 for (const std::string &name : world.effect_names())
                                     names += (names.empty() ? "" : " ") + name;
                                 return Sonde::Values{
                                     { "count", world.effect_count() },
                                     { "projectiles", world.projectile_count() },
                                     { "events", world.effect_events().size() },
                                     { "defined", names },
                                 };
                             } };
    object.rows = [&world](int first, int count) -> std::optional<Sonde::PortRows> {
        Sonde::PortRows rows{ static_cast<int>(world.effect_count()),
                              { "id", "name", "x", "y", "age", "projectiles" } };
        const auto number = [](float v) {
            char text[32];
            std::snprintf(text, sizeof text, "%.1f", static_cast<double>(v));
            return std::string(text);
        };
        int i = 0;
        world.for_each_effect([&](EffectId id, const EffectState &e) {
            if (i >= first && i < first + count) {
                rows.rows.push_back(
                        { { std::to_string(static_cast<std::uint32_t>(id)), e.name, number(e.x),
                            number(e.y), std::to_string(e.age), std::to_string(e.projectiles) } });
            }
            ++i;
        });
        return rows;
    };
    using Args = const Sonde::Values &;
    object.methods = {
        { "play",
          { "name", "x", "y", "vx", "vy" },
          [&world](Args a) {
              const auto *name = std::get_if<std::string>(&argument(a, "name").variant());
              if (!name)
                  throw std::invalid_argument("\"name\" must be a string");
              if (world.effect_def(*name) == nullptr)
                  throw std::invalid_argument("no effect \"" + *name + "\"");
              PlayAt at;
              at.x = float_argument(a, "x");
              at.y = float_argument(a, "y");
              at.vx = float_argument(a, "vx");
              at.vy = float_argument(a, "vy");
              const EffectId id = world.play(*name, at);
              return Sonde::Value(static_cast<std::int64_t>(static_cast<std::uint32_t>(id)));
          } },
        // Design 0041, D9: the text the effects editor would save, and the save.
        { "source",
          { "name" },
          [&world](Args a) { return Sonde::Value(effect_source(world, effect_name(a))); } },
        { "save",
          { "name" },
          [&scripts](Args a) {
              return Sonde::Value(scripts.save_effect(effect_name(a)).string());
          } },
    };
    return object;
}

/// The characters (design 0008, D7): a row each, in the order World::for_each_character
/// gives.
Sonde::PortObject characters(World &world)
{
    const auto count = [&world] {
        int n = 0;
        world.for_each_character([&n](BodyId, const CharacterState &) { ++n; });
        return n;
    };
    Sonde::PortObject object{ "mote::Characters", "characters",
                              [count] { return Sonde::Values{ { "count", count() } }; } };
    object.rows = [&world, count](int first, int n) -> std::optional<Sonde::PortRows> {
        Sonde::PortRows rows{ count(),
                              { "id", "x", "y", "vx", "vy", "throttle", "on_ground", "rising",
                                "submerged", "touching", "figure", "animation", "frame",
                                "facing" } };
        // What it touches (design 0009, D8), as "water 12, oil 3".
        const auto touching = [&world](const CharacterState &c) {
            std::string text;
            for (const auto &[material, cells] : c.touching) {
                if (!text.empty())
                    text += ", ";
                text += world.materials()[material].name + " " + std::to_string(cells);
            }
            return text;
        };
        const auto number = [](float v) {
            char text[32];
            std::snprintf(text, sizeof text, "%.2f", static_cast<double>(v));
            return std::string(text);
        };
        int i = 0;
        world.for_each_character([&](BodyId id, const CharacterState &c) {
            if (i >= first && i < first + n)
                rows.rows.push_back({ { std::to_string(static_cast<std::uint32_t>(id)), number(c.x),
                                        number(c.y), number(c.vx), number(c.vy), number(c.throttle),
                                        c.on_ground ? "yes" : "no", c.rising ? "yes" : "no",
                                        number(c.submerged), touching(c), c.figure, c.animation,
                                        c.frame, c.facing > 0 ? "right" : "left" } });
            ++i;
        });
        return rows;
    };
    return object;
}

std::string string_argument(const Sonde::Values &arguments, const std::string &name)
{
    const auto &value = argument(arguments, name).variant();
    const auto *text = std::get_if<std::string>(&value);
    if (text == nullptr)
        throw std::invalid_argument("\"" + name + "\" must be a string");
    return *text;
}

/// What the player hears (design 0044, D9): whether it reaches a device, the music, and
/// each bus's gain, low-pass and peak as fields named "<bus>.gain" and so on; a row for
/// each sound playing; and methods to play, stop and change the music.
Sonde::PortObject sound_object(Sound &sound)
{
    Sonde::PortObject object{
        "mote::Sound", "sound",
        [&sound] {
            Sonde::Values v{
                { "device", sound.has_device() },
                { "device_error", sound.device_error() },
                { "music", sound.music() },
                { "playing", static_cast<std::int64_t>(sound.playing().size()) },
            };
            for (const Sound::BusState &b : sound.buses()) {
                v.emplace(b.name + ".gain", static_cast<double>(b.fields.gain));
                v.emplace(b.name + ".low_pass", static_cast<double>(b.fields.low_pass));
                v.emplace(b.name + ".peak", static_cast<double>(b.peak));
            }
            return v;
        }
    };
    object.rows = [&sound](int first, int n) -> std::optional<Sonde::PortRows> {
        const std::vector<Sound::Playing> playing = sound.playing();
        Sonde::PortRows rows{ static_cast<int>(playing.size()),
                              { "id", "name", "bus", "gain", "left", "right", "x", "y", "loop" } };
        const auto number = [](float v) {
            char text[32];
            std::snprintf(text, sizeof text, "%.2f", static_cast<double>(v));
            return std::string(text);
        };
        for (int i = first; i < first + n && i < static_cast<int>(playing.size()); ++i) {
            const Sound::Playing &p = playing[static_cast<std::size_t>(i)];
            rows.rows.push_back({ { std::to_string(p.id), p.name, p.bus, number(p.gain),
                                    number(p.left), number(p.right), p.at ? number(p.at->x) : "",
                                    p.at ? number(p.at->y) : "", p.looping ? "yes" : "no" } });
        }
        return rows;
    };
    using Args = const Sonde::Values &;
    object.methods = {
        { "play",
          { "name" },
          [&sound](Args a) {
              return Sonde::Value(
                      static_cast<std::int64_t>(sound.play(string_argument(a, "name"))));
          } },
        { "stop",
          { "id", "fade" },
          [&sound](Args a) {
              sound.stop(static_cast<std::uint32_t>(int_argument(a, "id")),
                         float_argument(a, "fade"));
              return Sonde::Value(true);
          } },
        { "music",
          { "name", "fade" },
          [&sound](Args a) {
              sound.music(string_argument(a, "name"), float_argument(a, "fade"));
              return Sonde::Value(true);
          } },
    };
    return object;
}

/// The actions (design 0045, D9): the gamepads connected, a row for each action, and
/// methods that hold an action down, or an axis at a value, for some ticks. Sonde's
/// input_gamepad sends a real one to the window surface; these name actions, not buttons.
Sonde::PortObject input_object(Input &input)
{
    Sonde::PortObject object{ "mote::Input", "input", [&input] {
                                 std::string pads;
                                 for (const std::string &pad : input.pads())
                                     pads += (pads.empty() ? "" : ", ") + pad;
                                 return Sonde::Values{
                                     { "actions",
                                       static_cast<std::int64_t>(input.actions().size()) },
                                     { "pads", pads },
                                 };
                             } };
    object.rows = [&input](int first, int n) -> std::optional<Sonde::PortRows> {
        const std::vector<Input::State> states = input.states();
        Sonde::PortRows rows{ static_cast<int>(states.size()),
                              { "name", "kind", "bindings", "down", "value" } };
        for (int i = first; i < first + n && i < static_cast<int>(states.size()); ++i) {
            const Input::State &s = states[static_cast<std::size_t>(i)];
            std::string bindings;
            for (const std::string &b : s.bindings)
                bindings += (bindings.empty() ? "" : " ") + b;
            char value[32];
            std::snprintf(value, sizeof value, "%.2f", static_cast<double>(s.value));
            rows.rows.push_back({ { s.name, s.axis ? "axis" : "button", bindings,
                                    s.down ? "yes" : "no", value } });
        }
        return rows;
    };
    using Args = const Sonde::Values &;
    object.methods = {
        { "press",
          { "action", "ticks" },
          [&input](Args a) {
              input.hold(string_argument(a, "action"), 1,
                         static_cast<int>(int_argument(a, "ticks")));
              return Sonde::Value(true);
          } },
        { "push",
          { "action", "value", "ticks" },
          [&input](Args a) {
              input.hold(string_argument(a, "action"), float_argument(a, "value"),
                         static_cast<int>(int_argument(a, "ticks")));
              return Sonde::Value(true);
          } },
    };
    return object;
}

/// The saves on disk (design 0046, D10): the folder, a row for each save, world, data file
/// and folder in the folder `showing` ("" for the top; design 0048, D8), newest first, and
/// methods to write, read and remove them. A save's read is carried out as the scripts'
/// is, once this frame's hooks have run; a world's, at once.
Sonde::PortObject saves_object(Scripts &scripts)
{
    auto showing = std::make_shared<std::string>();
    Sonde::PortObject object{ "mote::Saves", "saves", [&scripts, showing] {
                                 return Sonde::Values{
                                     { "folder", scripts.saves_folder().string() },
                                     { "showing", *showing },
                                     { "saves",
                                       static_cast<std::int64_t>(scripts.list_saves().size()) },
                                 };
                             } };
    object.write = [showing](const std::string &name, const Sonde::Value &value) {
        const auto *text = std::get_if<std::string>(&value.variant());
        if (name != "showing" || text == nullptr || (!text->empty() && !saves_path(*text)))
            return false;
        *showing = *text;
        return true;
    };
    object.rows = [&scripts, showing](int first, int n) -> std::optional<Sonde::PortRows> {
        const std::vector<Scripts::Listing> saves = scripts.list(*showing);
        Sonde::PortRows rows{ static_cast<int>(saves.size()),
                              { "name", "kind", "time", "bytes", "info" },
                              { } };
        for (int i = first; i < first + n && i < static_cast<int>(saves.size()); ++i) {
            const Scripts::Listing &s = saves[static_cast<std::size_t>(i)];
            std::array<char, 32> time{ };
            const auto t = static_cast<std::time_t>(s.time);
            std::tm local{ };
            localtime_r(&t, &local);
            (void)std::strftime(time.data(), time.size(), "%Y-%m-%d %H:%M:%S", &local);
            static constexpr std::array<const char *, 4> kinds{ "save", "world", "data", "folder" };
            rows.rows.push_back({ { s.name, kinds.at(static_cast<std::size_t>(s.kind)), time.data(),
                                    std::to_string(s.bytes),
                                    s.info.empty() ? std::string() : describe_plain(s.info) } });
        }
        return rows;
    };
    using Args = const Sonde::Values &;
    const auto timed = [](const std::filesystem::path &file, auto write) {
        const auto start = std::chrono::steady_clock::now();
        write();
        const std::chrono::duration<double, std::milli> took =
                std::chrono::steady_clock::now() - start;
        return std::pair{ static_cast<std::uint64_t>(std::filesystem::file_size(file)),
                          took.count() };
    };
    object.methods = {
        { "write",
          { "name" },
          { },
          [&scripts, timed](Args a) {
              const std::filesystem::path file = scripts.save_path(string_argument(a, "name"));
              const auto [bytes, ms] = timed(file, [&] { scripts.write_save(file, { }); });
              return Sonde::Values{ { "bytes", bytes }, { "ms", ms } };
          } },
        { "read",
          { "name" },
          [&scripts](Args a) {
              scripts.ask_read(string_argument(a, "name"));
              return Sonde::Value(true);
          } },
        { "remove",
          { "name" },
          [&scripts](Args a) { return Sonde::Value(scripts.remove(string_argument(a, "name"))); } },
        // Design 0048, D2 and D4: the world alone, to a new file whose name it answers.
        { "write_world",
          { "name" },
          { },
          [&scripts](Args a) {
              const std::string name = string_argument(a, "name");
              std::string written;
              const auto start = std::chrono::steady_clock::now();
              written = scripts.write_world(name, { });
              const std::chrono::duration<double, std::milli> took =
                      std::chrono::steady_clock::now() - start;
              return Sonde::Values{
                  { "file", written },
                  { "bytes",
                    static_cast<std::uint64_t>(
                            std::filesystem::file_size(scripts.world_path(written))) },
                  { "ms", took.count() },
              };
          } },
        { "read_world",
          { "file" },
          [&scripts](Args a) {
              scripts.read_world_file(scripts.world_path(string_argument(a, "file")));
              return Sonde::Value(true);
          } },
    };
    return object;
}

/// The scripts (design 0006, D10 and D11): their state, and methods to reload them and
/// to run Lua in them.
Sonde::PortObject lua(Scripts &scripts)
{
    Sonde::PortObject object{ "mote::Lua", "lua", [&scripts] {
                                 const Scripts::Status &s = scripts.status();
                                 return Sonde::Values{
                                     { "folder", scripts.folder().string() },
                                     { "loaded", s.loaded },
                                     { "reloads", s.reloads },
                                     { "errors", s.errors },
                                     { "last_error", s.last_error },
                                 };
                             } };
    using Args = const Sonde::Values &;
    object.methods = {
        // A reload that fails is an answer, not a failed call (design 0006, D10; design
        // 0064, D4): ok, and the error when it isn't.
        { "reload",
          { },
          { },
          [&scripts](Args) {
              std::string error;
              if (!scripts.reload(&error))
                  return Sonde::Values{ { "ok", false }, { "error", error } };
              return Sonde::Values{ { "ok", true } };
          } },
        { "run",
          { "code" },
          [&scripts](Args a) {
              const auto *code = std::get_if<std::string>(&argument(a, "code").variant());
              if (!code)
                  throw std::invalid_argument("\"code\" must be a string of Lua");
              Scripts::Result result = scripts.run(*code);
              if (!result.ok)
                  throw std::runtime_error(result.text);
              return Sonde::Value(std::move(result.text));
          } },
    };
    return object;
}

/// The modifiers held, as SDL's key events carry them for Dear ImGui (design 0007, D3).
SDL_Keymod modifiers(const Sonde::InputEvent &event)
{
    SDL_Keymod mod = SDL_KMOD_NONE;
    if (event.shift)
        mod |= SDL_KMOD_LSHIFT;
    if (event.control)
        mod |= SDL_KMOD_LCTRL;
    if (event.alt)
        mod |= SDL_KMOD_LALT;
    if (event.meta)
        mod |= SDL_KMOD_LGUI;
    return mod;
}

/// SDL's key for one of Sonde's key names, which are SDL's own ("Left Ctrl"). On macOS
/// SDL renames two of them, "Left Option" and "Left Command" (SDL_cocoakeyboard.m), so
/// SDL_GetKeyFromName() doesn't know Sonde's "Left Alt" and "Left GUI" there.
SDL_Keycode keycode(const std::string &name)
{
    if (name == "Left Alt")
        return SDLK_LALT;
    if (name == "Left GUI")
        return SDLK_LGUI;
    return SDL_GetKeyFromName(name.c_str());
}

/// What Sonde's input left for the frame: where the pointer is, and the text events'
/// strings, which SDL_PushEvent() doesn't copy.
struct Pushed
{
    std::optional<Vec> pointer;
    std::deque<std::string> texts; ///< A deque, so that each stays where it is.
    /// Sonde's gamepads, each a virtual joystick of SDL's own while plugged in.
    std::array<SDL_Joystick *, 1> pads{ };
};

/// Unplugs Sonde's gamepad @p pad, if it is plugged in.
bool unplug(Pushed &pushed, std::size_t pad)
{
    SDL_Joystick *&joystick = pushed.pads.at(pad);
    if (joystick == nullptr)
        return true;
    const SDL_JoystickID id = SDL_GetJoystickID(joystick);
    SDL_CloseJoystick(joystick);
    joystick = nullptr;
    if (std::ranges::all_of(pushed.pads, [](SDL_Joystick *j) { return j == nullptr; }))
        (void)SDL_ResetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS);
    return SDL_DetachVirtualJoystick(id);
}

/// Sonde's gamepad events (Sonde 1.31): SDL is given a virtual gamepad, as Sonde's guide
/// shows, and sends its events itself at the next SDL_PollEvent(), so the game reads it
/// as it reads a real one. Pushed events would change no state SDL keeps.
bool gamepad(Pushed &pushed, const Sonde::InputEvent &event)
{
    using Kind = Sonde::InputEvent::Kind;
    const auto pad = static_cast<std::size_t>(event.gamepad);
    if (pad >= pushed.pads.size())
        return false;
    switch (event.kind) {
    case Kind::GamepadAdded: {
        if (pushed.pads.at(pad) != nullptr)
            return true;
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD; // SDL maps it as a gamepad itself
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "Sonde gamepad";
        // SDL drops a gamepad's presses while none of the program's windows has the
        // keyboard focus, and an agent's game is rarely in front: while Sonde's gamepad is
        // plugged in, the game hears gamepads in the background.
        (void)SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        pushed.pads.at(pad) = SDL_OpenJoystick(SDL_AttachVirtualJoystick(&desc));
        return pushed.pads.at(pad) != nullptr;
    }
    case Kind::GamepadRemoved:
        return unplug(pushed, pad);
    case Kind::GamepadDown:
    case Kind::GamepadUp: {
        const SDL_GamepadButton button =
                SDL_GetGamepadButtonFromString(event.gamepadControl.c_str());
        if (button == SDL_GAMEPAD_BUTTON_INVALID || pushed.pads.at(pad) == nullptr)
            return false;
        return SDL_SetJoystickVirtualButton(pushed.pads.at(pad), button,
                                            event.kind == Kind::GamepadDown);
    }
    case Kind::GamepadAxis: {
        const SDL_GamepadAxis axis = SDL_GetGamepadAxisFromString(event.gamepadControl.c_str());
        if (axis == SDL_GAMEPAD_AXIS_INVALID || pushed.pads.at(pad) == nullptr)
            return false;
        const bool trigger =
                axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
        // A stick from -32767 to 32767; a trigger, on the joystick, from -32768 at rest.
        const double value = trigger ? -32768 + event.value * 65535 : event.value * 32767;
        return SDL_SetJoystickVirtualAxis(pushed.pads.at(pad), axis,
                                          static_cast<Sint16>(std::lround(value)));
    }
    default: // the mouse, keys and text are push()'s
        return false;
    }
}

/// Pushes @p event onto SDL's queue, at point (x, y) of @p window, as real input would
/// come. Returns false for what it doesn't take: a key SDL doesn't know.
bool push(Pushed &pushed, std::uint32_t window, const Sonde::InputEvent &event, float x, float y)
{
    using Kind = Sonde::InputEvent::Kind;
    SDL_Event in{ };
    if (event.kind == Kind::Move || event.kind == Kind::Press || event.kind == Kind::Release)
        pushed.pointer = Vec{ x, y };
    switch (event.kind) {
    case Kind::Move:
        in.type = SDL_EVENT_MOUSE_MOTION;
        in.motion.windowID = window;
        in.motion.x = x;
        in.motion.y = y;
        break;
    case Kind::Press:
    case Kind::Release:
        in.type =
                event.kind == Kind::Press ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        in.button.windowID = window;
        in.button.button = static_cast<Uint8>(event.button);
        in.button.down = event.kind == Kind::Press;
        in.button.clicks = static_cast<Uint8>(event.clicks);
        in.button.x = x;
        in.button.y = y;
        break;
    case Kind::Wheel:
        in.type = SDL_EVENT_MOUSE_WHEEL;
        in.wheel.windowID = window;
        in.wheel.x = static_cast<float>(event.deltaX);
        in.wheel.y = static_cast<float>(event.deltaY);
        in.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
        in.wheel.mouse_x = x;
        in.wheel.mouse_y = y;
        break;
    case Kind::KeyDown:
    case Kind::KeyUp: {
        const SDL_Keycode key = keycode(event.key);
        if (key == SDLK_UNKNOWN)
            return false;
        in.type = event.kind == Kind::KeyDown ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        in.key.windowID = window;
        in.key.key = key;
        in.key.scancode = SDL_GetScancodeFromKey(key, nullptr);
        in.key.mod = modifiers(event);
        in.key.down = event.kind == Kind::KeyDown;
        break;
    }
    case Kind::Text:
        // Design 0007, D4: taken now that the effects editor has a text field. The pump
        // runs before the frame polls, so with none left in the queue every one pushed
        // has been read.
        if (!SDL_HasEvent(SDL_EVENT_TEXT_INPUT))
            pushed.texts.clear();
        pushed.texts.push_back(event.text);
        in.type = SDL_EVENT_TEXT_INPUT;
        in.text.windowID = window;
        in.text.text = pushed.texts.back().c_str();
        break;
    case Kind::GamepadAdded:
    case Kind::GamepadRemoved:
    case Kind::GamepadDown:
    case Kind::GamepadUp:
    case Kind::GamepadAxis:
        return gamepad(pushed, event);
    }
    return SDL_PushEvent(&in);
}

/// A frame for Sonde's window_screenshot (design 0019, D9), from an image read back.
Sonde::SurfaceFrame frame_of(Image &&image)
{
    Sonde::SurfaceFrame frame;
    frame.width = image.width;
    frame.height = image.height;
    frame.rgba = std::move(image.rgba);
    return frame;
}

/// The characters in the camera's view, as places for Sonde's input tools to aim at with
/// "object" (design 0059, D6): each its capsule's box, cut to the view, named "character
/// <id>"; the one the camera follows also as "camera". In cells, for the surface "world",
/// or in the window's points.
std::vector<Sonde::SurfacePlace> character_places(const World &world, const Camera &camera,
                                                  const PointToCell &mapping, bool in_cells)
{
    struct Box
    {
        float x0, y0, x1, y1;
    };
    const float wide = mapping.pixels_wide / mapping.density;
    const float high = mapping.pixels_high / mapping.density;
    // The view, and each box, as the box of its corners: exact unless the camera turns.
    const auto box_of = [](const auto &corner) {
        Box b{ 1e30f, 1e30f, -1e30f, -1e30f };
        for (int k = 0; k < 4; ++k) {
            const auto [x, y] = corner(k);
            b = { std::fmin(b.x0, x), std::fmin(b.y0, y), std::fmax(b.x1, x), std::fmax(b.y1, y) };
        }
        return b;
    };
    Box view{ 0, 0, wide, high };
    if (in_cells) {
        view = box_of([&](int k) {
            float x = 0;
            float y = 0;
            mapping.map((k & 1) != 0 ? wide : 0, (k & 2) != 0 ? high : 0, x, y);
            return std::pair{ x, y };
        });
    }
    const auto target = camera.following();
    std::vector<Sonde::SurfacePlace> places;
    world.for_each_character([&](BodyId id, const CharacterState &c) {
        const auto w = static_cast<float>(c.width);
        const auto h = static_cast<float>(c.height);
        Box b{ c.left, c.top, c.left + w, c.top + h };
        if (!in_cells) {
            b = box_of([&](int k) {
                float x = 0;
                float y = 0;
                mapping.unmap(c.left + ((k & 1) != 0 ? w : 0), c.top + ((k & 2) != 0 ? h : 0), x,
                              y);
                return std::pair{ x, y };
            });
        }
        b = { std::fmax(b.x0, view.x0), std::fmax(b.y0, view.y0), std::fmin(b.x1, view.x1),
              std::fmin(b.y1, view.y1) };
        if (b.x1 <= b.x0 || b.y1 <= b.y0)
            return;
        const Sonde::SurfacePlace place{
            .name = "", .x = b.x0, .y = b.y0, .width = b.x1 - b.x0, .height = b.y1 - b.y0
        };
        places.push_back(place);
        places.back().name = "character " + std::to_string(static_cast<std::uint32_t>(id));
        if (target && target->body == id) {
            places.push_back(place);
            places.back().name = "camera";
        }
    });
    return places;
}

/// What the camera follows, as text: "body 7", "point 120, 40", or "".
std::string following(const Camera &camera)
{
    const auto target = camera.following();
    if (!target)
        return "";
    if (target->body != BodyId::none)
        return "body " + std::to_string(static_cast<std::uint32_t>(target->body));
    return "point " + std::to_string(target->point.x) + ", " + std::to_string(target->point.y);
}

/// A colour as text: "r g b".
std::string colour_text(const Colour &c)
{
    char text[64];
    std::snprintf(text, sizeof text, "%.3g %.3g %.3g", static_cast<double>(c.r),
                  static_cast<double>(c.g), static_cast<double>(c.b));
    return text;
}

/// The light (design 0020): the ambient light, the lights, and what glows.
Sonde::PortObject light_object(World &world)
{
    Sonde::PortObject object{ "mote::Lighting", "light", [&world] {
                                 const Colour a = world.ambient();
                                 return Sonde::Values{
                                     { "ambient_r", static_cast<double>(a.r) },
                                     { "ambient_g", static_cast<double>(a.g) },
                                     { "ambient_b", static_cast<double>(a.b) },
                                     { "lights", world.light_count() },
                                     { "glowing_cells", world.glowing_cells() },
                                     { "light_skipped", world.light_skipped() },
                                     { "light_ms", world.light_seconds() * 1000.0 },
                                 };
                             } };
    object.write = [&world](const std::string &name, const Sonde::Value &value) {
        const auto &v = value.variant();
        double number = 0;
        if (const auto *i = std::get_if<std::int64_t>(&v))
            number = static_cast<double>(*i);
        else if (const auto *d = std::get_if<double>(&v))
            number = *d;
        else
            return false;
        if (!std::isfinite(number) || number < 0)
            return false;
        Colour a = world.ambient();
        float *channel = name == "ambient_r" ? &a.r
                : name == "ambient_g"        ? &a.g
                : name == "ambient_b"        ? &a.b
                                             : nullptr;
        if (!channel)
            return false;
        *channel = static_cast<float>(number);
        world.set_ambient(a);
        return true;
    };
    using Args = const Sonde::Values &;
    object.methods = {
        { "light_at",
          { "x", "y" },
          [&world](Args a) {
              const LightAt at = world.light_at(int_argument(a, "x"), int_argument(a, "y"));
              char text[64];
              std::snprintf(text, sizeof text, " from %.2f %.2f", static_cast<double>(at.dx),
                            static_cast<double>(at.dy));
              return Sonde::Value(colour_text(at.colour) + text);
          } },
    };
    return object;
}

/// What the player sees and remembers (design 0020, D5 and D7).
Sonde::PortObject sight_object(World &world)
{
    Sonde::PortObject object{ "mote::Sight", "sight", [&world] {
                                 const Sight &s = world.sight();
                                 return Sonde::Values{
                                     { "on", s.on() },
                                     { "following", static_cast<std::int64_t>(s.follow) },
                                     { "darkvision", static_cast<double>(s.darkvision) },
                                     { "range", static_cast<double>(s.range) },
                                     { "wall_clarity", static_cast<double>(s.wall_clarity) },
                                     { "outside",
                                       s.outside == Outside::dimmed ? std::string("dimmed")
                                                                    : std::string("remembered") },
                                     { "viewpoints", s.viewpoints.size() },
                                     { "seen_cells", s.seen_count() },
                                     { "remembered_cells", s.remembered_count() },
                                 };
                             } };
    object.write = [&world](const std::string &name, const Sonde::Value &value) {
        const auto &v = value.variant();
        if (name == "outside") {
            const auto *text = std::get_if<std::string>(&v);
            if (text == nullptr || (*text != "remembered" && *text != "dimmed"))
                return false;
            world.sight().outside = *text == "dimmed" ? Outside::dimmed : Outside::remembered;
            return true;
        }
        double number = 0;
        if (const auto *i = std::get_if<std::int64_t>(&v))
            number = static_cast<double>(*i);
        else if (const auto *d = std::get_if<double>(&v))
            number = *d;
        else
            return false;
        if (!std::isfinite(number) || number < 0)
            return false;
        Sight &s = world.sight();
        if (name == "darkvision")
            s.darkvision = static_cast<float>(number);
        else if (name == "range")
            s.range = static_cast<float>(number);
        else if (name == "wall_clarity" && number <= 1)
            s.wall_clarity = static_cast<float>(number);
        else
            return false;
        return true;
    };
    using Args = const Sonde::Values &;
    object.methods = {
        { "reveal",
          { },
          [&world](Args) {
              world.remember_all();
              return Sonde::Value(world.sight().remembered_count());
          } },
        { "forget",
          { },
          [&world](Args) {
              world.sight().forget();
              return Sonde::Value(true);
          } },
        // What it follows, as the camera object's follow (design 0061): a body's id, or 0
        // for none. A method, not a write, so a wrong id is refused with its reason.
        { "follow",
          { "body" },
          [&world](Args a) {
              const int id = int_argument(a, "body");
              if (id < 0)
                  throw std::invalid_argument("\"body\" must be a body's id, or 0 for none");
              const BodyId body{ static_cast<std::uint32_t>(id) };
              if (body != BodyId::none && !world.body(body))
                  throw std::invalid_argument("no body " + std::to_string(id));
              world.sight().follow = body;
              return Sonde::Value(true);
          } },
    };
    return object;
}

/// The look's fields, by the names Sonde shows them under (design 0026, D9).
std::vector<std::pair<std::string, float Look::*>> look_numbers()
{
    return { { "exposure", &Look::exposure },
             { "glow", &Look::glow },
             { "saturation", &Look::saturation },
             { "contrast", &Look::contrast } };
}

std::vector<std::pair<std::string, float *>> look_fields(Look &l)
{
    std::vector<std::pair<std::string, float *>> out;
    for (const auto &[name, field] : look_numbers())
        out.emplace_back(name, &(l.*field));
    out.insert(out.end(),
               { { "tint_r", &l.tint.r },
                 { "tint_g", &l.tint.g },
                 { "tint_b", &l.tint.b },
                 { "vignette_strength", &l.vignette.strength },
                 { "vignette_from", &l.vignette.from },
                 { "vignette_softness", &l.vignette.softness },
                 { "memory_dim", &l.memory.dim },
                 { "memory_grey", &l.memory.grey },
                 { "memory_tint_r", &l.memory.tint.r },
                 { "memory_tint_g", &l.memory.tint.g },
                 { "memory_tint_b", &l.memory.tint.b } });
    return out;
}

/// The backdrops (design 0042, D10): a row each, with what became of its picture.
Sonde::PortObject backdrops_object(const World &world, const WorldRenderer &renderer)
{
    Sonde::PortObject object{ "mote::Backdrops", "backdrops", [&world, &renderer] {
                                 std::size_t loaded = 0;
                                 for (const BackdropImage &image : renderer.backdrops())
                                     loaded += image.error.empty() ? 1 : 0;
                                 return Sonde::Values{
                                     { "count", world.backdrops().size() },
                                     { "loaded", loaded },
                                     { "back_layer", world.has_back() },
                                     { "back_shade", world.back_shade() },
                                 };
                             } };
    object.rows = [&world, &renderer](int first, int count) -> std::optional<Sonde::PortRows> {
        const auto &all = world.backdrops();
        Sonde::PortRows rows{ static_cast<int>(all.size()),
                              { "image", "picture", "scroll", "texel", "area" } };
        const auto number = [](float v) {
            std::array<char, 32> text{ };
            (void)std::snprintf(text.data(), text.size(), "%g", static_cast<double>(v));
            return std::string(text.data());
        };
        const auto &images = renderer.backdrops();
        for (int i = std::max(0, first); i < static_cast<int>(all.size()) && i < first + count;
             ++i) {
            const Backdrop &b = all[static_cast<std::size_t>(i)];
            std::string picture = "not loaded yet";
            if (static_cast<std::size_t>(i) < images.size()) {
                const BackdropImage &image = images[static_cast<std::size_t>(i)];
                picture = image.error.empty()
                        ? std::to_string(image.width) + " x " + std::to_string(image.height)
                        : image.error;
            }
            const std::string area = b.area ? number(b.area->x0) + ", " + number(b.area->y0)
                            + " to " + number(b.area->x1) + ", " + number(b.area->y1)
                                            : "everywhere";
            rows.rows.push_back(
                    { { b.image, picture, number(b.scroll_x) + ", " + number(b.scroll_y),
                        number(b.texel), area } });
        }
        return rows;
    };
    return object;
}

Sonde::PortObject renderer_object(const std::string &backend, const WorldRenderer &renderer,
                                  Camera &camera)
{
    Sonde::PortObject object{ "mote::Renderer", "renderer", [backend, &renderer, &camera] {
                                 Sonde::Values v{
                                     { "backend", backend },
                                     { "passes",
                                       std::string("render.cells, render.light, render.relief, "
                                                   "render.wind, render.scene, render.glow, "
                                                   "render.flames, render.medium") },
                                     { "cells_wide", renderer.cells_wide() },
                                     { "cells_high", renderer.cells_high() },
                                     { "glow_levels", renderer.glow_levels() },
                                     { "glow_first", renderer.glow_first() },
                                 };
                                 Look look = camera.look();
                                 for (const auto &[name, field] : look_fields(look))
                                     v.emplace(name, static_cast<double>(*field));
                                 return v;
                             } };
    // A field written takes the look there at once, from where it is easing to.
    object.write = [&camera](const std::string &name, const Sonde::Value &value) {
        const auto &v = value.variant();
        double number = 0;
        if (const auto *i = std::get_if<std::int64_t>(&v))
            number = static_cast<double>(*i);
        else if (const auto *d = std::get_if<double>(&v))
            number = *d;
        else
            return false;
        if (!std::isfinite(number))
            return false;
        Look look = camera.look_to();
        for (const auto &[field, at] : look_fields(look)) {
            if (field == name) {
                *at = static_cast<float>(number);
                camera.look(look, 0);
                return true;
            }
        }
        return false;
    };
    return object;
}

Sonde::PortObject camera_object(Camera &camera)
{
    Sonde::PortObject object{ "mote::Camera", "camera", [&camera] {
                                 const View &v = camera.view();
                                 return Sonde::Values{
                                     { "x", static_cast<double>(v.centre.x) },
                                     { "y", static_cast<double>(v.centre.y) },
                                     { "width", static_cast<double>(v.size.x) },
                                     { "height", static_cast<double>(v.size.y) },
                                     { "scale", static_cast<double>(v.scale) },
                                     { "whole", camera.whole },
                                     { "following", following(camera) },
                                     { "lead", static_cast<double>(camera.lead) },
                                     { "smoothing", static_cast<double>(camera.smoothing) },
                                     { "busy", camera.busy() },
                                     { "trauma", static_cast<double>(camera.trauma()) },
                                     { "overlay_alpha", static_cast<double>(v.overlay.a) },
                                 };
                             } };
    object.write = [&camera](const std::string &name, const Sonde::Value &value) {
        const auto &v = value.variant();
        double number = 0;
        if (const auto *i = std::get_if<std::int64_t>(&v))
            number = static_cast<double>(*i);
        else if (const auto *d = std::get_if<double>(&v))
            number = *d;
        else if (const auto *b = std::get_if<bool>(&v); b && name == "whole")
            return camera.whole = *b, true;
        else
            return false;
        if (!std::isfinite(number))
            return false;
        const auto f = static_cast<float>(number);
        if (name == "scale")
            camera.set_scale(f);
        else if (name == "lead")
            camera.lead = f;
        else if (name == "smoothing")
            camera.smoothing = f;
        else if (name == "trauma")
            camera.set_trauma(f);
        else
            return false;
        return true;
    };
    using Args = const Sonde::Values &;
    object.methods = {
        { "pan",
          { "x", "y", "seconds" },
          [&camera](Args a) {
              Shot shot;
              shot.pan = Target{ BodyId::none, { float_argument(a, "x"), float_argument(a, "y") } };
              shot.seconds = float_argument(a, "seconds");
              camera.add(shot);
              return Sonde::Value(true);
          } },
        { "zoom",
          { "scale", "seconds" },
          [&camera](Args a) {
              Shot shot;
              shot.zoom = float_argument(a, "scale");
              shot.seconds = float_argument(a, "seconds");
              camera.add(shot);
              return Sonde::Value(true);
          } },
        { "follow",
          { "body" },
          [&camera](Args a) {
              const int id = int_argument(a, "body");
              if (id <= 0)
                  camera.stop_following();
              else
                  camera.follow({ BodyId{ static_cast<std::uint32_t>(id) }, { } });
              return Sonde::Value(true);
          } },
        { "fit",
          { },
          [&camera](Args) {
              camera.fit(0, 0);
              return Sonde::Value(true);
          } },
        { "snap",
          { },
          [&camera](Args) {
              camera.snap();
              return Sonde::Value(true);
          } },
        { "shake",
          { "amount" },
          [&camera](Args a) {
              camera.shake(float_argument(a, "amount"));
              return Sonde::Value(static_cast<double>(camera.trauma()));
          } },
    };
    return object;
}

} // namespace

struct Introspection::Private
{
    Private(std::string name, std::string version)
        : server(std::move(name), std::move(version)), port("game-loop")
    {
    }

    Sonde::EmbeddedServer server;
    Sonde::ThreadPort port;
    bool running = false;
    std::optional<Sonde::PortObjectId> camera; ///< Design 0019, D9.
    std::optional<Sonde::PortObjectId> renderer;
    std::optional<Sonde::PortObjectId> backdrops; ///< Design 0042, D10.
    Pushed pushed;
};

Introspection::Introspection(std::string name, std::string version)
    : d(std::make_unique<Private>(std::move(name), std::move(version)))
{
    d->server.setInstructions(
            "A game built on the Mote engine. The game loop is the port \"game-loop\", which "
            "runs agents' requests once a frame, before the frame's ticks. sim_stats has the "
            "tick, whether the loop is paused, and whether the chunks' rectangles and the "
            "bodies' shapes are drawn (all three writable), and the methods step_once, which "
            "pauses and runs one tick, and step {ticks}, which pauses and runs that many. "
            "world_debug's methods spawn and carve circles of a material "
            "and read the world, and its value saved lists the worlds the scripts saved, with "
            "their sizes; spawn_box and spawn_ball make rigid bodies of a solid "
            "material and return their ids, and push_body gives one an impulse; its table "
            "lists the materials. pixel_bodies' table lists the bodies: where they are and "
            "how they move, and whether each is a character. characters' table lists the "
            "characters: where they are, how they move, their input (throttle, from -1 to 1), "
            "whether they stand on ground they can walk on, the fraction of their cells "
            "in liquid, the cells they touch, counted by material, and, for one with a figure, "
            "its name, its animation and frame, and which way it faces. sim_stats' hits counts "
            "the last tick's impacts of the bodies the scripts watch. lua shows the game's Lua "
            "scripts: whether they are loaded, how "
            "often they were reloaded, and their errors; its method reload loads them again "
            "(failing with the error, the old scripts still running), and run(code) runs Lua "
            "in them and returns its results as text: the world table is there, as in the "
            "scripts. Script errors and print() also go to Sonde's log, category \"lua\". "
            "Cells are counted from the top left; y grows downwards. The input tools "
            "(input_click, input_drag, input_keys...) reach the game as real input does, "
            "through two surfaces: \"world\", whose x and y are cells, for the world and "
            "the sandbox's tools, and \"window\", in points, for the panel. Text input "
            "isn't taken. A click on a cell out of the camera's view is refused. "
            "window_screenshot takes the window as shown, \"world\" as the whole world at "
            "a pixel a cell (all of it, seen or not), \"render.cells\" as the renderer's "
            "image of the cells in view as the player knows them, and \"render.light\" as "
            "its light there (unseen cells black), and \"render.relief\" as how the "
            "materials' relief shades that light (grey, 128 for none). light shows the ambient "
            "light (ambient_r, "
            "_g, _b, writable), how many lights and glowing cells there are, and the light "
            "pass's time; light_at(x, y) gives a cell's light and where it comes from. sight "
            "is what the player sees: what it follows, darkvision, range, wall_clarity and "
            "outside (\"remembered\" or \"dimmed\"; writable), how "
            "many cells are seen now and remembered; reveal() fills the memory, as a scroll "
            "of magic mapping does, and forget() empties it. camera shows the view (its centre x "
            "and y in cells, width, height and "
            "scale in pixels a cell), what it follows, and its trauma; set scale, lead, "
            "smoothing or trauma; pan(x, y, seconds) and zoom(scale, seconds) queue moves, "
            "busy while they run; follow(body), fit(), snap() and shake(amount). renderer "
            "names the GPU backend and lists its passes.");
    d->running = d->server.start();
}

Introspection::~Introspection() = default;

bool Introspection::running() const noexcept
{
    return d->running;
}

void Introspection::show(World &world, LoopState &state, Scripts &scripts)
{
    d->port.addObject(sim_stats(world, state));
    d->port.addObject(world_debug(world, scripts));
    d->port.addObject(pixel_bodies(world));
    d->port.addObject(characters(world));
    d->port.addObject(triggers(world));
    d->port.addObject(effects(world, scripts));
    d->port.addObject(lua(scripts));
    d->port.addObject(saves_object(scripts));
    d->port.addObject(light_object(world));
    d->port.addObject(sight_object(world));
}

void Introspection::show(Input &input)
{
    d->port.addObject(input_object(input));
}

void Introspection::show(Sound &sound)
{
    d->port.addObject(sound_object(sound));
}

void Introspection::show(Window &window, WorldRenderer &renderer, Camera &camera,
                         const World &world, const PointToCell &mapping)
{
    const std::uint32_t id = window.id();
    d->port.addSurface(Sonde::Surface{
            .name = "window",
            .size =
                    [&window, &mapping] {
                        const Size points = window.point_size();
                        return Sonde::SurfaceSize{ .width = static_cast<double>(points.width),
                                                   .height = static_cast<double>(points.height),
                                                   .devicePixelRatio = mapping.density };
                    },
            .input =
                    [id, pushed = &d->pushed](const Sonde::InputEvent &event) {
                        return push(*pushed, id, event, static_cast<float>(event.x),
                                    static_cast<float>(event.y));
                    },
            .places = [&world, &camera,
                       &mapping] { return character_places(world, camera, mapping, false); },
            .frame =
                    [&window](Sonde::SurfaceFrame &frame) {
                        Image image;
                        if (window.screenshot().take(image)) {
                            frame = frame_of(std::move(image));
                            return true;
                        }
                        window.screenshot().ask();
                        return false;
                    },
            .gamepads = 1 });
    // Cells: (x, y) is the point at the middle of the cell there, so a click at a cell's
    // number lands in it (design 0007, D1). Through the camera: a cell out of view is
    // refused, rather than landing elsewhere (design 0019, D9).
    d->port.addSurface(Sonde::Surface{
            .name = "world",
            .size =
                    [&world, &mapping] {
                        return Sonde::SurfaceSize{ .width = static_cast<double>(world.width()),
                                                   .height = static_cast<double>(world.height()),
                                                   .devicePixelRatio = static_cast<double>(
                                                           mapping.view.scale) };
                    },
            .input =
                    [id, &mapping, pushed = &d->pushed](const Sonde::InputEvent &event) {
                        using Kind = Sonde::InputEvent::Kind;
                        // A key has no place: only the pointer's events are checked.
                        if (event.kind == Kind::KeyDown || event.kind == Kind::KeyUp)
                            return push(*pushed, id, event, 0, 0);
                        const float cx = static_cast<float>(event.x) + 0.5f;
                        const float cy = static_cast<float>(event.y) + 0.5f;
                        if (!mapping.shows(cx, cy)) {
                            throw std::invalid_argument(
                                    "the cell isn't in the camera's view: move the camera "
                                    "(the object camera) first");
                        }
                        float x = 0;
                        float y = 0;
                        mapping.unmap(cx, cy, x, y);
                        return push(*pushed, id, event, x, y);
                    },
            .places = [&world, &camera,
                       &mapping] { return character_places(world, camera, mapping, true); },
            // The whole world, at a pixel a cell: an agent's map (D9).
            .frame =
                    [&world](Sonde::SurfaceFrame &frame) {
                        std::vector<std::uint32_t> rgba(static_cast<std::size_t>(world.width())
                                                        * static_cast<std::size_t>(world.height()));
                        world.colour(rgba);
                        frame.width = world.width();
                        frame.height = world.height();
                        frame.rgba.resize(rgba.size() * 4);
                        std::memcpy(frame.rgba.data(), rgba.data(), frame.rgba.size());
                        return true;
                    } });
    // The renderer's passes, for screenshots only (D9; design 0020, D8): with no input
    // function, Sonde's input tools refuse them.
    using Sized = std::function<std::pair<int, int>()>;
    const Sized in_cells = [&renderer] {
        return std::pair{ renderer.cells_wide(), renderer.cells_high() };
    };
    const auto pass = [](std::string name, Readback &readback, Sized sized) {
        return Sonde::Surface{
            .name = name,
            .size =
                    [sized] {
                        const auto [w, h] = sized();
                        return Sonde::SurfaceSize{ .width = static_cast<double>(w),
                                                   .height = static_cast<double>(h),
                                                   .devicePixelRatio = 1 };
                    },
            .frame =
                    [&readback](Sonde::SurfaceFrame &frame) {
                        Image image;
                        if (readback.take(image)) {
                            frame = frame_of(std::move(image));
                            return true;
                        }
                        readback.ask();
                        return false;
                    }
        };
    };
    d->port.addSurface(pass("render.cells", renderer.cells(), in_cells));
    d->port.addSurface(pass("render.light", renderer.light(), in_cells));
    // The scene before the last pass, and the glow added to it, at the window's
    // resolution and half it, untoned, shown clipped to 1 (design 0026, D9).
    d->port.addSurface(pass("render.scene", renderer.scene(), [&renderer] {
        return std::pair{ renderer.scene_wide(), renderer.scene_high() };
    }));
    d->port.addSurface(pass("render.glow", renderer.glow(), [&renderer] {
        return std::pair{ renderer.glow_wide(), renderer.glow_high() };
    }));
    // The flame image as kept, at a texel a cell, clipped to 1 (design 0027, D1).
    d->port.addSurface(pass("render.flames", renderer.flames(), in_cells));
    // What covers each cell, premultiplied by its covering (design 0031).
    d->port.addSurface(pass("render.medium", renderer.medium(), in_cells));
    // The clouds, blurred: the mean of the gases' lit colours times their coverings, and
    // of their coverings in alpha (design 0036, D1).
    d->port.addSurface(pass("render.cloud", renderer.cloud(), in_cells));
    // Relief's shading, grey, from the CPU's copy (design 0023, D6).
    d->port.addSurface(Sonde::Surface{
            .name = "render.relief",
            .size =
                    [&renderer] {
                        return Sonde::SurfaceSize{
                            .width = static_cast<double>(renderer.cells_wide()),
                            .height = static_cast<double>(renderer.cells_high()),
                            .devicePixelRatio = 1
                        };
                    },
            .frame =
                    [&renderer](Sonde::SurfaceFrame &frame) {
                        const std::vector<std::uint8_t> &grey = renderer.relief();
                        const std::size_t n = static_cast<std::size_t>(renderer.cells_wide())
                                * static_cast<std::size_t>(renderer.cells_high());
                        if (n == 0 || grey.size() < n)
                            return false;
                        frame.width = renderer.cells_wide();
                        frame.height = renderer.cells_high();
                        frame.rgba.resize(n * 4);
                        for (std::size_t i = 0; i < n; ++i) {
                            frame.rgba[4 * i] = frame.rgba[4 * i + 1] = frame.rgba[4 * i + 2] =
                                    grey[i];
                            frame.rgba[4 * i + 3] = 255;
                        }
                        return true;
                    } });
    // The wind round the view (design 0025, D9): its direction as the hue, its speed as
    // the brightness, full at 10 cells a second.
    d->port.addSurface(Sonde::Surface{
            .name = "render.wind",
            .size =
                    [&renderer] {
                        return Sonde::SurfaceSize{
                            .width = static_cast<double>(renderer.cells_wide()),
                            .height = static_cast<double>(renderer.cells_high()),
                            .devicePixelRatio = 1
                        };
                    },
            .frame =
                    [&renderer, &world](Sonde::SurfaceFrame &frame) {
                        const int w = renderer.cells_wide();
                        const int h = renderer.cells_high();
                        if (w <= 0 || h <= 0)
                            return false;
                        frame.width = w;
                        frame.height = h;
                        frame.rgba.resize(static_cast<std::size_t>(w) * static_cast<std::size_t>(h)
                                          * 4);
                        for (int j = 0; j < h; ++j) {
                            for (int i = 0; i < w; ++i) {
                                const auto [vx, vy] = world.wind_at(
                                        static_cast<float>(renderer.cells_x() + i) + 0.5f,
                                        static_cast<float>(renderer.cells_y() + j) + 0.5f);
                                const auto rgb = wind_colour(vx, vy);
                                const auto k = 4 * static_cast<std::size_t>(j * w + i);
                                frame.rgba[k] = rgb[0];
                                frame.rgba[k + 1] = rgb[1];
                                frame.rgba[k + 2] = rgb[2];
                                frame.rgba[k + 3] = 255;
                            }
                        }
                        return true;
                    } });
    d->camera = d->port.addObject(camera_object(camera));
    const std::string backend(window.backend());
    d->renderer = d->port.addObject(renderer_object(backend, renderer, camera));
    d->backdrops = d->port.addObject(backdrops_object(world, renderer));
}

void Introspection::hide_surfaces()
{
    d->port.removeSurface("window");
    for (std::size_t pad = 0; pad < d->pushed.pads.size(); ++pad)
        (void)unplug(d->pushed, pad);
    d->port.removeSurface("world");
    d->port.removeSurface("render.cells");
    d->port.removeSurface("render.light");
    d->port.removeSurface("render.relief");
    d->port.removeSurface("render.wind");
    d->port.removeSurface("render.scene");
    d->port.removeSurface("render.glow");
    d->port.removeSurface("render.flames");
    d->port.removeSurface("render.medium");
    if (d->camera)
        d->port.removeObject(*d->camera);
    if (d->renderer)
        d->port.removeObject(*d->renderer);
    if (d->backdrops)
        d->port.removeObject(*d->backdrops);
    d->camera.reset();
    d->renderer.reset();
    d->backdrops.reset();
}

void Introspection::pump()
{
    d->port.pump();
}

std::optional<Vec> Introspection::pointer() const
{
    return d->pushed.pointer;
}

#else

struct Introspection::Private
{
};

// By value, as in the build with Sonde, which moves them into its server.
// NOLINTNEXTLINE(performance-unnecessary-value-param)
Introspection::Introspection(std::string /*name*/, std::string /*version*/) { }

Introspection::~Introspection() = default;

bool Introspection::running() const noexcept
{
    return false;
}

void Introspection::show(World & /*world*/, LoopState & /*state*/, Scripts & /*scripts*/) { }

void Introspection::show(Sound & /*sound*/) { }

void Introspection::show(Input & /*input*/) { }

void Introspection::show(Window & /*window*/, WorldRenderer & /*renderer*/, Camera & /*camera*/,
                         const World & /*world*/, const PointToCell & /*mapping*/)
{
}

void Introspection::hide_surfaces() { }

void Introspection::pump() { }

std::optional<Vec> Introspection::pointer() const
{
    return std::nullopt;
}

#endif

} // namespace mote
