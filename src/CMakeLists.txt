# The engine: a static library, mote::engine (design 0002, D1). Its public API is
# include/mote/; this directory is PRIVATE, so an example that reaches past the public
# API doesn't compile.
find_package(SDL3 CONFIG REQUIRED)
find_package(SDL3_mixer CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_package(box2d CONFIG REQUIRED)
find_package(earcut_hpp CONFIG REQUIRED)
find_package(sol2 CONFIG REQUIRED)
# vcpkg's LuaJIT installs no CMake package, only luajit.pc.
find_package(PkgConfig REQUIRED)
pkg_check_modules(LUAJIT REQUIRED IMPORTED_TARGET luajit)

add_library(mote_engine STATIC
    audio/bus_mix.cpp
    audio/sound.cpp
    base/version.cpp
    bodies/bodies.cpp
    bodies/characters.cpp
    bodies/figures.cpp
    bodies/outline.cpp
    introspection/introspection.cpp
    introspection/reported.cpp
    light/light.cpp
    loop/effects_editor.cpp
    loop/input.cpp
    loop/run.cpp
    loop/sdl_input.cpp
    loop/simulation.cpp
    render/camera.cpp
    render/gpu.cpp
    render/backdrops.cpp
    render/minimap.cpp
    render/renderer.cpp
    render/window.cpp
    scripting/keep.cpp
    scripting/lua_camera.cpp
    scripting/lua_light.cpp
    scripting/lua_maths.cpp
    scripting/lua_input.cpp
    scripting/lua_saves.cpp
    scripting/plain.cpp
    scripting/save_file.cpp
    scripting/lua_sound.cpp
    scripting/lua_world.cpp
    scripting/scripts.cpp
    world/back.cpp
    world/coatings.cpp
    world/materials.cpp
    world/medium.cpp
    world/minimap.cpp
    world/saved.cpp
    world/saved_file.cpp
    world/specks.cpp
    world/surface.cpp
    world/effects.cpp
    world/effect_source.cpp
    world/triggers.cpp
    world/wind.cpp
    world/heat.cpp
    world/lava.cpp
    world/world.cpp
)
add_library(mote::engine ALIAS mote_engine)
mote_add_shaders(mote_engine
    render/shaders/fullscreen.vert
    render/shaders/composite.frag
    render/shaders/glow_down.frag
    render/shaders/glow_up.frag
    render/shaders/post.frag
    render/shaders/minimap.frag
    render/shaders/flame_keep.frag
    render/shaders/cloud_across.frag
    render/shaders/cloud_down.frag
)

target_include_directories(mote_engine
    PUBLIC ${PROJECT_SOURCE_DIR}/include
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_definitions(mote_engine
    PRIVATE MOTE_VERSION="${PROJECT_VERSION}"
)
# imgui is public: games draw their debug panels and HUD with it.
target_link_libraries(mote_engine
    PUBLIC imgui::imgui
    PRIVATE SDL3::SDL3
            $<IF:$<TARGET_EXISTS:SDL3_mixer::SDL3_mixer>,SDL3_mixer::SDL3_mixer,SDL3_mixer::SDL3_mixer-static>
            box2d::box2d earcut_hpp::earcut_hpp mote_core_math PkgConfig::LUAJIT
            sol2::sol2
)
# sol2 checks every argument from Lua (design 0006, D7): Lua runs per tick and per
# event, never per cell, so the checks cost little. With LuaJIT 2.1, sol2 3.5 lets C++
# exceptions propagate through Lua by default, and then checks no argument at all: its
# check before the call is skipped, and its check during it is disabled (`#if 0` in
# sol/stack.hpp). So a method called with a dot read a missing `self` and crashed.
# SOL_EXCEPTIONS_ALWAYS_UNSAFE turns propagation off: the checks run, and sol2 catches a
# C++ exception at the boundary and raises it as a Lua error.
target_compile_definitions(mote_engine PRIVATE SOL_LUAJIT=1 SOL_ALL_SAFETIES_ON=1
                                               SOL_EXCEPTIONS_ALWAYS_UNSAFE=1)
# Box2D builds itself this way for determinism across platforms; the engine's own float
# code (stamping, particles, buoyancy) must too (design 0005, D9).
target_compile_options(mote_engine PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang,AppleClang>:-ffp-contract=off>
)
mote_set_warnings(mote_engine)

if(MOTE_WITH_SONDE)
    # Sonde, built with Mote at the release pinned here (design 0060), unless an install of
    # this version is on CMAKE_PREFIX_PATH. It needs Qt 6.8 or later from the system.
    # Sonde::Embedded brings QtCore and QtNetwork into the process (Sonde's design 0068).
    mote_add_sonde(1.33.0 4561a766c64386635c9868a105408a1500809c594db745a62784c01b4a877eb7)
    # Built from the release, its programs come with any build of the engine, as
    # `sonde start` builds only the app it runs: build/dev/sonde, which mise puts on PATH.
    foreach(program IN ITEMS sonde-cli sonde-bridge)
        if(TARGET ${program})
            add_dependencies(mote_engine ${program})
        endif()
    endforeach()
    # Public: <mote/marks.h> calls Sonde::mark() in the game's own code.
    target_link_libraries(mote_engine PUBLIC Sonde::Embedded)
    target_compile_definitions(mote_engine PUBLIC MOTE_WITH_SONDE=1)
else()
    target_compile_definitions(mote_engine PUBLIC MOTE_WITH_SONDE=0)
endif()
