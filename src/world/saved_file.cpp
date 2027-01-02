// A saved world written to bytes and read back (design 0046, D4 and D5): field by field,
// in one visitor for each type that both writes and reads, so the two can't drift apart.
// Every material, particle and coating id goes through the palette's map.

#include "world/saved_file.h"

#include "base/bytes.h"
#include "world/world_access.h"
#include "world/world_impl.h"

#include <algorithm>
#include <cmath>
#include <concepts>
#include <exception>
#include <initializer_list>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <utility>
#include <variant>

namespace mote {

namespace detail {

Palette palette_of(const Materials &materials)
{
    Palette p;
    for (const MaterialDef &m : materials.all())
        p.materials.push_back(m.name);
    for (const ParticleDef &particle : materials.particles())
        p.particles.push_back(particle.name);
    for (const CoatingDef &c : materials.coatings())
        p.coatings.push_back(c.name);
    return p;
}

namespace {

void write_names(ByteWriter &out, const std::vector<std::string> &names)
{
    out.put(static_cast<std::uint32_t>(names.size()));
    for (const std::string &name : names)
        out.put(std::string_view(name));
}

std::vector<std::string> read_names(ByteReader &in)
{
    std::vector<std::string> names(in.count(4));
    for (std::string &name : names)
        in.get(name);
    return names;
}

} // namespace

void write_palette(ByteWriter &out, const Palette &palette)
{
    write_names(out, palette.materials);
    write_names(out, palette.particles);
    write_names(out, palette.coatings);
}

Palette read_palette(ByteReader &in)
{
    Palette p;
    p.materials = read_names(in);
    p.particles = read_names(in);
    p.coatings = read_names(in);
    return p;
}

Remap remap(const Palette &saved, const Materials &materials)
{
    const auto missing = [](const char *what, const std::string &name) {
        std::string problem = "the save has the ";
        problem.append(what).append(" \"").append(name).append("\", which this game hasn't");
        return std::invalid_argument(problem);
    };
    Remap r;
    for (const std::string &name : saved.materials) {
        if (!materials.contains(name))
            throw missing("material", name);
        r.materials.push_back(materials.id(name));
    }
    for (const std::string &name : saved.particles) {
        if (!materials.contains_particle(name))
            throw missing("particle", name);
        r.particles.push_back(materials.particle(name));
    }
    r.coatings.push_back(0);
    for (const std::string &name : saved.coatings) {
        if (!materials.contains_coating(name))
            throw missing("coating", name);
        r.coatings.push_back(materials.coating(name));
    }
    return r;
}

namespace {

template <typename T>
concept Scalar = std::is_arithmetic_v<T> || std::is_enum_v<T>;

/// Writes. Each visitor below takes `T &` with T const for writing, so nothing is changed.
class Out
{
public:
    explicit Out(ByteWriter &w) : m_w(w) { }

    template <Scalar T>
    void operator()(const T &value)
    {
        m_w.put(value);
    }
    void operator()(const std::string &text) { m_w.put(std::string_view(text)); }
    void material(const MaterialId &m) { m_w.put(m); }
    void particle(const ParticleId &p) { m_w.put(p); }
    /// A cell's flags, which hold its coating (design 0024).
    void flags(const std::uint8_t &f) { m_w.put(f); }
    template <typename V, typename F>
    void list(const V &items, const F &each)
    {
        m_w.put(static_cast<std::uint32_t>(items.size()));
        for (const auto &item : items)
            each(item);
    }
    template <typename T, typename F>
    void maybe(const std::optional<T> &value, const F &each)
    {
        m_w.put(value.has_value());
        if (value)
            each(*value);
    }

private:
    ByteWriter &m_w;
};

/// The fewest bytes one T takes in a file (design 0069, D3), for a list's count.
template <typename T>
std::size_t least_bytes();

/// Reads, mapping ids by the save's palette.
class In
{
public:
    In(ByteReader &r, const Remap &remap) : m_r(r), m_remap(remap) { }

    template <Scalar T>
    void operator()(T &value)
    {
        m_r.get(value);
    }
    void operator()(std::string &text) { m_r.get(text); }
    void material(MaterialId &m)
    {
        m_r.get(m);
        if (m >= m_remap.materials.size())
            throw BadBytes("a material past the palette's");
        m = m_remap.materials[m];
    }
    void particle(ParticleId &p)
    {
        m_r.get(p);
        if (p >= m_remap.particles.size())
            throw BadBytes("a particle past the palette's");
        p = m_remap.particles[p];
    }
    void flags(std::uint8_t &f)
    {
        m_r.get(f);
        const unsigned coating = (unsigned{ f } >> coating_shift) & 7U;
        if (coating == 0)
            return;
        if (coating >= m_remap.coatings.size())
            throw BadBytes("a coating past the palette's");
        f = static_cast<std::uint8_t>((unsigned{ f } & ~(7U << coating_shift))
                                      | (unsigned{ m_remap.coatings[coating] } << coating_shift));
    }
    template <typename V, typename F>
    void list(V &items, const F &each)
    {
        items.clear();
        // A count no more than the file could hold, each item at its smallest (D3).
        items.resize(m_r.count(least_bytes<typename V::value_type>()));
        for (auto &item : items)
            each(item);
    }
    template <typename T, typename F>
    void maybe(std::optional<T> &value, const F &each)
    {
        bool has = false;
        m_r.get(has);
        value.reset();
        if (has)
            each(value.emplace());
    }

private:
    ByteReader &m_r;
    const Remap &m_remap;
};

template <typename P, typename T>
concept Is = std::same_as<std::remove_const_t<P>, T>;

template <typename IO, Is<Cell> C>
void visit(IO &io, C &c)
{
    io.material(c.material);
    io(c.variant);
    io(c.life);
    io.flags(c.flags);
    io(c.vx);
    io(c.vy);
    io(c.body);
}

template <typename IO, Is<BackCell> C>
void visit(IO &io, C &c)
{
    io.material(c.material);
    io(c.variant);
    io.flags(c.flags);
}

template <typename IO, Is<Colour> C>
void visit(IO &io, C &c)
{
    io(c.r);
    io(c.g);
    io(c.b);
}

template <typename IO, Is<Rect> R>
void visit(IO &io, R &r)
{
    io(r.x0);
    io(r.y0);
    io(r.x1);
    io(r.y1);
}

template <typename IO, Is<Particle> P>
void visit(IO &io, P &p)
{
    visit(io, p.cell);
    io(p.x);
    io(p.y);
    io(p.vx);
    io(p.vy);
}

template <typename IO, Is<LightSlot> L>
void visit(IO &io, L &slot)
{
    io(slot.id);
    auto &l = slot.light;
    io(l.x);
    io(l.y);
    io(l.body);
    visit(io, l.colour);
    io(l.radius);
    io(l.flicker.amount);
    io.maybe(l.flicker.colour, [&](auto &c) { visit(io, c); });
    io(l.flicker.rate);
    io(l.flicker.size);
}

template <typename IO, Is<LightPart> L>
void visit(IO &io, L &l)
{
    visit(io, l.colour);
    io(l.radius);
    io(l.ticks);
    io(l.fade);
}

template <typename IO, Is<ProjectilePart> P>
void visit(IO &io, P &p);

template <typename IO, Is<ExplodePart> P>
void visit(IO &io, P &p)
{
    io(p.radius);
    io(p.strength);
    io(p.push);
    io(p.throw_fraction);
    io(p.throw_speed);
    io.material(p.leave);
    io(p.leave_chance);
}

template <typename IO, Is<SpawnPart> P>
void visit(IO &io, P &p)
{
    io.material(p.material);
    io(p.radius);
    io(p.chance);
    io.list(p.over, [&](auto &m) { io.material(m); });
}

template <typename IO, Is<EmitPart> P>
void visit(IO &io, P &p)
{
    io.particle(p.particle);
    io(p.n);
    io(p.vx);
    io(p.vy);
    io(p.spread);
}

template <typename IO, Is<PushPart> P>
void visit(IO &io, P &p)
{
    io(p.radius);
    io(p.speed);
}

template <typename IO, Is<PlayPart> P>
void visit(IO &io, P &p)
{
    io(p.name);
    io(p.count);
    io(p.angle);
    io(p.spread);
    io(p.speed);
}

template <typename IO, Is<SignalPart> P>
void visit(IO &io, P &p)
{
    io(p.name);
}

template <std::size_t... I>
void read_action(In &io, EffectPart::Action &action, std::size_t index,
                 std::index_sequence<I...> /*all*/)
{
    const bool found =
            ((index == I ? (visit(io, action.template emplace<I>()), true) : false) || ...);
    if (!found)
        throw BadBytes("an effect part of no known kind");
}

void visit(Out &io, const EffectPart::Action &action)
{
    io(static_cast<std::uint8_t>(action.index()));
    std::visit([&](const auto &part) { visit(io, part); }, action);
}

void visit(In &io, EffectPart::Action &action)
{
    std::uint8_t index = 0;
    io(index);
    read_action(io, action, index,
                std::make_index_sequence<std::variant_size_v<EffectPart::Action>>());
}

template <typename IO, Is<EffectPart> P>
void visit(IO &io, P &p)
{
    visit(io, p.action);
    io(p.at);
    io(p.every);
    io(p.times);
    io(p.chance);
}

template <typename IO, Is<ProjectilePart> P>
void visit(IO &io, P &p)
{
    io(p.speed);
    io(p.angle);
    io(p.spread);
    io(p.gravity);
    io(p.drag);
    io(p.lifetime);
    io(p.bounces);
    io(p.bounce);
    io(p.liquids);
    io.list(p.through, [&](auto &m) { io.material(m); });
    visit(io, p.light);
    io.list(p.trail, [&](auto &part) { visit(io, part); });
    io(p.on_hit);
    io(p.on_end);
}

template <typename IO, Is<EffectDef> D>
void visit(IO &io, D &d)
{
    io.list(d.parts, [&](auto &part) { visit(io, part); });
}

template <typename IO, Is<Trigger> T>
void visit(IO &io, T &t)
{
    io(t.def.x0);
    io(t.def.y0);
    io(t.def.x1);
    io(t.def.y1);
    io(t.def.radius);
    io(t.def.mask);
    io.list(t.def.materials, [&](auto &m) { io.material(m); });
    io(t.def.at_least);
    io.list(t.bodies, [&](auto &id) { io(id); });
    io(t.count);
    io(t.filled);
    // `counts` is by material id: made again from def.materials, as add_trigger makes it.
}

template <typename IO, Is<Effect> E>
void visit(IO &io, E &e)
{
    io(e.name);
    io(e.x);
    io(e.y);
    io(e.vx);
    io(e.vy);
    io(e.age);
    io(e.by);
    io.list(e.lights, [&](auto &l) {
        io(l.light);
        io(l.left);
        visit(io, l.def);
    });
}

void visit_def(Out &io, const std::shared_ptr<const ProjectilePart> &def)
{
    io(def != nullptr);
    if (def)
        visit(io, *def);
}

void visit_def(In &io, std::shared_ptr<const ProjectilePart> &def)
{
    bool has = false;
    io(has);
    def.reset();
    if (has) {
        auto part = std::make_shared<ProjectilePart>();
        visit(io, *part);
        def = std::move(part);
    }
}

template <typename IO, Is<Projectile> P>
void visit(IO &io, P &p)
{
    io(p.effect);
    visit_def(io, p.def);
    io(p.x);
    io(p.y);
    io(p.vx);
    io(p.vy);
    io(p.age);
    io(p.bounces);
    io(p.by);
    io(p.clear_of_by);
    io(p.light);
    io.list(p.trail, [&](auto &f) { io(f); });
}

template <typename IO, Is<Backdrop> B>
void visit(IO &io, B &b)
{
    io(b.image);
    io(b.scroll_x);
    io(b.scroll_y);
    io(b.at_x);
    io(b.at_y);
    io(b.texel);
    io(b.repeat_x);
    io(b.repeat_y);
    io.maybe(b.area, [&](auto &a) {
        io(a.x0);
        io(a.y0);
        io(a.x1);
        io(a.y1);
    });
    visit(io, b.tint);
}

template <typename IO, Is<FigureDef> F>
void visit(IO &io, F &f)
{
    io(f.width);
    io(f.height);
    io.list(f.frames, [&](auto &frame) {
        io(frame.name);
        io.list(frame.cells, [&](auto &m) { io.material(m); });
    });
    io.list(f.animations, [&](auto &a) {
        io(a.name);
        io.list(a.frames, [&](auto &step) {
            io(step.frame);
            io(step.ticks);
            io(step.event);
        });
        io(a.ticks);
        io(a.stride);
        io(a.play);
    });
}

/// A figure, by value: read back, it is compiled again for its character, not defined.
template <typename W>
void visit_figure(Out &io, const std::shared_ptr<const Figure> &figure,
                  const std::string & /*name*/, W & /*world*/)
{
    io(figure != nullptr);
    if (figure)
        visit(io, figure->def);
}

template <typename W>
void visit_figure(In &io, std::shared_ptr<const Figure> &figure, const std::string &name, W &world)
{
    bool has = false;
    io(has);
    figure.reset();
    if (has) {
        FigureDef def;
        visit(io, def);
        figure = world.compile_figure(name, std::move(def));
    }
}

template <typename IO, Is<Animated> A, typename W>
void visit(IO &io, A &a, const std::string &name, W &world)
{
    visit_figure(io, a.figure, name, world);
    io.list(a.frames, [&](auto &frame) { io.list(frame, [&](auto &c) { visit(io, c); }); });
    io(a.animation);
    io(a.played);
    io(a.step);
    io(a.ticks);
    io(a.backward);
    io(a.walked);
    io(a.shown_frame);
    io(a.shown_facing);
}

template <typename IO, Is<Character> C, typename W>
void visit(IO &io, C &c, W &world)
{
    io.material(c.def.material);
    io(c.def.width);
    io(c.def.height);
    io(c.def.step);
    io(c.def.max_speed);
    io(c.def.jump_speed);
    io(c.def.air_steer);
    io(c.def.figure);
    io(c.offset_x);
    io(c.offset_y);
    io(c.mass.mass);
    io(c.mass.center.x);
    io(c.mass.center.y);
    io(c.mass.rotationalInertia);
    io(c.capsule_cells);
    io(c.facing);
    io(c.last_x);
    io.maybe(c.animated, [&](auto &a) { visit(io, a, c.def.figure, world); });
    // Its joints are made again at a load, as World::load makes them.
    io(c.pogo_impulse);
    io(c.pogo_velocity);
    io(c.throttle);
    io(c.jump_wanted);
    io(c.dive_wanted);
    io(c.on_ground);
    io(c.walkable);
    io(c.jumping);
    io(c.jump_ticks);
    io(c.stroke_cooldown);
    io.list(c.touching, [&](auto &t) {
        io.material(t.first);
        io(t.second);
    });
}

template <typename IO, Is<SavedBody> B, typename W>
void visit(IO &io, B &b, W &world)
{
    io(b.slot);
    io(b.id);
    io(b.width);
    io(b.height);
    io.list(b.cells, [&](auto &c) { visit(io, c); });
    io.list(b.stamped, [&](auto &s) {
        io(s.world);
        io(s.local);
    });
    io.list(b.was, [&](auto &w) { io(w); });
    io(b.in_world);
    io(b.damaged);
    io(b.submerged);
    io(b.liquid_density);
    io(b.watch);
    io(b.category);
    io(b.where.p.x);
    io(b.where.p.y);
    io(b.where.q.c);
    io(b.where.q.s);
    io(b.velocity.x);
    io(b.velocity.y);
    io(b.spin);
    io(b.awake);
    io.maybe(b.character, [&](auto &c) { visit(io, c, world); });
}

template <typename IO, typename K, typename V, typename F>
void visit_map(IO &io, std::map<K, V> &items, const F &each)
{
    std::vector<std::pair<K, V>> list(items.begin(), items.end());
    io.list(list, [&](auto &kv) {
        io(kv.first);
        each(kv.second);
    });
    items = std::map<K, V>(list.begin(), list.end());
}

template <typename K, typename V, typename F>
void visit_map(Out &io, const std::map<K, V> &items, const F &each)
{
    io(static_cast<std::uint32_t>(items.size()));
    for (const auto &[key, value] : items) {
        io(key);
        each(value);
    }
}

template <typename T>
std::size_t encoded(const T &item)
{
    ByteWriter w;
    Out io(w);
    if constexpr (requires { visit(io, item); }) {
        visit(io, item);
    } else {
        int none = 0; // the world a body's or character's figure would be compiled in
        visit(io, item, none);
    }
    return w.size();
}

template <typename T>
struct IsVector : std::false_type
{
};
template <typename T>
struct IsVector<std::vector<T>> : std::true_type
{
};
template <typename T>
struct IsPair : std::false_type
{
};
template <typename A, typename B>
struct IsPair<std::pair<A, B>> : std::true_type
{
};

/// An effect part at its smallest: of whichever kind is written in the fewest bytes.
template <std::size_t... I>
std::size_t least_effect_part(std::index_sequence<I...> /*all*/)
{
    std::size_t least = std::numeric_limits<std::size_t>::max();
    const auto with = [](auto kind) {
        EffectPart part;
        part.action.template emplace<decltype(kind)::value>();
        return part;
    };
    ((least = std::min(least, encoded(with(std::integral_constant<std::size_t, I>{ })))), ...);
    return least;
}

template <typename T>
std::size_t least_bytes()
{
    if constexpr (Scalar<T>) {
        return sizeof(T);
    } else if constexpr (std::same_as<T, std::string> || IsVector<T>::value) {
        return sizeof(std::uint32_t); // its length, and nothing in it
    } else if constexpr (IsPair<T>::value) {
        return least_bytes<std::remove_const_t<typename T::first_type>>()
                + least_bytes<typename T::second_type>();
    } else if constexpr (std::same_as<T, EffectPart>) {
        static const std::size_t least = least_effect_part(
                std::make_index_sequence<std::variant_size_v<EffectPart::Action>>());
        return least;
    } else if constexpr (
            requires(Out &io, const T &t, int &w) { visit(io, t); }
            || requires(Out &io, const T &t, int &w) { visit(io, t, w); }) {
        // Written as made, a T is at its smallest: no list holds anything, no maybe a value.
        static const std::size_t least = encoded(T{ });
        return least;
    } else {
        return 1; // written field by field where it is listed: at least a byte
    }
}

/// A World::Saved::Data, which only WorldAccess may name.
template <typename IO, typename D, typename W>
void visit_data(IO &io, D &d, W &world)
{
    io(d.width);
    io(d.height);
    io.list(d.cells, [&](auto &c) { visit(io, c); });
    io.list(d.chunks, [&](auto &rects) {
        visit(io, rects.first);
        visit(io, rects.second);
    });
    io.list(d.bodies, [&](auto &b) { visit(io, b, world); });
    io.list(d.particles, [&](auto &p) { visit(io, p); });
    io.list(d.lights, [&](auto &l) { visit(io, l); });
    io(d.next_light);
    visit(io, d.ambient);
    io.list(d.memory, [&](auto &m) { io(m); });
    visit_map(io, d.triggers, [&](auto &t) { visit(io, t); });
    io(d.next_trigger);
    visit_map(io, d.effects, [&](auto &e) { visit(io, e); });
    io.list(d.projectiles, [&](auto &p) { visit(io, p); });
    io(d.next_effect);
    io.list(d.back, [&](auto &c) { visit(io, c); });
    io(d.back_shade);
    io.list(d.backdrops, [&](auto &b) { visit(io, b); });
}

/// Throws BadBytes unless `ok`: what check_saved refuses, named.
void need(bool ok, const std::string &what)
{
    if (!ok)
        throw BadBytes(what);
}

bool finite(std::initializer_list<float> values)
{
    return std::ranges::all_of(values, [](float v) { return std::isfinite(v); });
}

/// A cell held outside the grid, in a body or a particle: never marked as a body's, since
/// it is written into the grid as it is, and its marked bytes would name a body there.
bool loose(const Cell &cell)
{
    return (cell.flags & body_flag) == 0;
}

/// A body's cell, or a figure's: loose, and air or a solid, as spawn_body and
/// define_figure require. The grid moves a liquid or a powder, and writes its speed into
/// the bytes that hold a stamped cell's body slot.
template <typename W>
bool body_cell(const Cell &cell, const W &world)
{
    return loose(cell)
            && (cell.material == 0 || world.compiled.def(cell.material).state == State::solid);
}

/// A character's figure and animation, as its body holds them: each frame the body's size,
/// and each index into the figure within it.
template <typename W>
void check_animated(const Animated &a, std::size_t cells, const W &world)
{
    const auto within = [](int i, std::size_t n) {
        return i == -1 || (i >= 0 && std::cmp_less(i, n));
    };
    const std::size_t frames = a.figure ? a.figure->def.frames.size() : 0;
    const std::size_t animations = a.figure ? a.figure->animations.size() : 0;
    need(a.frames.size() == frames, "a character whose frames aren't its figure's");
    for (const auto &frame : a.frames) {
        need(frame.size() == cells, "a character's frame of another size than its body");
        need(std::ranges::all_of(frame, [&](const Cell &c) { return body_cell(c, world); }),
             "a character's frame of cells no body may have");
    }
    need(within(a.animation, animations) && within(a.played, animations)
                 && within(a.shown_frame, frames),
         "a character's animation or frame its figure hasn't");
    if (a.animation >= 0) {
        const auto &steps = a.figure->animations[static_cast<std::size_t>(a.animation)].steps;
        need(a.step >= 0 && std::cmp_less(a.step, steps.size()),
             "a character's step its animation hasn't");
    }
    need(std::isfinite(a.walked), "a character's walk that isn't finite");
}

/// A body: its size, its cells, its stamps, its character, and the numbers Box2D is given.
template <typename W>
void check_body(const SavedBody &b, std::size_t world_cells, const W &world)
{
    const std::string which = "body " + std::to_string(b.id);
    need(b.width >= 1 && b.height >= 1 && b.width <= max_body_size && b.height <= max_body_size,
         which + " of " + std::to_string(b.width) + " by " + std::to_string(b.height) + " cells");
    const auto cells = static_cast<std::size_t>(b.width) * static_cast<std::size_t>(b.height);
    need(b.cells.size() == cells, which + " whose cells aren't its size");
    need(std::ranges::all_of(b.cells, [&](const Cell &c) { return body_cell(c, world); }),
         which + " of cells no body may have");
    // Its mass is its cells': a body of air has none, and its centre would be 0 ÷ 0.
    need(std::ranges::any_of(b.cells, [](const Cell &c) { return c.material != 0; }),
         which + " of no cells");
    for (const Stamp &stamp : b.stamped) {
        need(stamp.world >= 0 && std::cmp_less(stamp.world, world_cells) && stamp.local >= 0
                     && std::cmp_less(stamp.local, cells),
             which + " stamped outside the world or itself");
    }
    for (const int w : b.was)
        need(w >= 0 && std::cmp_less(w, world_cells), which + " was outside the world");
    // As b2CreateBody checks them, with Box2D's own tests: a place within its bounds, a
    // rotation of length 1, and finite speeds; it refuses a body otherwise, or asserts.
    need(b2IsValidPos(b.where.p) && b2IsValidRot(b.where.q) && b2IsValidVec2(b.velocity)
                 && finite({ b.spin, b.submerged, b.liquid_density, b.watch }),
         which + " whose place or speed isn't finite");
    if (!b.character)
        return;
    const Character &c = *b.character;
    try {
        world.check_character(c.def);
    } catch (const std::exception &e) {
        throw BadBytes(which + ": " + e.what());
    }
    need(c.offset_x >= 0 && c.offset_y >= 0 && c.offset_x + c.def.width <= b.width
                 && c.offset_y + c.def.height <= b.height,
         which + " whose capsule is outside it");
    need(finite({ c.mass.mass, c.mass.center.x, c.mass.center.y, c.mass.rotationalInertia, c.last_x,
                  c.pogo_impulse, c.pogo_velocity, c.throttle }),
         which + " whose character's numbers aren't finite");
    // Its mass is its capsule's, kept because its cells are a frame's (design 0043): each
    // cell of the capsule weighs its material's density, so it is one cell's to all of
    // them. Box2D divides by it: a mass of 1e-41 gave an infinite speed in a tick.
    const float density = world.compiled.def(c.def.material).density;
    const float most = density * static_cast<float>(cells);
    const auto w = static_cast<float>(b.width);
    const auto h = static_cast<float>(b.height);
    need(c.mass.mass >= density * 0.999f && c.mass.mass <= most * 1.001f && c.mass.center.x >= 0
                 && c.mass.center.x <= w && c.mass.center.y >= 0 && c.mass.center.y <= h
                 && c.mass.rotationalInertia >= 0
                 && c.mass.rotationalInertia <= c.mass.mass * (w * w + h * h),
         which + " whose mass its capsule couldn't have");
    if (c.animated)
        check_animated(*c.animated, cells, world);
}

/// What the file says, against itself (design 0069, D2): every index and reference in it
/// within what it refers to, and every number Box2D is given finite. Throws BadBytes naming
/// the first that isn't.
template <typename D, typename W>
void check_saved(const D &d, const W &world)
{
    const auto world_cells = d.cells.size();
    constexpr int c = World::chunk_size;
    const int chunks_x = d.width / c;
    for (std::size_t i = 0; i < d.chunks.size(); ++i) {
        const int x0 = static_cast<int>(i) % chunks_x * c;
        const int y0 = static_cast<int>(i) / chunks_x * c;
        for (const Rect &r : { d.chunks[i].first, d.chunks[i].second }) {
            need(r.empty()
                         || (r.x0 >= x0 && r.x1 < x0 + c && r.y0 >= y0 && r.y1 < y0 + c
                             && r.y0 <= r.y1),
                 "chunk " + std::to_string(i) + "'s rectangle outside it");
        }
    }

    // Bodies (D3): a slot below the world's cells, as no world holds more bodies than it
    // has cells, each slot and id once.
    std::unordered_set<std::uint32_t> slots;
    std::unordered_set<std::uint32_t> ids;
    for (const SavedBody &b : d.bodies) {
        need(b.slot >= 1 && b.slot <= max_slots && b.slot < world_cells,
             "a body in slot " + std::to_string(b.slot));
        need(slots.insert(b.slot).second, "two bodies in slot " + std::to_string(b.slot));
        need(b.id != 0 && ids.insert(b.id).second, "two bodies with id " + std::to_string(b.id));
        check_body(b, world_cells, world);
    }
    for (const Cell &cell : d.cells) {
        const std::uint32_t slot = slot_of(cell);
        need(slot == 0 || slots.contains(slot),
             "a cell naming body slot " + std::to_string(slot) + ", which the file hasn't");
    }

    for (const Particle &p : d.particles) {
        need(finite({ p.x, p.y, p.vx, p.vy }), "a particle whose place or speed isn't finite");
        need(loose(p.cell), "a particle's cell marked as a body's");
    }
    try {
        for (const LightSlot &slot : d.lights)
            check_light(slot.light);
        check_backdrops(d.backdrops);
    } catch (const std::invalid_argument &e) {
        throw BadBytes(e.what());
    }
    for (const auto &[id, t] : d.triggers) {
        need(std::isfinite(t.def.radius) && t.def.radius >= 0,
             "trigger " + std::to_string(id) + " of a radius below 0");
    }
    for (const auto &[id, e] : d.effects)
        need(finite({ e.x, e.y, e.vx, e.vy }), "effect " + std::to_string(id) + " not finite");
    for (const Projectile &p : d.projectiles) {
        need(p.def != nullptr, "a projectile with no part");
        need(p.trail.size() == p.def->trail.size(), "a projectile whose trail isn't its part's");
        need(finite({ p.x, p.y, p.vx, p.vy }), "a projectile whose place or speed isn't finite");
    }
}

/// Each cell in flight's temperature, after the heat list (design 0080, D7); one written
/// without it is at its material's temperature.
void read_flying_heat(In &io, bool written, std::vector<Particle> &particles,
                      const CompiledMaterials &compiled, float ambient)
{
    for (Particle &p : particles) {
        if (written) {
            io(p.temperature);
        } else {
            const Thermal &th = compiled.thermal(p.cell.material);
            p.temperature = th.made_hot ? th.temperature : ambient;
        }
    }
}

} // namespace

} // namespace detail

void WorldAccess::write_saved(detail::ByteWriter &out, const World::Saved &saved)
{
    if (!saved.d)
        throw std::invalid_argument("mote::World: writing an empty Saved");
    detail::Out io(out);
    const World::Impl *none = nullptr;
    detail::visit_data(io, *saved.d, none);
    // Last, in format 1 (design 0080, D9), so a world written before, without it, is read.
    io(saved.d->ambient_temperature);
    io.list(saved.d->heat, [&](auto &h) {
        io(h.first);
        io(h.second);
    });
    // Then each cell in flight's, in order (D7).
    for (const detail::Particle &p : saved.d->particles)
        io(p.temperature);
}

World::Saved WorldAccess::read_saved(detail::ByteReader &in, const detail::Remap &remap,
                                     const World &world)
{
    auto data = std::make_shared<World::Saved::Data>();
    detail::In io(in, remap);
    detail::visit_data(io, *data, *world.d);
    if (in.left() > 0) {
        io(data->ambient_temperature);
        io.list(data->heat, [&](auto &h) {
            io(h.first);
            io(h.second);
        });
    }
    detail::read_flying_heat(io, in.left() > 0, data->particles, world.d->compiled,
                             data->ambient_temperature);
    // A world of any size (design 0048, D1), as long as its parts agree with it.
    constexpr int c = World::chunk_size;
    if (data->width < c || data->height < c || data->width % c != 0 || data->height % c != 0
        || std::int64_t{ data->width } * data->height > std::numeric_limits<int>::max()) {
        throw detail::BadBytes("a world of " + std::to_string(data->width) + " by "
                               + std::to_string(data->height) + " cells");
    }
    const auto cells =
            static_cast<std::size_t>(data->width) * static_cast<std::size_t>(data->height);
    if (data->cells.size() != cells
        || data->chunks.size() != cells / (static_cast<std::size_t>(c) * c)) {
        throw detail::BadBytes("a world whose cells or chunks aren't its size");
    }
    if (!data->memory.empty() && data->memory.size() != cells)
        throw detail::BadBytes("a sight's memory of another size");
    if (!data->back.empty() && data->back.size() != cells)
        throw detail::BadBytes("a back layer of another size");
    const auto warmth = [](float t) { return t >= absolute_zero && t <= hottest; };
    if (!warmth(data->ambient_temperature))
        throw detail::BadBytes("an ambient temperature out of range");
    for (const auto &[i, t] : data->heat) {
        if (i >= cells || !warmth(t))
            throw detail::BadBytes("a cell's temperature out of range, or outside the world");
    }
    for (const detail::Particle &p : data->particles) {
        if (!warmth(p.temperature))
            throw detail::BadBytes("a cell in flight's temperature out of range");
    }
    detail::check_saved(*data, *world.d); // design 0069
    data->materials = world.d->compiled.count();
    for (auto &[id, trigger] : data->triggers) {
        // As add_trigger makes them: none for a trigger that counts no materials, which is
        // never filled, rather than none counted, which 0 at_least would fill.
        trigger.counts.clear();
        if (trigger.def.materials.empty())
            continue;
        trigger.counts.assign(world.d->compiled.count(), 0);
        for (const MaterialId m : trigger.def.materials)
            trigger.counts[m] = 1;
    }
    World::Saved saved;
    saved.d = std::move(data);
    return saved;
}

namespace {

void played_names(const EffectPart &part, std::vector<std::string> &out);

/// The effects a projectile part plays: where it hits, where it ends, and along its trail.
void played_names(const ProjectilePart &p, std::vector<std::string> &out)
{
    if (!p.on_hit.empty())
        out.push_back(p.on_hit);
    if (!p.on_end.empty())
        out.push_back(p.on_end);
    for (const EffectPart &part : p.trail)
        played_names(part, out);
}

void played_names(const EffectPart &part, std::vector<std::string> &out)
{
    if (const auto *play = std::get_if<PlayPart>(&part.action)) {
        out.push_back(play->name);
    } else if (const auto *projectile = std::get_if<ProjectilePart>(&part.action)) {
        played_names(*projectile, out);
    }
}

} // namespace

WorldAccess::EffectDefs WorldAccess::effects_needed(const World &world,
                                                    std::span<const World::Saved *const> saved)
{
    std::vector<std::string> names;
    for (const World::Saved *s : saved) {
        if (s == nullptr || !s->d)
            continue;
        for (const auto &[id, effect] : s->d->effects)
            names.push_back(effect.name);
        for (const detail::Projectile &p : s->d->projectiles) {
            if (p.def)
                played_names(*p.def, names);
        }
    }
    EffectDefs out;
    while (!names.empty()) {
        const std::string name = std::move(names.back());
        names.pop_back();
        if (out.contains(name))
            continue;
        const EffectDef *def = world.effect_def(name);
        if (def == nullptr)
            continue; // already missing: the world reads as it was
        for (const EffectPart &part : def->parts)
            played_names(part, names);
        out.emplace(name, *def);
    }
    return out;
}

void WorldAccess::write_effects(detail::ByteWriter &out, const EffectDefs &defs)
{
    detail::Out io(out);
    detail::visit_map(io, defs, [&](const EffectDef &def) { detail::visit(io, def); });
}

WorldAccess::EffectDefs WorldAccess::read_effects(detail::ByteReader &in,
                                                  const detail::Remap &remap)
{
    EffectDefs defs;
    detail::In io(in, remap);
    detail::visit_map(io, defs, [&](EffectDef &def) { detail::visit(io, def); });
    return defs;
}

World::Saved::Data &WorldAccess::data(World::Saved &saved)
{
    // A Saved shares its data: this one is made its own first, so no other changes with it.
    auto own = std::make_shared<World::Saved::Data>(*saved.d);
    World::Saved::Data &data = *own;
    saved.d = std::move(own);
    return data;
}

void WorldAccess::set_clock(World &world, std::uint64_t seed, std::uint64_t tick)
{
    world.d->seed = seed;
    world.d->tick = tick;
}

std::uint32_t WorldAccess::next_body(const World &world)
{
    return world.d->next_id;
}

void WorldAccess::advance_next_body(World &world, std::uint32_t id)
{
    world.d->next_id = std::max(world.d->next_id, id);
}

} // namespace mote
