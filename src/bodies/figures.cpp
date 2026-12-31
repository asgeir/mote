// Figures (design 0043): a character's frames, picked by its state or by the game, timed in
// ticks or by its stride, mirrored to face its way, and swapped into its cells before the
// stamp. Its capsule, its mover and its mass stay as design 0008 made them.

#include "world/world_impl.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>

namespace mote {

using detail::Animated;
using detail::Body;
using detail::Cell;
using detail::Character;
using detail::Figure;

namespace {

/// Faster than this, in cells a second, it walks and faces the way it goes (D5, D6).
constexpr float moving = 2.0f;
/// Half or more of its cells beside liquid, it swims (as characters.cpp's swimming).
constexpr float swimming = 0.5f;
/// The most cells a figure's frame has each way, as a character's height.
constexpr int max_figure_size = 256;

[[noreturn]] void refuse(std::string_view name, const std::string &what)
{
    throw std::invalid_argument("mote::World::define_figure: \"" + std::string(name) + "\" "
                                + what);
}

void check_frames(std::string_view name, const FigureDef &def,
                  const detail::CompiledMaterials &compiled)
{
    if (def.frames.empty())
        refuse(name, "has no frames");
    std::set<std::string, std::less<>> names;
    const auto size = static_cast<std::size_t>(def.width) * static_cast<std::size_t>(def.height);
    for (const FigureFrame &frame : def.frames) {
        if (frame.name.empty())
            refuse(name, "has a frame with no name");
        if (!names.insert(frame.name).second)
            refuse(name, "has two frames named \"" + frame.name + "\"");
        if (frame.cells.size() != size) {
            refuse(name,
                   "frame \"" + frame.name + "\" has " + std::to_string(frame.cells.size())
                           + " cells, not " + std::to_string(def.width) + " by "
                           + std::to_string(def.height));
        }
        bool any = false;
        for (const MaterialId m : frame.cells) {
            if (m == 0)
                continue;
            any = true;
            if (m >= compiled.count()) {
                throw std::out_of_range("mote::World::define_figure: \"" + std::string(name)
                                        + "\" frame \"" + frame.name + "\": no material "
                                        + std::to_string(m));
            }
            if (compiled.def(m).state != State::solid) {
                refuse(name,
                       "frame \"" + frame.name + "\": a figure's cells must be solid, and "
                               + compiled.def(m).name + " isn't");
            }
        }
        if (!any)
            refuse(name, "frame \"" + frame.name + "\" has no cells");
    }
}

/// An animation's steps, as indices into the figure's frames.
std::vector<Figure::Step> compile_steps(std::string_view name, const FigureDef &def,
                                        const FigureAnimation &animation)
{
    const std::string what = "animation \"" + animation.name + "\" ";
    std::vector<Figure::Step> steps;
    for (const FigureStep &step : animation.frames) {
        const auto found = std::ranges::find(def.frames, step.frame, &FigureFrame::name);
        if (found == def.frames.end())
            refuse(name, what + "names no frame \"" + step.frame + "\"");
        if (step.ticks < 0)
            refuse(name, what + "frame \"" + step.frame + "\" must have ticks of 0 or more");
        steps.push_back({ static_cast<int>(found - def.frames.begin()),
                          step.ticks > 0 ? step.ticks : animation.ticks, step.event });
    }
    return steps;
}

/// The figure's animations' steps, as indices into its frames.
std::vector<Figure::Animation> compile_animations(std::string_view name, const FigureDef &def)
{
    std::vector<Figure::Animation> animations;
    std::set<std::string, std::less<>> names;
    for (const FigureAnimation &animation : def.animations) {
        const std::string what = "animation \"" + animation.name + "\" ";
        if (animation.name.empty())
            refuse(name, "has an animation with no name");
        if (!names.insert(animation.name).second)
            refuse(name, "has two animations named \"" + animation.name + "\"");
        if (animation.frames.empty())
            refuse(name, what + "has no frames");
        if (animation.ticks < 1)
            refuse(name, what + "must have ticks of 1 or more");
        if (std::isnan(animation.stride) || animation.stride < 0 || animation.stride > 1e6f)
            refuse(name, what + "must have a stride of 0 or more");
        animations.push_back(
                { compile_steps(name, def, animation), animation.stride, animation.play });
    }
    return animations;
}

/// A step of an animation with `n` steps, `p` steps from its first, as it plays.
int step_at(long long p, int n, Playback play)
{
    if (n <= 1)
        return 0;
    switch (play) {
    case Playback::once:
        return static_cast<int>(std::min<long long>(p, n - 1));
    case Playback::ping_pong: {
        const long long period = 2LL * (n - 1);
        const long long q = p % period;
        return static_cast<int>(q < n ? q : period - q);
    }
    case Playback::loop:
        break;
    }
    return static_cast<int>(p % n);
}

} // namespace

int Figure::find(std::string_view name) const
{
    for (std::size_t k = 0; k < def.animations.size(); ++k) {
        if (def.animations[k].name == name)
            return static_cast<int>(k);
    }
    return -1;
}

std::shared_ptr<const Figure> World::Impl::figure_of(const CharacterDef &def) const
{
    if (def.figure.empty())
        return nullptr;
    const auto found = figures.find(def.figure);
    if (found == figures.end())
        throw std::invalid_argument("mote::World: no figure \"" + def.figure + "\"");
    // Mirrored about its middle, a frame must share the capsule's (D6, D7).
    if ((found->second->def.width - def.width) % 2 != 0) {
        throw std::invalid_argument("mote::World: figure \"" + def.figure + "\" is "
                                    + std::to_string(found->second->def.width)
                                    + " wide, and a character's figure and capsule must both be "
                                      "odd or both even in width, so it mirrors about its "
                                      "middle");
    }
    return found->second;
}

Animated World::Impl::animated(std::shared_ptr<const Figure> figure, int box_width, int box_height,
                               int x0, int y0) const
{
    Animated a;
    const FigureDef &def = figure->def;
    // Centred along the bottom of the box (D7).
    const int fx = (box_width - def.width) / 2;
    const int fy = box_height - def.height;
    for (const FigureFrame &frame : def.frames) {
        std::vector<Cell> grid(static_cast<std::size_t>(box_width)
                               * static_cast<std::size_t>(box_height));
        for (int j = 0; j < def.height; ++j) {
            for (int i = 0; i < def.width; ++i) {
                const MaterialId m = frame.cells[static_cast<std::size_t>(j * def.width + i)];
                if (m != 0) {
                    grid[static_cast<std::size_t>((j + fy) * box_width + i + fx)] =
                            new_cell(x0 + fx + i, y0 + fy + j, m);
                }
            }
        }
        a.frames.push_back(std::move(grid));
    }
    a.figure = std::move(figure);
    return a;
}

void World::Impl::animate_characters()
{
    animation_events.clear();
    const auto n = static_cast<std::uint32_t>(bodies.size());
    for (std::uint32_t slot = 1; slot < n; ++slot) {
        Body &body = bodies[slot];
        if (body.id == 0 || body.character == nullptr)
            continue;
        Character &c = *body.character;
        // Its facing (D6): the way it steers, else the way it goes, else the way it faced.
        const float vx = b2Body_GetLinearVelocity(body.b2).x;
        if (c.throttle != 0) {
            c.facing = c.throttle > 0 ? 1 : -1;
        } else if (std::fabs(vx) > moving) {
            c.facing = vx > 0 ? 1 : -1;
        }
        if (c.animated)
            animate(slot, c);
        c.last_x = b2Body_GetWorldCenter(body.b2).x;
    }
}

// One piece, so it reads in the order of the design: pick (D5), time (D4), show (D6, D7).
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void World::Impl::animate(std::uint32_t slot, Character &c)
{
    if (!c.animated)
        return;
    Body &body = bodies[slot];
    Animated &a = *c.animated;
    const Figure &figure = *a.figure;
    const b2Vec2 v = b2Body_GetLinearVelocity(body.b2);
    if (c.on_ground)
        a.walked += std::fabs(b2Body_GetWorldCenter(body.b2).x - c.last_x);

    const auto chosen = [&] {
        detail::Chosen k = detail::stand;
        if (body.submerged >= swimming) {
            k = detail::swim;
        } else if (!c.on_ground) {
            k = v.y < 0 ? detail::jump : detail::fall; // up is -y
        } else if (std::fabs(v.x) > moving) {
            k = detail::walk;
        }
        return figure.chosen[k];
    };
    const auto start = [&](int animation) {
        a.animation = animation;
        a.step = 0;
        a.ticks = 0;
        a.backward = false;
    };
    const auto steps = [&] {
        return static_cast<int>(
                figure.animations[static_cast<std::size_t>(a.animation)].steps.size());
    };

    const int wanted = a.played >= 0 ? a.played : chosen();
    bool entered = false;
    if (wanted != a.animation) {
        start(wanted);
        entered = true;
    } else if (a.ticks < 0) {
        a.ticks = 0; // started by World::animate, between ticks
        entered = true;
    }
    const Figure::Animation *animation = &figure.animations[static_cast<std::size_t>(a.animation)];
    if (animation->stride > 0) {
        // By distance (D4): its step is how far it has walked, in strides.
        const auto p = static_cast<long long>(std::floor(a.walked / animation->stride));
        const int step = step_at(p, steps(), animation->play);
        entered = entered || step != a.step;
        a.step = step;
    } else if (!entered) {
        // By ticks (D4).
        ++a.ticks;
        if (a.ticks >= animation->steps[static_cast<std::size_t>(a.step)].ticks) {
            a.ticks = 0;
            entered = true;
            const int n = steps();
            if (animation->play == Playback::once && a.step == n - 1) {
                // Its end (D5): the engine's choice comes back, from its first frame.
                animation_events.push_back(
                        { AnimationEvent::Type::end,
                          BodyId{ body.id },
                          figure.def.animations[static_cast<std::size_t>(a.animation)].name,
                          { } });
                a.played = -1;
                start(chosen());
                animation = &figure.animations[static_cast<std::size_t>(a.animation)];
                if (animation->stride > 0) {
                    const auto p = static_cast<long long>(std::floor(a.walked / animation->stride));
                    a.step = step_at(p, steps(), animation->play);
                }
            } else if (animation->play == Playback::ping_pong && n > 1) {
                if (a.step == n - 1) {
                    a.backward = true;
                } else if (a.step == 0) {
                    a.backward = false;
                }
                a.step += a.backward ? -1 : 1;
            } else {
                a.step = (a.step + 1) % n;
            }
        }
    }
    const Figure::Step &step = animation->steps[static_cast<std::size_t>(a.step)];
    if (entered && !step.event.empty()) {
        animation_events.push_back(
                { AnimationEvent::Type::event, BodyId{ body.id },
                  figure.def.animations[static_cast<std::size_t>(a.animation)].name, step.event });
    }

    show(slot, c);
}

void World::Impl::show(std::uint32_t slot, Character &c)
{
    if (!c.animated)
        return;
    Body &body = bodies[slot];
    Animated &a = *c.animated;
    const Figure::Animation &animation =
            a.figure->animations[static_cast<std::size_t>(a.animation)];
    const Figure::Step &step = animation.steps[static_cast<std::size_t>(a.step)];
    // Its cells: the frame's, mirrored when it faces left (D6).
    if (step.frame == a.shown_frame && c.facing == a.shown_facing)
        return;
    if (body.in_world)
        lift(slot, false);
    const std::vector<Cell> &frame = a.frames[static_cast<std::size_t>(step.frame)];
    std::size_t count = 0;
    for (int j = 0; j < body.height; ++j) {
        for (int i = 0; i < body.width; ++i) {
            const int from = c.facing > 0 ? i : body.width - 1 - i;
            const Cell &cell = frame[static_cast<std::size_t>(j * body.width + from)];
            body.cells[static_cast<std::size_t>(j * body.width + i)] = cell;
            count += cell.material != 0 ? 1 : 0;
        }
    }
    body.count = count;
    a.shown_frame = step.frame;
    a.shown_facing = c.facing;
}

// ---- The API ----

std::shared_ptr<const Figure> World::Impl::compile_figure(std::string_view name,
                                                          FigureDef def) const
{
    if (def.width < 1 || def.height < 1 || def.width > max_figure_size
        || def.height > max_figure_size) {
        refuse(name, "must be from 1 to " + std::to_string(max_figure_size) + " cells each way");
    }
    check_frames(name, def, compiled);
    auto figure = std::make_shared<Figure>();
    figure->animations = compile_animations(name, def);
    figure->def = std::move(def);
    // The engine's choices (D5): each the next it has, in the order it tries them.
    constexpr std::array<std::string_view, 5> order{ "swim", "jump", "fall", "walk", "stand" };
    int next = figure->find("stand");
    if (next < 0)
        refuse(name, "has no \"stand\" animation, which every figure needs");
    for (std::size_t k = order.size(); k-- > 0;) {
        const int found = figure->find(order[k]);
        next = found >= 0 ? found : next;
        figure->chosen[k] = next;
    }
    return figure;
}

void World::define_figure(std::string_view name, FigureDef def)
{
    if (name.empty())
        throw std::invalid_argument("mote::World::define_figure: a figure needs a name");
    d->figures.insert_or_assign(std::string(name), d->compile_figure(name, std::move(def)));
}

const FigureDef *World::figure_def(std::string_view name) const
{
    const auto found = d->figures.find(name);
    return found == d->figures.end() ? nullptr : &found->second->def;
}

std::vector<std::string> World::figure_names() const
{
    std::vector<std::string> names;
    names.reserve(d->figures.size());
    for (const auto &[name, figure] : d->figures)
        names.push_back(name);
    return names;
}

bool World::animate(BodyId id, std::string_view name)
{
    Body *body = d->character_body(id);
    if (body == nullptr || !body->character->animated)
        return false;
    Animated &a = *body->character->animated;
    if (name.empty()) {
        a.played = -1;
        return true;
    }
    const int animation = a.figure->find(name);
    if (animation < 0)
        return false;
    // From its first frame, its event sent at the next tick; even if it is playing already.
    a.played = animation;
    a.animation = animation;
    a.step = 0;
    a.ticks = -1;
    a.backward = false;
    return true;
}

namespace {

/// The name of `figure`'s animation, or empty for none.
std::string_view animation_name(const Figure &figure, int animation)
{
    return animation < 0
            ? std::string_view{ }
            : std::string_view{ figure.def.animations[static_cast<std::size_t>(animation)].name };
}

/// `next` going on with what `was` played, where its figure has it (design 0055, D8), else
/// with what the game played, else standing.
void carry_on(Animated &next, const Animated *was)
{
    if (was != nullptr) {
        next.walked = was->walked;
        next.played = was->played >= 0
                ? next.figure->find(animation_name(*was->figure, was->played))
                : -1;
        const int animation = next.figure->find(animation_name(*was->figure, was->animation));
        if (animation >= 0
            && static_cast<std::size_t>(was->step)
                    < next.figure->animations[static_cast<std::size_t>(animation)].steps.size()) {
            next.animation = animation;
            next.step = was->step;
            next.ticks = was->ticks;
            next.backward = was->backward;
        }
    }
    if (next.animation < 0) {
        next.animation = next.played >= 0 ? next.played : next.figure->chosen[detail::stand];
        next.step = 0;
        next.ticks = 0;
    }
}

} // namespace

bool World::set_figure(BodyId id, std::string_view name)
{
    Body *body = d->character_body(id);
    if (body == nullptr)
        return false;
    Character &c = *body->character;
    const auto slot = static_cast<std::uint32_t>(body - d->bodies.data());
    // Its cells' variants are fixed where it stands now, as a spawn fixes them where it is made.
    const b2Vec2 origin = b2Body_GetPosition(body->b2);
    const auto x0 = static_cast<int>(std::lround(origin.x));
    const auto y0 = static_cast<int>(std::lround(origin.y));
    std::optional<Animated> next;
    if (!name.empty()) {
        const auto found = d->figures.find(name);
        if (found == d->figures.end())
            return false;
        const FigureDef &def = found->second->def;
        // It must fit the box of cells the character was made with (D8).
        if (def.width > body->width || def.height > body->height
            || (body->width - def.width) % 2 != 0) {
            return false;
        }
        next = d->animated(found->second, body->width, body->height, x0, y0);
        carry_on(*next, c.animated ? &*c.animated : nullptr);
    }
    const bool stamped = body->in_world;
    if (stamped)
        d->lift(slot, false);
    if (next) {
        c.animated = std::move(next);
        c.def.figure = std::string(name);
        d->show(slot, c);
    } else if (c.animated) {
        // Its capsule's cells, where the spawn put them (design 0043, D7).
        c.animated.reset();
        c.def.figure.clear();
        body->cells =
                d->capsule_cells(c.def, body->width, body->height, c.offset_x, c.offset_y, x0, y0);
        body->count = static_cast<std::size_t>(
                std::count_if(body->cells.begin(), body->cells.end(),
                              [](const Cell &cell) { return cell.material != 0; }));
    }
    if (stamped)
        d->stamp(slot);
    return true;
}

bool World::face(BodyId id, int dir)
{
    Body *body = d->character_body(id);
    if (body == nullptr || dir == 0)
        return false;
    body->character->facing = dir > 0 ? 1 : -1;
    return true;
}

std::span<const AnimationEvent> World::animation_events() const noexcept
{
    return d->animation_events;
}

} // namespace mote
