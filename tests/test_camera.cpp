// The camera (design 0019, D4 to D8), through the public API: plain arithmetic, no GPU.

#include <mote/camera.h>
#include <mote/world.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>

using Catch::Approx;
using mote::BodyId;
using mote::Camera;
using mote::Ease;
using mote::Shot;
using mote::Target;
using mote::Tint;
using mote::Vec;
using mote::View;
using mote::World;

namespace {

/// 10 × 6 chunks: 640 × 384 cells, as the roguelike's.
World world()
{
    return { mote::standard_materials(), 10, 6, 1 };
}

Target point(float x, float y)
{
    return Target{ BodyId::none, { x, y } };
}

/// Runs the camera for `seconds`, a 60th of a second at a time.
const View &run(Camera &camera, const World &w, float seconds, int pw = 1280, int ph = 768)
{
    const int frames = static_cast<int>(std::lround(seconds * 60));
    for (int i = 0; i < frames; ++i)
        camera.update(1.0f / 60, w, pw, ph);
    return camera.view();
}

} // namespace

TEST_CASE("the camera fits the world by default, at a whole scale, centred", "[camera]")
{
    const World w = world();
    Camera camera;
    const View &view = camera.update(0, w, 2560, 1536);
    CHECK(view.scale == 4);
    CHECK(view.centre.x == 320);
    CHECK(view.centre.y == 192);
    CHECK(view.size.x == 640);
    CHECK(view.size.y == 384);
    // A window that fits 3.1 and 2.6 times: the whole scale is 2, and the world sits in
    // the middle with bars.
    CHECK(camera.update(0, w, 2000, 1000).scale == 2);
    camera.whole = false;
    CHECK(camera.update(0, w, 2000, 1000).scale == Approx(1000.0 / 384));
}

TEST_CASE("the camera zooms by a scale, by fit and by fill, within its limits", "[camera]")
{
    const World w = world();
    Camera camera;
    camera.set_scale(6);
    CHECK(camera.update(0, w, 1280, 768).scale == 6);
    camera.fit(100, 50); // 12.8 and 15.36: at least 100 × 50 cells shows at 12
    CHECK(camera.update(0, w, 1280, 768).scale == 12);
    camera.fill(100, 50); // the smaller of the two fills: 15
    CHECK(camera.update(0, w, 1280, 768).scale == 15);
    camera.max_scale = 10;
    CHECK(camera.update(0, w, 1280, 768).scale == 10);
    camera.max_scale = 64;
    camera.min_scale = 20;
    CHECK(camera.update(0, w, 1280, 768).scale == 20);
}

TEST_CASE("the camera follows a point with an offset, and snaps to it", "[camera]")
{
    const World w = world();
    Camera camera;
    camera.set_scale(8); // 160 × 96 cells in 1280 × 768
    camera.offset = { 0, -10 };
    camera.follow(point(300, 200));
    camera.snap();
    const View &view = camera.update(1.0f / 60, w, 1280, 768);
    CHECK(view.centre.x == 300);
    CHECK(view.centre.y == 190);
}

TEST_CASE("the camera's smoothing is a half-life, the same at any frame rate", "[camera]")
{
    const World w = world();
    for (const int fps : { 30, 60, 150 }) {
        Camera camera;
        camera.set_scale(8);
        camera.smoothing = 0.2f;
        camera.follow(point(200, 200));
        camera.snap();
        camera.update(0, w, 1280, 768);
        camera.follow(point(300, 200));
        // After one half-life it has come half way, at any frame rate.
        const int frames = static_cast<int>(std::lround(0.2 * fps));
        for (int i = 0; i < frames; ++i)
            camera.update(1.0f / static_cast<float>(fps), w, 1280, 768);
        INFO(fps << " frames a second");
        CHECK(camera.view().centre.x == Approx(250).margin(0.01));
    }
}

TEST_CASE("the camera doesn't move while its target is in the dead zone", "[camera]")
{
    const World w = world();
    Camera camera;
    camera.set_scale(8); // 160 cells wide: a dead zone of 0.25 is 40 cells, ±20
    camera.dead_zone = { 0.25f, 0.25f };
    camera.smoothing = 0;
    camera.follow(point(300, 200));
    camera.snap();
    camera.update(0, w, 1280, 768);
    camera.follow(point(315, 205));
    CHECK(camera.update(1.0f / 60, w, 1280, 768).centre.x == 300);
    CHECK(camera.view().centre.y == 200);
    // Past it, the camera moves only as far as keeps the target at its edge.
    camera.follow(point(330, 200));
    CHECK(camera.update(1.0f / 60, w, 1280, 768).centre.x == 310);
}

TEST_CASE("the camera leads a moving body, and stays within the world", "[camera]")
{
    World w = world();
    w.fill_rect(0, 300, w.width() - 1, w.height() - 1, w.materials().id("stone"));
    const BodyId box = w.spawn_box(300, 295, 4, 4, w.materials().id("wood"));
    Camera camera;
    camera.set_scale(8);
    camera.smoothing = 0;
    camera.lead = 0.5f;
    camera.follow(Target{ box, { } });
    camera.snap();
    w.push_body(box, 400, 0); // an impulse, to the right
    for (int i = 0; i < 6; ++i)
        w.step();
    const auto body = w.body(box);
    REQUIRE(body);
    REQUIRE(body->vx > 5);
    run(camera, w, 1.0f);
    CHECK(camera.view().centre.x > body->x);
    // Near the corner, the view stops at the world's edges.
    camera.lead = 0;
    camera.follow(point(5, 380));
    camera.snap();
    const View &view = camera.update(0, w, 1280, 768);
    CHECK(view.centre.x == 80);
    CHECK(view.centre.y == 384 - 48);
    // A view bigger than the world is centred on it.
    camera.set_scale(1);
    CHECK(camera.update(0, w, 1280, 768).centre.x == 320);
}

TEST_CASE("scripted shots pan, hold and zoom in order, then the camera stays", "[camera]")
{
    const World w = world();
    Camera camera;
    camera.set_scale(8);
    camera.follow(point(200, 200));
    camera.snap();
    camera.update(0, w, 1280, 768);
    camera.add(Shot{ point(400, 200), std::nullopt, 1.0f, Ease::in_out });
    camera.add(Shot{ std::nullopt, std::nullopt, 0.5f, Ease::linear }); // a hold
    camera.add(Shot{ std::nullopt, 4.0f, 0.5f, Ease::linear });
    CHECK(camera.busy());
    run(camera, w, 0.5f);
    CHECK(camera.view().centre.x == Approx(300).margin(1)); // half way, by the ease
    run(camera, w, 0.75f);
    CHECK(camera.view().centre.x == Approx(400));
    CHECK(camera.view().scale == 8); // holding
    run(camera, w, 0.75f);
    CHECK_FALSE(camera.busy());
    CHECK(camera.view().scale == 4);
    // Following stays paused after the shots, until follow() again.
    run(camera, w, 1.0f);
    CHECK(camera.view().centre.x == Approx(400));
    CHECK(camera.following()); // still set, but paused
    camera.follow(point(200, 200));
    run(camera, w, 2.0f);
    CHECK(camera.view().centre.x == Approx(200).margin(0.5));
    CHECK(camera.view().scale == 4);
}

TEST_CASE("a shot's zoom stays above 0 and within the camera's scales", "[camera]")
{
    const World w = world();
    Camera camera;
    camera.set_scale(8);
    camera.update(0, w, 1280, 768);
    // Every frame, the one it ends on too.
    const auto least = [&](float seconds) {
        float scale = camera.view().scale;
        for (int i = 0; i < static_cast<int>(seconds * 60); ++i)
            scale = std::fmin(scale, run(camera, w, 1.0f / 60).scale);
        return scale;
    };
    camera.add(Shot{ std::nullopt, 0.0f, 0.5f, Ease::linear });
    CHECK(least(1.0f) == 1); // as set_scale(0)
    camera.add(Shot{ std::nullopt, 1000.0f, 0.5f, Ease::linear });
    run(camera, w, 1.0f);
    CHECK(camera.view().scale == camera.max_scale);
}

TEST_CASE("shake is trauma squared, bounded, and decays", "[camera]")
{
    const World w = world();
    Camera camera;
    camera.set_scale(8);
    camera.follow(point(300, 200));
    camera.snap();
    CHECK(camera.update(0.1f, w, 1280, 768).shake.x == 0);
    camera.shaking.distance = 3;
    camera.shaking.angle = 5;
    camera.shaking.decay = 0.5f;
    camera.shake(0.6f);
    camera.shake(0.6f);
    CHECK(camera.trauma() == 1);
    float largest = 0;
    for (int i = 0; i < 60; ++i) {
        const View &view = camera.update(1.0f / 60, w, 1280, 768);
        largest = std::fmax(largest, std::fabs(view.shake.x));
        CHECK(std::fabs(view.shake.x) <= 3);
        CHECK(std::fabs(view.angle) <= 5 * 3.14159f / 180);
    }
    CHECK(largest > 0.5f);
    CHECK(camera.trauma() == Approx(0.5).margin(0.01));
    run(camera, w, 1.5f);
    CHECK(camera.trauma() == 0);
    CHECK(camera.view().shake.x == 0);
    CHECK(camera.view().centre.x == 300); // shake never moved the camera itself
}

TEST_CASE("a fade moves to its alpha and holds; a flash fades out", "[camera]")
{
    const World w = world();
    Camera camera;
    camera.fade(Tint{ 0, 0, 0, 1 }, 1, 0.5f);
    run(camera, w, 0.25f);
    CHECK(camera.view().overlay.a == Approx(0.5).margin(0.02));
    run(camera, w, 1.0f);
    CHECK(camera.view().overlay.a == 1);
    camera.fade(Tint{ 0, 0, 0, 1 }, 0, 0.5f);
    run(camera, w, 1.0f);
    CHECK(camera.view().overlay.a == 0);
    camera.flash(Tint{ 1, 1, 1, 1 }, 0.5f);
    CHECK(camera.update(0, w, 1280, 768).overlay.a == 1);
    CHECK(camera.view().overlay.r == 1);
    run(camera, w, 0.6f);
    CHECK(camera.view().overlay.a == 0);
}

TEST_CASE("a look eases to the one given, and a look of no seconds is at once", "[camera]")
{
    // Design 0026, D9.
    const World w = world();
    Camera camera;
    CHECK(camera.view().look.exposure == 1);
    mote::Look look;
    look.exposure = 3;
    look.vignette.strength = 1;
    look.memory.tint = { 0, 0, 1 };
    camera.look(look, 1);
    run(camera, w, 0.5f);
    CHECK(camera.view().look.exposure == Approx(2).margin(0.05));
    CHECK(camera.view().look.vignette.strength == Approx(0.5).margin(0.03));
    CHECK(camera.look_to().exposure == 3);
    run(camera, w, 1.0f);
    CHECK(camera.view().look.exposure == 3);
    CHECK(camera.view().look.memory.tint.r == 0);
    look.exposure = 0.5f;
    camera.look(look, 0);
    CHECK(camera.look().exposure == 0.5f);
}

TEST_CASE("a view maps pixels to cells and back, through its shake and turn", "[camera]")
{
    View view;
    view.centre = { 100, 50 };
    view.scale = 4;
    view.shake = { 1.5f, -0.5f };
    view.angle = 0.3f;
    for (const Vec p : { Vec{ 0, 0 }, Vec{ 640, 360 }, Vec{ 1279, 767 }, Vec{ 17, 701 } }) {
        const Vec cell = view.cell_at(p.x, p.y, 1280, 768);
        const Vec back = view.pixel_at(cell.x, cell.y, 1280, 768);
        CHECK(back.x == Approx(p.x).margin(1e-3));
        CHECK(back.y == Approx(p.y).margin(1e-3));
    }
    // The window's middle is the centre, moved by the shake.
    const Vec middle = view.cell_at(640, 384, 1280, 768);
    CHECK(middle.x == Approx(101.5));
    CHECK(middle.y == Approx(49.5));
}
