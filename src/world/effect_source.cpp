// An effect's definition written as design 0040's Lua (design 0041, D5).

#include <mote/effects.h>
#include <mote/world.h>

#include <array>
#include <charconv>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>
#include <variant>
#include <vector>

namespace mote {
namespace {

/// The shortest text that reads back as the same float.
std::string number(float v)
{
    if (v == 0)
        return "0"; // not "-0"
    std::array<char, 32> text{ };
    const std::to_chars_result r = std::to_chars(text.data(), text.data() + text.size(), v);
    if (r.ec != std::errc())
        throw std::logic_error("mote::effect_source: a number didn't fit");
    return { text.data(), r.ptr };
}

std::string quoted(std::string_view s)
{
    std::string out = "\"";
    for (const char c : s) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if (static_cast<unsigned char>(c) < 0x20) {
            out += "\\" + std::to_string(static_cast<unsigned char>(c));
        } else {
            out += c;
        }
    }
    return out + "\"";
}

/// A table's fields, in order, each left out at its default.
class Fields
{
public:
    void real(std::string_view key, float v, float fallback)
    {
        if (v != fallback)
            add(key, number(v));
    }
    void whole(std::string_view key, int v, int fallback)
    {
        if (v != fallback)
            add(key, std::to_string(v));
    }
    void flag(std::string_view key, bool v, bool fallback)
    {
        if (v != fallback)
            add(key, v ? "true" : "false");
    }
    void text(std::string_view key, std::string_view v)
    {
        if (!v.empty())
            add(key, quoted(v));
    }
    void add(std::string_view key, std::string value)
    {
        m_fields.push_back(std::string(key) + " = " + std::move(value));
    }
    bool empty() const noexcept { return m_fields.empty(); }

    /// `{ a = 1, b = 2 }`, or `{ }`.
    std::string line() const
    {
        if (m_fields.empty())
            return "{ }";
        std::string out = "{ ";
        for (std::size_t i = 0; i < m_fields.size(); ++i)
            out += (i == 0 ? "" : ", ") + m_fields[i];
        return out + " }";
    }

    /// One field a line, each at `indent`, with a comma after each.
    std::string block(const std::string &indent) const
    {
        std::string out;
        for (const std::string &f : m_fields)
            out += indent + f + ",\n";
        return out;
    }

private:
    std::vector<std::string> m_fields;
};

class Writer
{
public:
    explicit Writer(const Materials &materials) : m_materials(materials) { }

    /// The parts of a list, each on its line at `indent` (D5).
    std::string parts(const std::vector<EffectPart> &parts, const std::string &indent) const
    {
        std::string out;
        for (const EffectPart &part : parts)
            out += indent + this->part(part, indent) + ",\n";
        return out;
    }

private:
    std::string part(const EffectPart &part, const std::string &indent) const
    {
        Fields timing;
        timing.whole("at", part.at, 0);
        timing.whole("every", part.every, 0);
        timing.whole("times", part.times, 1);
        timing.real("chance", part.chance, 1);
        const std::string action =
                std::visit([&](const auto &a) { return this->action(a, indent); }, part.action);
        std::string out = "{ " + action;
        if (!timing.empty()) {
            const std::string rest = timing.line();
            out += ", " + rest.substr(2, rest.size() - 4);
        }
        return out + " }";
    }

    std::string material(MaterialId m) const { return quoted(m_materials[m].name); }

    std::string materials(const std::vector<MaterialId> &list) const
    {
        std::string out = "{ ";
        for (std::size_t i = 0; i < list.size(); ++i)
            out += (i == 0 ? "" : ", ") + material(list[i]);
        return out + " }";
    }

    static std::string colour(const Colour &c)
    {
        return "{ r = " + number(c.r) + ", g = " + number(c.g) + ", b = " + number(c.b) + " }";
    }

    /// `carve` when nothing is pushed, thrown or left; `explode` otherwise.
    std::string action(const ExplodePart &p, const std::string & /*indent*/) const
    {
        const ExplodePart d;
        Fields f;
        f.real("radius", p.radius, d.radius);
        f.real("strength", p.strength, d.strength);
        if (p.push == 0 && p.throw_fraction == 0 && p.throw_speed == d.throw_speed && p.leave == 0
            && p.leave_chance == 0)
            return "carve = " + f.line();
        f.real("push", p.push, d.push);
        f.real("throw", p.throw_fraction, d.throw_fraction);
        f.real("throw_speed", p.throw_speed, d.throw_speed);
        if (p.leave != 0) {
            Fields leave;
            leave.add("material", material(p.leave));
            leave.real("chance", p.leave_chance, 1);
            f.add("leave", leave.line());
        }
        return "explode = " + f.line();
    }
    std::string action(const SpawnPart &p, const std::string & /*indent*/) const
    {
        Fields f;
        f.add("material", material(p.material));
        f.whole("radius", p.radius, 0);
        f.real("chance", p.chance, 1);
        if (!p.over.empty())
            f.add("over", materials(p.over));
        return "spawn = " + f.line();
    }
    std::string action(const EmitPart &p, const std::string & /*indent*/) const
    {
        Fields f;
        f.add("particle", quoted(m_materials.particles().at(p.particle).name));
        f.whole("n", p.n, 1);
        f.real("vx", p.vx, 0);
        f.real("vy", p.vy, 0);
        f.real("spread", p.spread, 0);
        return "emit = " + f.line();
    }
    static std::string action(const LightPart &p, const std::string & /*indent*/)
    {
        const LightPart d;
        Fields f;
        if (p.colour != d.colour)
            f.add("colour", colour(p.colour));
        f.real("radius", p.radius, d.radius);
        f.whole("ticks", p.ticks, d.ticks);
        f.flag("fade", p.fade, d.fade);
        return "light = " + f.line();
    }
    static std::string action(const PushPart &p, const std::string & /*indent*/)
    {
        const PushPart d;
        Fields f;
        f.real("radius", p.radius, d.radius);
        f.real("speed", p.speed, d.speed);
        return "push = " + f.line();
    }
    /// A projectile is written a field a line, its trail a part a line under it.
    std::string action(const ProjectilePart &p, const std::string &indent) const
    {
        const ProjectilePart d;
        Fields f;
        f.real("speed", p.speed, d.speed);
        f.real("angle", p.angle, d.angle);
        f.real("spread", p.spread, d.spread);
        f.real("gravity", p.gravity, d.gravity);
        f.real("drag", p.drag, d.drag);
        f.whole("lifetime", p.lifetime, d.lifetime);
        f.whole("bounces", p.bounces, d.bounces);
        f.real("bounce", p.bounce, d.bounce);
        f.flag("liquids", p.liquids, d.liquids);
        if (!p.through.empty())
            f.add("through", materials(p.through));
        if (p.light.radius > 0) {
            // As the reader takes it: a light's defaults, its ticks and fade unused.
            const LightPart l;
            Fields light;
            if (p.light.colour != l.colour)
                light.add("colour", colour(p.light.colour));
            light.real("radius", p.light.radius, l.radius);
            f.add("light", light.line());
        }
        const std::string inner = indent + "    ";
        if (!p.trail.empty())
            f.add("trail", "{\n" + parts(p.trail, inner + "    ") + inner + "}");
        f.text("on_hit", p.on_hit);
        f.text("on_end", p.on_end);
        if (f.empty())
            return "projectile = { }";
        return "projectile = {\n" + f.block(inner) + indent + "}";
    }
    static std::string action(const PlayPart &p, const std::string & /*indent*/)
    {
        const PlayPart d;
        if (p.count == d.count && p.angle == d.angle && p.spread == d.spread && p.speed == d.speed)
            return "effect = " + quoted(p.name);
        Fields f;
        f.text("name", p.name);
        f.whole("count", p.count, d.count);
        f.real("angle", p.angle, d.angle);
        f.real("spread", p.spread, d.spread);
        f.real("speed", p.speed, d.speed);
        return "effect = " + f.line();
    }
    static std::string action(const SignalPart &p, const std::string & /*indent*/)
    {
        return "signal = " + quoted(p.name);
    }

    const Materials &m_materials;
};

} // namespace

std::string effect_source(const World &world, std::string_view name)
{
    const EffectDef *def = world.effect_def(name);
    if (def == nullptr)
        throw std::out_of_range("mote::effect_source: no effect \"" + std::string(name) + "\"");
    return std::string(effect_source_mark) + " (design 0041).\nreturn {\n"
            + Writer(world.materials()).parts(def->parts, "    ") + "}\n";
}

} // namespace mote
