// Characters (design 0008): pixel bodies that don't turn, moved by Box2D's dynamic mover.
//
// The mover follows Box2D 3.2's samples/dynamic_mover.cpp, turned for y downwards: a mover
// joint to a static anchor drives the horizontal velocity, and a pogo joint, made afresh
// each tick from rays cast down, holds the capsule over the ground at the length of its
// legs. The sample casts one ray, from the capsule's middle; this casts a second, near
// the side it walks toward, a leading foot, and holds to the higher walkable ground of
// the two: over a notch narrower than the capsule, the middle ray alone went down into
// it, and the pogo pulled the capsule down onto its rims, wedged.

#include "world/world_impl.h"

#include <algorithm>
#include <memory>
#include <cmath>
#include <stdexcept>
#include <string>

namespace mote {

using detail::Body;
using detail::Cell;
using detail::Character;

namespace {

// The sample's parameters, in cells and seconds where they have units.
constexpr float min_speed = 1.0f; ///< Slower than this on the ground, it stops.
constexpr float stop_speed = 30.0f; ///< Below this, friction slows it by a fixed amount.
constexpr float accelerate = 20.0f; ///< A second, as a multiple of max_speed.
constexpr float friction = 8.0f; ///< A second.
/// The mover joint's force, as a multiple of the character's weight.
constexpr float ground_force = 5.0f;
constexpr float pogo_hertz = 5.0f;
constexpr float pogo_damping = 0.8f;
/// How hard the pogo may push or pull, as a multiple of the character's weight.
constexpr float pogo_force = 100.0f;
/// Ground steeper than this, as the up component of its normal, isn't walkable (45°).
constexpr float min_ground_normal = 0.7f;
/// Half or more of its cells beside liquid, a jump is a swim stroke (D4).
constexpr float swimming = 0.5f;
/// A stroke's speed up, as a fraction of the jump's, in water; less in denser liquid.
constexpr float stroke = 0.6f;
constexpr int stroke_ticks = 15;

b2Vec2 vec(float x, float y)
{
    return b2Vec2{ x, y };
}

/// The capsule's ends, in the body's own cells: the top one first.
struct Capsule
{
    b2Vec2 top;
    b2Vec2 bottom;
    float radius;
};

/// Its capsule, where its capsule's box of cells sits at (ox, oy) in its body's grid.
Capsule capsule_of(const CharacterDef &def, int ox = 0, int oy = 0)
{
    const float r = 0.5f * static_cast<float>(def.width);
    const float cx = r + static_cast<float>(ox);
    const float top = r + static_cast<float>(oy);
    const float bottom = static_cast<float>(def.height - def.step + oy) - r;
    return { vec(cx, top), vec(cx, bottom), r };
}

/// A ray cast down from the capsule: the nearest hit that isn't the character itself.
struct RayHit
{
    bool hit = false;
    b2Vec2 point = { };
    b2Vec2 normal = { };
    b2BodyId body = b2_nullBodyId;
    float fraction = 1.0f;
    b2Vec2 origin = { }; ///< Where on the character it was cast from, in its own cells.
};

struct Cast
{
    b2BodyId self = b2_nullBodyId;
    RayHit hit;
};

float cast_callback(b2ShapeId shape, b2Vec2 point, b2Vec2 normal, float fraction, void *context)
{
    auto *cast = static_cast<Cast *>(context);
    const b2BodyId body = b2Shape_GetBody(shape);
    if (B2_ID_EQUALS(body, cast->self))
        return -1.0f; // its own capsule, which the ray starts in
    cast->hit.hit = true;
    cast->hit.point = point;
    cast->hit.normal = normal;
    cast->hit.body = body;
    cast->hit.fraction = fraction;
    return fraction;
}

} // namespace

std::vector<Cell> World::Impl::capsule_cells(const CharacterDef &def, int box_width, int box_height,
                                             int ox, int oy, int x0, int y0) const
{
    const Capsule capsule = capsule_of(def);
    std::vector<Cell> local(static_cast<std::size_t>(box_width * box_height));
    for (int j = 0; j < def.height; ++j) {
        for (int i = 0; i < def.width; ++i) {
            const float px = static_cast<float>(i) + 0.5f;
            const float py = static_cast<float>(j) + 0.5f;
            bool in = false;
            if (j < def.height - def.step) {
                const float sy = std::clamp(py, capsule.top.y, capsule.bottom.y);
                const float dx = px - capsule.top.x;
                const float dy = py - sy;
                in = dx * dx + dy * dy <= capsule.radius * capsule.radius;
            } else {
                in = def.width < 4 || (i > 0 && i < def.width - 1);
            }
            if (in) {
                local[static_cast<std::size_t>((j + oy) * box_width + i + ox)] =
                        new_cell(x0 + ox + i, y0 + oy + j, def.material);
            }
        }
    }
    return local;
}

void World::Impl::check_character(const CharacterDef &def) const
{
    if (def.material == 0 || def.material >= compiled.count())
        throw std::out_of_range("mote::World: no material " + std::to_string(def.material));
    if (compiled.def(def.material).state != State::solid) {
        throw std::invalid_argument("mote::World: a character's cells must be solid, and "
                                    + compiled.def(def.material).name + " isn't");
    }
    if (def.width < 2 || def.step < 0 || def.height - def.step < def.width || def.height > 256) {
        throw std::invalid_argument("mote::World: a character's capsule must be at least 2 "
                                    "cells wide, and fit above its legs: height - step >= "
                                    "width, height at most 256");
    }
    // Written so that NaN fails too.
    const auto within = [](float v, float lo, float hi) { return v >= lo && v <= hi; };
    constexpr float any = 1e6f;
    if (!within(def.max_speed, 0, any) || !within(def.jump_speed, 0, any)
        || !within(def.air_steer, 0, 1) || !within(def.levitate_speed, 0, any)) {
        throw std::invalid_argument("mote::World: a character's speeds must be 0 or more, and "
                                    "its air_steer from 0 to 1");
    }
}

BodyId World::Impl::spawn_character(int x, int y, const CharacterDef &def)
{
    check_character(def);

    // Its figure's frames, in a box as big as the frames and the capsule, both centred along
    // its bottom (design 0043, D7).
    const std::shared_ptr<const detail::Figure> figure = figure_of(def);
    const int box_width = figure != nullptr ? std::max(def.width, figure->def.width) : def.width;
    const int box_height =
            figure != nullptr ? std::max(def.height, figure->def.height) : def.height;
    const int ox = (box_width - def.width) / 2;
    const int oy = box_height - def.height;

    // Its cells: the capsule's, then legs a cell in from each side. They give it its mass
    // and its shape, as without a figure; the figure's frames take their place after.
    int x0 = x - def.width / 2 - ox;
    int y0 = y - box_height;
    std::vector<Cell> local = capsule_cells(def, box_width, box_height, ox, oy, x0, y0);

    // Where it fits, clear of terrain (design 0056); its cells again there, for their
    // variants.
    std::vector<std::uint8_t> occupied(local.size());
    for (std::size_t k = 0; k < local.size(); ++k)
        occupied[k] = local[k].material != 0 ? 1 : 0;
    const auto offset = clear_of_terrain(occupied, box_width, x0, y0);
    if (!offset)
        return BodyId::none;
    if (offset->first != 0 || offset->second != 0) {
        x0 += offset->first;
        y0 += offset->second;
        local = capsule_cells(def, box_width, box_height, ox, oy, x0, y0);
    }

    const std::uint32_t id = next_id++;
    const std::uint32_t slot = create_body(
            id, box_width, box_height, std::move(local),
            b2WorldTransform{ vec(static_cast<float>(x0), static_cast<float>(y0)), b2Rot_identity },
            vec(0, 0), 0.0f);
    make_character(slot, def, ox, oy);
    Character &character = *bodies[slot].character;
    character.last_x = b2Body_GetWorldCenter(bodies[slot].b2).x;
    if (figure != nullptr) {
        character.animated = animated(figure, box_width, box_height, x0, y0);
        animate(slot, character); // its first frame, from the start
    }
    stamp(slot);
    return BodyId{ id };
}

void World::Impl::make_character(std::uint32_t slot, const CharacterDef &def, int offset_x,
                                 int offset_y)
{
    Body &body = bodies[slot];
    const Capsule capsule = capsule_of(def, offset_x, offset_y);

    // The capsule in place of the cells' outline, without friction: the joints move it.
    // Its mass stays its cells' (design 0005, D4): locking its rotation recomputes the
    // mass from the shapes, so it is set again after.
    const b2MassData mass = b2Body_GetMassData(body.b2);
    std::vector<b2ShapeId> shapes(static_cast<std::size_t>(b2Body_GetShapeCount(body.b2)));
    const int n = b2Body_GetShapes(body.b2, shapes.data(), static_cast<int>(shapes.size()));
    float density = 1.0f;
    for (int k = 0; k < n; ++k) {
        density = b2Shape_GetDensity(shapes[static_cast<std::size_t>(k)]);
        b2DestroyShape(shapes[static_cast<std::size_t>(k)], false);
    }
    b2ShapeDef shape = b2DefaultShapeDef();
    shape.density = density;
    shape.updateBodyMass = false;
    shape.material.friction = 0.0f;
    // A capsule as long as it is wide is a circle. Box2D 3.2 refuses a capsule shorter
    // than its linear slop, returning a null shape (b2CreateCapsuleShape), which would
    // leave the character with nothing to collide with: it walked through walls.
    b2ShapeId made = b2_nullShapeId;
    if (b2DistanceSquared(capsule.top, capsule.bottom) > 0.0f) {
        const b2Capsule c{ capsule.top, capsule.bottom, capsule.radius };
        made = b2CreateCapsuleShape(body.b2, &shape, &c);
    } else {
        const b2Circle c{ capsule.top, capsule.radius };
        made = b2CreateCircleShape(body.b2, &shape, &c);
    }
    if (B2_IS_NULL(made))
        throw std::logic_error("mote::World: Box2D refused a character's shape");
    body.shapes = 1;
    body.category = category::character;
    b2MotionLocks locks{ };
    locks.angularZ = true;
    b2Body_SetMotionLocks(body.b2, locks);
    b2Body_EnableSleeping(body.b2, false);
    b2Body_SetMassData(body.b2, mass);

    if (B2_IS_NULL(anchor)) {
        const b2BodyDef still = b2DefaultBodyDef();
        anchor = b2CreateBody(physics, &still);
    }
    body.character = std::make_unique<Character>();
    Character &character = *body.character;
    character.def = def;
    character.offset_x = offset_x;
    character.offset_y = offset_y;
    character.mass = mass;
    character.capsule_cells = body.count;
    b2MoverJointDef mover = b2DefaultMoverJointDef();
    mover.maxVelocityForce = vec(0, 0);
    mover.base.bodyIdA = anchor;
    mover.base.bodyIdB = body.b2;
    mover.base.collideConnected = true;
    character.mover = b2CreateMoverJoint(physics, &mover);
}

void World::Impl::steer_characters()
{
    for (Body &body : bodies) {
        if (body.id != 0 && body.character != nullptr)
            steer(body, *body.character);
    }
}

/// A jump from the ground, as the sample's Jump(), or a stroke in liquid (D4).
void World::Impl::jump(Body &body, Character &c)
{
    const float mass = b2Body_GetMass(body.b2);
    const float vy = b2Body_GetLinearVelocity(body.b2).y;
    float dv = 0;
    if (body.submerged >= swimming) {
        if (c.stroke_cooldown > 0)
            return;
        const float speed = stroke * c.def.jump_speed / std::fmax(1.0f, body.liquid_density);
        // Up is -y: the kick brings its speed up to `speed`, no more.
        dv = std::fmax(0.0f, speed + vy);
        c.stroke_cooldown = stroke_ticks;
    } else {
        if (!c.on_ground || !c.walkable)
            return;
        // Remove the pogo's speed, but keep the ground's (a body it stands on).
        float ground_vy = 0;
        if (B2_IS_NON_NULL(c.pogo) && b2Joint_IsValid(c.pogo)) {
            const b2BodyId ground = b2Joint_GetBodyA(c.pogo);
            ground_vy = b2Body_GetLinearVelocity(ground).y;
        }
        dv = std::fmax(0.0f, c.def.jump_speed + vy) - ground_vy;
    }
    b2Body_ApplyLinearImpulseToCenter(body.b2, vec(0, -mass * dv), true);
    // Either way, the pogo lets go of the ground until it comes down again.
    c.on_ground = false;
    c.walkable = false;
    c.jumping = true;
    c.jump_ticks = 0;
}

/// A dive: a stroke down in liquid, as a stroke up is one up, sharing its cooldown
/// (design 0014, D1). Nothing out of liquid.
void World::Impl::dive(Body &body, Character &c)
{
    if (body.submerged < swimming || c.stroke_cooldown > 0)
        return;
    const float mass = b2Body_GetMass(body.b2);
    const float vy = b2Body_GetLinearVelocity(body.b2).y;
    const float speed = stroke * c.def.jump_speed / std::fmax(1.0f, body.liquid_density);
    // Down is +y: the kick brings its speed down to `speed`, no more.
    const float dv = std::fmax(0.0f, speed - vy);
    b2Body_ApplyLinearImpulseToCenter(body.b2, vec(0, mass * dv), true);
    c.stroke_cooldown = stroke_ticks;
}

namespace {

bool walkable(const RayHit &hit)
{
    return -hit.normal.y >= min_ground_normal; // up is -y
}

/// The ground under the character: rays down from its capsule's lowest circle, at its
/// middle and, walking, half a cell in from the side it walks toward; of what they hit,
/// the nearest walkable ground, or else the nearest of anything. `reach` is how far below
/// the circle's centre. Only the leading side counts, so that a character standing still,
/// or walking off a ledge, is held by the ground under its middle, as before: a trailing
/// foot on the ledge would hold it over the drop. And the side ray counts only ground at
/// least a radius down, no higher than a step over the feet: nearer, it is ground the
/// legs couldn't step onto, such as the top of a wall the capsule is against.
RayHit probe(b2WorldId physics, b2BodyId self, const Capsule &capsule, float reach, float throttle)
{
    const float side = std::fmax(0.0f, capsule.radius - 0.5f);
    const float lead = throttle > 0 ? side : -side;
    RayHit best;
    for (const float dx : { 0.0f, lead }) {
        if (dx != 0.0f && throttle == 0.0f)
            break; // standing still: the middle ray only
        const b2Vec2 from = vec(capsule.bottom.x + dx, capsule.bottom.y);
        Cast cast{ self, { } };
        b2World_CastRay(physics, b2Body_GetWorldPoint(self, from), vec(0, reach),
                        b2DefaultQueryFilter(), cast_callback, &cast);
        if (!cast.hit.hit || (dx != 0.0f && cast.hit.fraction * reach < capsule.radius))
            continue;
        cast.hit.origin = from;
        const bool better = !best.hit || (walkable(cast.hit) && !walkable(best))
                || (walkable(cast.hit) == walkable(best) && cast.hit.fraction < best.fraction);
        if (better)
            best = cast.hit;
    }
    return best;
}

} // namespace

// One piece, so it reads in the order of Box2D's sample, DynamicMover::Update.
// NOLINTNEXTLINE(readability-function-cognitive-complexity)
void World::Impl::steer(Body &body, Character &c)
{
    if (c.stroke_cooldown > 0)
        --c.stroke_cooldown;
    if (c.dive_wanted) {
        dive(body, c);
        c.dive_wanted = false;
    }
    if (c.jump_wanted) {
        jump(body, c);
        c.jump_wanted = false;
    }

    // Reach further while on the ground, so the spring finds the ground down a step.
    const Capsule capsule = capsule_of(c.def, c.offset_x, c.offset_y);
    const float rest = capsule.radius + static_cast<float>(c.def.step);
    const float reach = c.on_ground ? rest + static_cast<float>(c.def.step) : rest;
    const RayHit hit = probe(physics, body.b2, capsule, reach, c.throttle);

    // Levitating (design 0053, D2): held, and not while swimming, where a jump is a stroke.
    const bool swims = body.submerged >= swimming;
    c.rising = c.rise_wanted && c.def.levitate_speed > 0 && !swims;
    if (c.rising)
        c.jumping = false;
    if (c.jumping) {
        // Time to leave the ground; then the jump ends as it comes down to it.
        ++c.jump_ticks;
        const b2Vec2 v = b2Body_GetLinearVelocity(body.b2);
        if (c.jump_ticks > 2 && hit.hit && b2Dot(v, hit.normal) <= 0.0f)
            c.jumping = false;
    }
    if (hit.hit) {
        c.on_ground = !c.jumping && !c.rising;
        c.walkable = walkable(hit);
    } else {
        c.on_ground = false;
        c.walkable = false;
    }

    const float mass = b2Body_GetMass(body.b2);
    const float weight = mass * detail::gravity;
    b2Vec2 velocity = b2Body_GetLinearVelocity(body.b2);
    const float dt = detail::tick_seconds;

    // Friction, on the ground.
    if (c.on_ground) {
        const float speed = b2Length(velocity);
        if (speed < min_speed) {
            velocity.x = 0;
        } else {
            const float control = std::fmax(speed, stop_speed);
            const float slower = std::fmax(0.0f, speed - control * friction * dt);
            velocity.x *= slower / speed;
        }
    }

    // The mover's force: none on ground too steep to walk, a fraction in the air.
    float force = c.def.air_steer * ground_force * weight;
    if (c.on_ground)
        force = c.walkable ? ground_force * weight : 0.0f;
    // Rising, the mover lifts it toward its speed up, as hard as it walks on the ground;
    // otherwise gravity has the vertical to itself.
    const float lift = c.rising ? ground_force * weight : 0.0f;
    b2MoverJoint_SetMaxVelocityForce(c.mover, vec(force, lift));
    if (c.rising)
        velocity.y = -c.def.levitate_speed;

    // Accelerate toward the throttle's speed.
    const float wanted = c.def.max_speed * c.throttle;
    const float direction = wanted < 0 ? -1.0f : 1.0f;
    const float add = std::fabs(wanted) - velocity.x * direction;
    if (add > 0 && wanted != 0) {
        const float steer = c.walkable ? 1.0f : c.def.air_steer;
        const float gain = std::fmin(add, steer * accelerate * c.def.max_speed * dt);
        velocity.x += gain * direction;
    }

    // The pogo, made afresh: it may stand on another body this tick.
    if (B2_IS_NON_NULL(c.pogo)) {
        if (b2Joint_IsValid(c.pogo)) {
            c.pogo_impulse = b2PogoJoint_GetImpulse(c.pogo);
            c.pogo_velocity = b2PogoJoint_GetCurrentSpeed(c.pogo);
            b2DestroyJoint(c.pogo);
        }
        c.pogo = b2_nullJointId;
    }
    if (hit.hit) {
        b2PogoJointDef pogo = b2DefaultPogoJointDef();
        pogo.base.localFrameA.p = b2Body_GetLocalPoint(hit.body, hit.point);
        pogo.base.localFrameB.p = hit.origin;
        // The pogo measures its length along its frame's y, as if y grew upwards: turned
        // half round, that is up in Mote's world.
        pogo.base.localFrameB.q = b2Rot{ -1.0f, 0.0f };
        pogo.base.bodyIdA = hit.body;
        pogo.base.bodyIdB = body.b2;
        pogo.base.collideConnected = true;
        pogo.normal = hit.normal;
        pogo.restLength = rest;
        pogo.hertz = pogo_hertz;
        pogo.dampingRatio = pogo_damping;
        pogo.maxCompressionForce = pogo_force * weight;
        // Jumping or rising, it mustn't pull the character back down; nor swimming, where
        // a character lighter than the liquid floats up off the bottom (design 0014, D1).
        pogo.maxTensionForce = c.jumping || c.rising || swims ? 0.0f : pogo_force * weight;
        pogo.impulse = c.pogo_impulse;
        pogo.velocity = c.pogo_velocity;
        c.pogo = b2CreatePogoJoint(physics, &pogo);
    } else {
        c.pogo_impulse = 0;
        c.pogo_velocity = 0;
    }

    b2MoverJoint_SetLinearVelocity(c.mover, velocity);
}

Body *World::Impl::character_body(BodyId id)
{
    const auto it = slot_of_id.find(static_cast<std::uint32_t>(id));
    if (it == slot_of_id.end())
        return nullptr;
    Body &body = bodies[it->second];
    return body.character != nullptr ? &body : nullptr;
}

namespace {

CharacterState state_of(const Body &body)
{
    const b2Vec2 centre = b2Body_GetWorldCenter(body.b2);
    const b2Vec2 v = b2Body_GetLinearVelocity(body.b2);
    CharacterState state;
    state.x = centre.x;
    state.y = centre.y;
    state.vx = v.x;
    state.vy = v.y;
    state.throttle = body.character->throttle;
    state.on_ground = body.character->on_ground && body.character->walkable;
    state.rising = body.character->rising;
    state.submerged = body.submerged;
    // A character doesn't turn: its grid's corner is where Box2D puts its origin.
    const b2WorldTransform where = b2Body_GetTransform(body.b2);
    state.left = static_cast<float>(where.p.x) + static_cast<float>(body.character->offset_x);
    state.top = static_cast<float>(where.p.y) + static_cast<float>(body.character->offset_y);
    state.width = body.character->def.width;
    state.height = body.character->def.height;
    // As spawn_character places it: its capsule's left edge is x - width / 2, and its
    // feet at the bottom of the capsule's box.
    state.feet_x = static_cast<int>(std::lround(state.left)) + state.width / 2;
    state.feet_y = static_cast<int>(std::lround(state.top)) + state.height;
    state.touching = body.character->touching;
    state.facing = body.character->facing;
    if (body.character->animated)
        state.figure = body.character->def.figure;
    if (const auto &animated = body.character->animated; animated && animated->animation >= 0) {
        const detail::Figure &figure = *animated->figure;
        state.animation = figure.def.animations[static_cast<std::size_t>(animated->animation)].name;
        const detail::Figure::Animation &a =
                figure.animations[static_cast<std::size_t>(animated->animation)];
        const int frame = a.steps[static_cast<std::size_t>(animated->step)].frame;
        state.frame = figure.def.frames[static_cast<std::size_t>(frame)].name;
    }
    return state;
}

} // namespace

BodyId World::spawn_character(int x, int y, const CharacterDef &def)
{
    return d->spawn_character(x, y, def);
}

bool World::steer(BodyId id, float throttle, bool jump, bool dive, bool rise)
{
    Body *body = d->character_body(id);
    if (body == nullptr)
        return false;
    body->character->throttle = std::isfinite(throttle) ? std::clamp(throttle, -1.0f, 1.0f) : 0;
    body->character->jump_wanted = body->character->jump_wanted || jump;
    body->character->dive_wanted = body->character->dive_wanted || dive;
    body->character->rise_wanted = rise;
    return true;
}

std::optional<CharacterState> World::character(BodyId id) const
{
    const Body *body = d->character_body(id);
    if (body == nullptr)
        return std::nullopt;
    return state_of(*body);
}

void World::for_each_character(const std::function<void(BodyId, const CharacterState &)> &f) const
{
    for (const Body &body : d->bodies) {
        if (body.id != 0 && body.character != nullptr)
            f(BodyId{ body.id }, state_of(body));
    }
}

} // namespace mote
