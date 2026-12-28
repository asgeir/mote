# 0019: The GPU renderer and the camera

| | |
|---|---|
| **Status** | Implemented |
| **Created** | 2026-12-28 |
| **Updated** | 2026-12-28 |
| **Implemented in** | "Implement design 0019: the GPU renderer and the camera" (2026-12-28) |
| **Updates** | [0002](0002-layout-build-and-dependencies.md) (OpenGL 3.3 and glad), [0003](0003-the-pixel-grid.md) (D8, drawing the world), [0007](0007-input-from-sonde.md) (the surfaces) |
| **Updated by** | [0020](0020-light-sight-and-memory.md) (the light image in the composite), [0026](0026-post-processing.md) (D3: the composite draws into an image of its own, and passes follow) |
| **Related** | The [roadmap](../roadmap.md#next)'s requirements for the production renderer |

## Summary

The first of the production renderer's five design documents. The roadmap lists them and
the requirements settled in discussion. This one lays the ground the other four build on:

- The renderer moves from OpenGL 3.3 to **SDL3's GPU API**: Metal on macOS, Vulkan on
  Linux, Direct3D 12 on Windows (D1, D2). Shaders are written in GLSL and compiled to
  SPIR-V and MSL when building (D1).
- The world is drawn in two steps: an **image of the visible cells, at one pixel a cell**,
  then a **composite** that scales it to the window at any scale, offset by fractions of a
  cell, and shaken, faded or flashed. ImGui draws over it (D3).
- A **camera** decides what is visible: zoom by scale or by a reference size, following a
  target with an offset, a dead zone, smoothing, a lead and limits, scripted pans and
  zooms, shake, sway, fades and flashes (D4 to D8). It is driven from Lua, and shown and
  set through Sonde (D9).
- Sonde's `window_screenshot` works at last, for the window and for the world (D9). The
  renderer is tested on a GPU device with no window, in CI too (D10).

The colours stay as they are: each cell's colour comes from the CPU, as design 0003 chose.
Moving the colouring into shaders belongs to the third document, how materials look.

## Motivation

Today the world is one texture as big as the world, a colour per cell, drawn at the
largest whole scale that fits the window. That was right for a sandbox. The game now
needs more, and the discussion of 2026-12-28 settled what:

- Light is part of the game, and darkness is what hides the unknown. The light, the
  memory of what was seen, materials that glow, and glow over crisp cells all need
  passes on the GPU that one texture on a quad can't give.
- Levels larger than the window need a camera, and the game wants a cinematic one:
  following with a lead, pans to introduce a boss, shake for terror, sway for
  drunkenness.
- OpenGL on macOS has been deprecated since 10.14 and stops at 4.1, with no compute
  shaders. The renderer is being rewritten, so this is the cheapest moment to leave it.
- Nobody can check the renderer's output except by looking at the screen. Sonde 1.28
  can take a game's screenshots once the renderer gives it its frames (the rough edge
  "Sonde: a game can't be screenshotted", 2026-12-27). Every later document changes how
  things look, so this comes first.

### Goals

- Draw what the game draws today, through SDL3's GPU API, on macOS and Linux, with ImGui
  over it.
- A camera with the requirements above, the same from C++ and Lua, testable without a
  window.
- Sonde screenshots of the window and of the world.
- Renderer tests that run in CI.

### Non-goals

- Light, sight and memory; how materials look; visual particles; post-processing. They
  are the next four documents. This one leaves room for them (D3) and nothing more.
- Larger levels in the roguelike. The camera makes them possible; how big a floor should
  be is the game's question, for when light makes exploring matter.
- Windows. D2 keeps it open, but nothing here is tested on it.
- Drawing bodies or cells between ticks. Cells can't be in between, and the world still
  steps at 60 ticks a second (design 0003, D7). The camera moves smoothly at any frame
  rate (D4).

## Prior art

- **SDL3's GPU API** ([wiki: CategoryGPU](https://wiki.libsdl.org/SDL3/CategoryGPU)):
  *used.* A device, a window claimed for it, then each frame a command buffer, the
  swapchain texture, render and copy passes, and a submit. Uploads go through mapped
  transfer buffers and a copy pass. Readback is `SDL_DownloadFromGPUTexture` and a fence,
  efficient only if a few frames' latency is fine, which it is for a screenshot.
  Backends: Vulkan, Metal, Direct3D 12. Each wants its own shader format. Its texture
  coordinates have (0, 0) at the top left, as the world's rows do. A device needs no
  window, which makes D10 possible.
- **Dear ImGui's SDL GPU backend**
  ([`imgui_impl_sdlgpu3.h`](https://github.com/ocornut/imgui/blob/master/backends/imgui_impl_sdlgpu3.h),
  [example](https://github.com/ocornut/imgui/tree/master/examples/example_sdl3_sdlgpu3)):
  *used.* `PrepareDrawData` before the render pass uploads ImGui's buffers, and
  `RenderDrawData` draws in it. A texture's id is an `SDL_GPUTexture *`, since
  2025-08-08. vcpkg's `imgui` port at our baseline (1.93.1) builds it with the
  `sdlgpu3-binding` feature.
- **SDL_shadercross** ([README](https://github.com/libsdl-org/SDL_shadercross)):
  *not suitable now.* It takes HLSL or SPIR-V and gives SPIR-V, MSL, DXIL and others,
  under the zlib licence. But HLSL needs DXC, and vcpkg's `directx-dxc` port supports
  only Windows and x64 Linux; on macOS, vcpkg builds shadercross without DXC. Our
  developers' Macs could then not compile HLSL. vcpkg's port builds the library only,
  not its command line. Worth another look for DXIL, when Windows matters (D1).
- **glslang** and **SPIRV-Cross** ([glslang](https://github.com/KhronosGroup/glslang),
  [SPIRV-Cross](https://github.com/KhronosGroup/SPIRV-Cross)): *used.* Khronos's GLSL
  compiler and SPIR-V translator, in vcpkg at our baseline (glslang 16.7.0 with its
  `tools` feature, SPIRV-Cross 1.4.363.0), on every platform we build on. Shadercross
  uses SPIRV-Cross itself for MSL (D1).
- **Godot's Camera2D**
  ([class reference](https://docs.godotengine.org/en/stable/classes/class_camera2d.html)):
  *used,* for the follow's parameters. Drag margins (a dead zone, as fractions of the
  view, per side), position smoothing (a speed), limits per side, an offset applied after
  everything (used for shake), and `reset_smoothing` to snap. It has no shake, fade or
  pan of its own.
- **Phaser's camera**
  ([API](https://phaser.io/oss/docs/api-documentation/class/cameras-scene2d-camera)):
  *used,* for the effects. `startFollow` with a lerp and an offset, a dead zone,
  bounds, `pan` and `zoomTo` with a duration and an easing, `shake`, `flash` and `fade`
  with a duration and a colour, and `roundPixels`. Its lerp is a fraction a frame, scaled
  by the frame's time; D6 uses a half-life instead, the same thing in a form that reads
  better.
- **Squirrel Eiserloh, "Math for Game Programmers: Juicing Your Cameras With Math"**
  ([GDC 2016](https://gdcvault.com/play/1023146/Math-for-Game-Programmers-Juicing)):
  *to check before D8 is implemented.* The page could be found but not read, and a
  write-up of it (an [attendee's
  blog](https://blogs.jccc.edu/dpatter/2016/03/15)) confirms only that it covers shake
  and smoothing. From memory, it proposes "trauma": a value from 0 to 1 that events add
  to and that decays, with the shake's strength as trauma squared or cubed, and smooth
  noise, not random numbers, for the offset and the angle. D8 follows that, marked
  unverified until the talk has been watched.
- **Smooth cameras over pixel art** (forum threads, for instance
  [Godot's](https://forum.godotengine.org/t/smooth-camera-in-pixel-perfect-game/112586),
  and the [bevy_smooth_pixel_camera](https://docs.rs/crate/bevy_smooth_pixel_camera/latest)
  crate): *used.* Draw at the art's own resolution into an image, keep the camera's
  position in fractions, and move the scaled-up image by the remainder. The threads also
  report the catch: snapping the final image to whole screen pixels judders at slow
  speeds. D3 avoids snapping by filtering.
- **Sharp bilinear** ([rsn8887's shaders](https://github.com/rsn8887/Sharp-Bilinear-Shaders),
  [a Godot question about it](https://godotengine.org/qa/72525/how-to-apply-sharp-bilinear-filter-fix-pixel-wobble-pixel-art)):
  *used.* Scaling pixel art by a fraction with nearest sampling makes some pixels a
  screen pixel wider than others, which wobbles as the image moves. Sharp bilinear
  blends only the screen pixels that straddle a boundary between two art pixels; the rest
  stay solid. Done in the shader, without a prescale pass. It gives crisp cells at any
  scale and at any sub-cell offset (D3, D5).

## Decisions

### D1. How shaders are written and built

- **A (recommended): GLSL, compiled when building to SPIR-V with glslang and to MSL with
  SPIRV-Cross, and built into the engine as byte arrays.**
  - Both tools are in vcpkg at our baseline, as host tools, on macOS and Linux.
  - A CMake function takes each `.vert`/`.frag` and makes a header the renderer
    includes, so there are no shader files to find at run time.
  - A shader that doesn't compile fails the build, with glslang's message, not the
    game's start.
  - GLSL for Vulkan is close to the GLSL the renderer has today.
  - DXIL for Windows comes later, from the same SPIR-V, through SDL_shadercross or DXC,
    where DXC exists.
- B: HLSL, through SDL_shadercross and DXC. HLSL is what SDL's own GPU examples use. But
  DXC has no vcpkg port for macOS, so our Macs can't compile shaders.
- C: SPIR-V built in, translated to MSL at run time by shadercross's library. One output
  instead of two. But it makes a run-time step out of a build-time one, and adds a
  library to every game. It would allow reloading shaders while the game runs, as F5
  reloads scripts; that is better done later, by running the same tools, if it is wanted.

*Decided (2026-12-28):* A, as recommended.

### D2. Which GPU backends, and how one is chosen

- **A (recommended): SDL chooses: Metal on macOS, Vulkan on Linux. The device is asked for
  SPIR-V and MSL only.**
  - `SDL_CreateGPUDevice` with the formats we build picks the best backend that takes one.
  - Its name is shown in the engine's panel and in Sonde's `sim_stats`, so a report says
    what it ran on.
  - SDL's hint `SDL_GPU_DRIVER` can force one, for testing.
  - vcpkg's `sdl3` port needs its `vulkan` feature on Linux.
  - With D1's A, Windows would get Vulkan until DXIL is built.
- B: Vulkan everywhere, through MoltenVK on macOS. One backend to test. But it adds
  MoltenVK, and Metal is SDL's first-class backend on macOS.
- C: let the game choose in `RunConfig`. Nothing needs it yet; SDL's hint covers testing.

*Decided (2026-12-28):* A, as recommended.

### D3. The frame: an image of the cells, then a composite

- **A (recommended): two passes and ImGui.**
  1. **The cell image.** The visible cells, plus a cell of margin on each side, at one
     pixel a cell, in an offscreen texture. Today its colours are the CPU's
     (`World::colour`, for the visible rectangle only: a new `World::colour(rect, rgba)`),
     uploaded through a transfer buffer each frame. The next documents add their passes
     here, at cell resolution: light, memory, materials, particles.
  2. **The composite.** The cell image drawn to the window's swapchain texture, at the
     camera's scale, offset by the camera's fraction of a cell, through sharp bilinear
     filtering, so that cells stay crisp at any scale and any offset. Shake and sway turn
     and shift it here; fades and flashes blend a colour over it. Bars outside the world
     are the clear colour. Post-processing goes here later.
  3. **ImGui,** over the composite, in the same render pass.
  - The image is the view's size, not the world's: a larger level costs nothing more to
    draw.
  - Smooth effects (glow, the vignette) go in the composite and crisp ones (light,
    distortions that move whole cells) in the cell image, as the requirements ask.
- B: draw the cells straight to the window at the camera's transform, one pass. Fewer
  passes now, but each later document would have to work at screen resolution, against
  the crisp-cells requirement, and sub-cell offsets would wobble.
- C: A, with the composite rounded to whole screen pixels and nearest sampling. Exact
  pixels at whole scales, but it judders at slow pans (as the prior art reports), and
  fractional zooms make uneven cells.

*Decided (2026-12-28):* A, as recommended.

### D4. Where the camera lives, and when it moves

- **A (recommended): a `mote::Camera` in the engine's public API, owned by the
  `Simulation` next to its world, moved once a frame by the loop with the frame's time.**
  - It is plain arithmetic, with no GPU and no window, so unit tests and the roguelike's
    tests (which run without a window) can drive it: `camera.update(seconds, world)`
    gives the view the renderer would draw.
  - Moved by frames, not ticks: on a 120 Hz screen it moves 120 times a second, smoothly,
    while the world steps at 60.
  - Not part of the game's state: it isn't saved and doesn't affect any outcome. Sight
    decides what the player sees, not the camera (the roadmap's requirements). It
    survives an F5 reload, being the engine's.
  - Lua reaches it as a global `camera` (D9). A C++ game reaches it through a
    `Game::on_start(World &, Camera &)` overload, or `Simulation::camera()` in tests.
- B: a part of `World`, as `world.camera()`. Easy to reach from everything that has a
  world. But the world is the simulation, stepped by ticks and saved, and the camera is
  neither.
- C: in Lua only, the engine taking a view rectangle each frame. Most flexible for the
  game, but every game writes its own camera, and the engine's tests and Sonde can't see
  it.

*Decided (2026-12-28):* A, as recommended.

### D5. Zoom

- **A (recommended): a scale in screen pixels a cell, set one of three ways, kept a whole
  number unless asked otherwise.**
  - `scale(s)`: that many pixels a cell.
  - `fit(w, h)`: at least `w` × `h` cells visible, the largest scale that shows them.
    `fill(w, h)`: at most that many, the smallest scale that fills the window with them.
    The view follows the window's size: resizing keeps the same cells visible.
  - Whole numbers by default, rounded down, so that cells are exactly the same size.
    `whole = false` keeps the fraction, which sharp bilinear (D3) draws evenly. A zoom
    in motion (D7) passes through fractions either way and lands on its target.
  - Limits, `min_scale` and `max_scale`, for a game that lets the player zoom.
  - The scale counts screen pixels, not points, so a cell is the same size in pixels on
    a high-density screen; `fit` and `fill` make the difference invisible.
- B: zoom as a factor over a base scale, as Godot has. One more number to keep in mind,
  with no gain here.
- C: whole numbers only. Simpler, but zoom moves in jumps (×3 to ×4 is a third), and
  `fit` wastes up to a scale's worth of the window.

*Decided (2026-12-28):* A, as recommended.

### D6. Following

- **A (recommended): a target, and four controls, in this order each frame.**
  - The **target** is a body (a character, an item thrown) or a point. Its centre plus
    an **offset** in cells is where the camera wants to look: an offset upwards shows
    more of what's above a character than below.
  - A **lead**: the target's velocity times a number of seconds, smoothed, added to the
    offset, so the camera looks ahead of a running character and settles when it stops.
  - A **dead zone**: a rectangle in the middle of the view, as fractions of its width and
    height, in which the target moves without moving the camera (Godot's drag margins).
  - **Smoothing** as a half-life in seconds: the time to close half the distance. The same
    at any frame rate. 0 snaps.
  - **Limits**: the view stays within the world, or within a rectangle the game gives
    (a room for a boss fight). A world smaller than the view is centred, with bars.
  - `snap()` jumps to where it is going, after a teleport or on a new floor.
- B: smoothing only, without the dead zone and the lead. Simpler, but the camera then
  moves at every step, which reads as nervous in a platformer.
- C: a spring (stiffness and damping) instead of a half-life. It can overshoot, which
  some like for character. A half-life never overshoots and is one number; a spring can
  be added later as another kind of smoothing.

*Decided (2026-12-28):* A, as recommended.

### D7. Scripted moves

- **A (recommended): pans and zooms with a duration and an easing, that take over from
  following and give it back.**
  - `pan(to, seconds, ease)` moves to a point or a body; `zoom(scale, seconds, ease)`
    changes the scale. Both may run at once. While one runs, following is paused; it
    stays where it ended until `follow()` takes over again, smoothly, from where it is.
  - `hold(seconds)` waits, so that a sequence (pan to the boss, hold, come back) is a list
    of moves the camera runs in order: `camera:shots({ ... })`.
  - Easings: linear, in, out and in-out, cubic. Few enough to remember.
  - Lua asks `camera.busy` to know whether moves remain. No callbacks: they don't survive
    an F5 reload, which drops Lua's functions (design 0010), and the game ticks while the
    camera moves anyway.
- B: callbacks when a move ends, as Phaser has. Natural to write, but broken by a reload
  mid-move, and they run in the middle of a frame.
- C: no scripted moves in the engine; Lua moves the camera itself each tick. Lua ticks at
  60 a second, so its moves would step on faster screens, and every game rewrites
  easing.

*Decided (2026-12-28):* A, as recommended.

### D8. Shake, sway, fades and flashes

- **A (recommended): trauma for shake, a sway for unsteadiness, and a colour over the
  view for fades and flashes, all applied in the composite (D3) after following.**
  - **Shake:** `camera:shake(amount)` adds to a trauma from 0 to 1, which decays at a
    rate a second. The shake's strength is trauma squared: small knocks barely show, big
    ones shake hard. The offset (up to `shake.distance` cells) and the angle (up to
    `shake.angle` degrees, 0 by default) follow smooth noise at `shake.frequency`, not
    random jumps. (Eiserloh's model as remembered; see "Prior art".)
  - **Sway:** a slow, steady drift for drunkenness or madness: `sway.distance`,
    `sway.angle` and `sway.period`, from smooth noise, held until set back to 0. Shake
    and sway add.
  - Rotation turns the image's square pixels, so it is off by default. A game that wants
    madness to tilt the world turns it on; sharp bilinear keeps the edges clean, but the
    cells are no longer on the screen's grid, and that is the point.
  - **Fades and flashes:** `fade(colour, alpha, seconds)` moves a colour over the view
    towards an alpha, and holds it there (to black on the stairs, and back).
    `flash(colour, seconds)` blends it in at once and fades it out (lightning).
  - None of these moves the camera's position: following, limits and Sonde's view of it
    are unaffected, and shake never pushes the view outside the world's edge into what
    it shouldn't show, because the cell image has a margin and the shake is at most a
    few cells. The margin is the shake's limit plus a cell.
- B: shake as a duration and an intensity, as Phaser has. Simpler to call, but shakes
  don't add up, and a big one after a small one restarts.
- C: leave effects to post-processing (the fifth document). But they belong to the
  camera's moves in the script (a pan, then a shake as the boss lands), and the
  composite already exists.

*Decided (2026-12-28):* A, as recommended.

### D9. Lua, Sonde and screenshots

- **A (recommended): the camera as a Lua table and a Sonde object, and frames for both of
  Sonde's surfaces.**
  - **Lua:** a global `camera`, with the settings as fields (`camera.scale`,
    `camera.follow`, `camera.offset`, `camera.lead`, `camera.dead_zone`,
    `camera.smoothing`, `camera.limits`, `camera.shake`, `camera.sway`) and the moves as
    methods (`camera:pan`, `camera:zoom`, `camera:hold`, `camera:shots`, `camera:snap`,
    `camera:shake`, `camera:fade`, `camera:flash`). It reads `camera.view` (the visible
    rectangle, in cells) and `camera.busy`.
  - **Sonde:** an object `camera` (class `mote::Camera`) with the same settings as
    properties, the writable ones writable, and the moves as methods. An agent can then
    look anywhere on a level without moving the player.
  - **The `world` surface** stays in cells, mapped to the window through the camera. An
    input at a cell outside the view is refused, with the reason, rather than landing
    somewhere else. Its screenshot is the whole world at one pixel a cell, drawn on
    request by the same cell pass into a texture the world's size: an agent's map,
    without the camera's effects.
  - **The `window` surface**'s screenshot is the window as shown: the composite and
    ImGui. When Sonde asks, the frame goes to a texture that is copied to the swapchain
    and downloaded; Sonde gets it at its next ask (Sonde's `frame` hook allows that).
  - This closes the rough edge "Sonde: a game can't be screenshotted".
- B: screenshots of the window only. Simpler, but an agent can't see beyond the view
  without moving the camera, and the window's image is scaled.
- C: no Sonde object for the camera; agents use `lua.run`. Works, but the camera is the
  engine's, and Sonde shows the engine's objects as objects.

*Decided (2026-12-28):* A′: A, and the compositor's buffers can be captured too, for
debugging. Each of the renderer's intermediate images (today the cell image; later the
light, memory and other passes of the next documents) is a surface of its own, named
`render.<pass>` (`render.cells` first), whose screenshot is that image as the last frame
left it, at its own resolution. They take no input. A Sonde object `renderer` lists them,
with the backend's name (D2). A surface that only gives frames may be awkward in Sonde,
whose `Surface` wants an input function; if it is, that goes in the rough edges.

### D10. Testing the renderer

- **A (recommended): renderer tests on a GPU device with no window, in CI too.**
  - The tests make a device, draw a world into the cell image and the composite, download
    them, and compare. The cell image is compared exactly; it is one colour per cell. The
    composite is compared at the centre of each cell and with a tolerance at the edges,
    since GPUs filter slightly differently.
  - On Linux in CI, the device is Mesa's lavapipe, a Vulkan driver on the CPU, from
    `mesa-vulkan-drivers`. On macOS, Metal, on the developer's Mac (design 0004).
  - **To check first, with a spike:** that SDL's Vulkan backend takes lavapipe. If not,
    the renderer tests run on macOS only, and the decision comes back here.
  - The camera itself (D4 to D8) is plain arithmetic, tested without a GPU.
- B: no renderer tests; check by Sonde screenshots only. Cheaper, but every later
  document changes the renderer, and a mistake in a pass would show only when someone
  looks.
- C: A on macOS only. No CI dependency on lavapipe, but Linux would go untested.

*Decided (2026-12-28):* A, as recommended, after the spike.

## Design

### The frame

Each frame, after the ticks and ImGui's widgets:

1. The camera moves: following, its moves, shake and sway (D4 to D8). It gives a view: a
   rectangle in cells, with a fraction, a scale, an angle and an overlay colour.
2. The visible rectangle, plus a margin, is coloured into a buffer (`World::colour`, for
   a rectangle) and uploaded to the cell image (D3).
3. A render pass draws the composite and ImGui to the swapchain texture. If Sonde asked
   for a screenshot, the frame goes to a texture first, which is copied to the swapchain
   and downloaded (D9).
4. The command buffer is submitted.

### The engine's pieces

| Piece | Now | After |
|---|---|---|
| `Window` | SDL window, GL context, ImGui's GL backend | SDL window, GPU device, swapchain, ImGui's SDL GPU backend |
| `WorldRenderer` | One texture, one quad | The cell image and the composite; a world-sized image for Sonde |
| `PointToCell` | The window's layout | The camera's view: offset, fraction, scale |
| `Camera` | — | New: `include/mote/camera.h`, owned by `Simulation` |
| Shaders | Strings in `renderer.cpp` | `src/shaders/*.vert`, `*.frag`, built to SPIR-V and MSL (D1) |
| Dependencies | `glad`; `imgui[opengl3-binding]` | `imgui[sdlgpu3-binding]`; `glslang[tools]`, `spirv-cross` as host tools; `sdl3[vulkan]` on Linux |

The overlays of the engine's panel (the chunks' rectangles, the bodies' shapes) map cells
through the camera's view, as they map through the layout now.

### The roguelike

The roguelike follows the player: `camera.follow = game.player`, an offset of a few cells
up, a small lead and dead zone, and `fit` to its floor's size, which is the window's
today, so the game looks as it does now. A scroll of teleportation snaps the camera;
going down the stairs fades to black and back. The first boss, when there is one, gets a
pan. Shake on an explosion. These are a few lines of Lua each, and show the API in use.

### Seeing it

- `sonde --app roguelike call window_screenshot '{"window":"world"}'` gives the floor;
  `'{"window":"window"}'` gives what the player sees.
- `'{"window":"render.cells"}'` gives the cell image as the composite took it, at one
  pixel a cell, with its margin; the next documents' passes add their own
  `render.<pass>` surfaces (D9).
- The `camera` object shows the view, the target and the trauma, and `pan` moves it.

## Implementation notes

All in "Implement design 0019: the GPU renderer and the camera" (2026-12-28).

- **The shake's settings are `camera.shaking`,** not `camera.shake` as D9 wrote: in Lua
  a table can't have both a field and a method called `shake`, and `camera:shake(amount)`
  is the one used most. In C++ too: `Camera::shaking` and `Camera::shake()`.
- **`camera:pan`, `camera:zoom` and `camera:hold` each queue a shot,** so they run one
  after another, as `camera:shots` does. A pan and a zoom together are one shot with both,
  through `camera:shots`.
- **The cell image's margin** is the bounding box of the window's four corners in cells,
  plus a cell all round, clipped to the world: it covers a turned (shaken) view, and the
  bilinear filter's neighbours at the edge.
- **The `world` surface's screenshot is coloured on the CPU** by `World::colour`, the
  whole world at a pixel a cell, not from a GPU image as D9 suggested: the CPU already
  colours every cell, and a world-sized GPU image would be uploaded each frame for a
  screenshot that is rarely asked for.
- **No `Game::on_start(World&, Camera&)`.** A C++ game reaches the camera through
  `Simulation::camera()`; the scripts through the `camera` table.
- **The backend's name is in the `renderer` object,** not in `sim_stats`: it belongs with
  the passes, and `sim_stats` is about the simulation.
- **The GPU tests use SDL's offscreen video driver only on Linux.** On macOS SDL's Metal
  backend refuses it ("No supported SDL_GPU backend found"), and needs no window anyway.
- **A surface for screenshots only still needs an input function** in Sonde 1.28;
  `render.cells` gives one that refuses. Recorded in the rough edges.
- **The roguelike** fits 320 × 192 cells, half its floor each way, not the whole floor:
  at the whole floor the camera has nothing to follow, and the game shows none of what
  it gives. Its lead is 0.6 s, not small: through Sonde, with a lead of 0.2 s the camera
  trailed the walking player by 14 cells, since the dead zone (±13 cells) and the
  smoothing's lag (about 11 cells at 50 cells a second) outweigh it. Going down the stairs
  flashes from black rather than fading out and in: the floor changes within one tick, so
  there is no time to fade out first. The roguelike has no explosions yet; the scroll of
  fire shakes the view instead. The scroll of teleportation snaps, as does every new
  player character.

## Open questions

- **Frame pacing.** The loop runs up to four ticks a frame and presents with vsync. With a
  GPU API, presenting may block in a different place; the timing marks (`frame.start`,
  `render.done`) will show it. Not a decision until it is measured.
- **Shader reloading.** D1 builds shaders into the engine. Reloading them while the game
  runs, as F5 reloads scripts, would help the next documents' work. Later, if wanted.

## References

- [Roadmap: the production renderer's requirements](../roadmap.md#next)
- [Design 0003, D8: drawing the world](0003-the-pixel-grid.md#d8-drawing-the-world)
- [Design 0007: input from Sonde](0007-input-from-sonde.md)
- [Rough edges](../rough-edges.md)
