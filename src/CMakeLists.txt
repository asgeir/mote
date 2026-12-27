# The engine: a static library, mote::engine (design 0002, D1). Its public API is
# include/mote/; this directory is PRIVATE, so an example that reaches past the public
# API doesn't compile.
find_package(SDL3 CONFIG REQUIRED)
find_package(glad CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)

add_library(mote_engine STATIC
    introspection.cpp
    materials.cpp
    renderer.cpp
    run.cpp
    version.cpp
    window.cpp
    world.cpp
)
add_library(mote::engine ALIAS mote_engine)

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
    PRIVATE SDL3::SDL3 glad::glad
)
mote_set_warnings(mote_engine)

if(MOTE_WITH_SONDE)
    # Sonde isn't in vcpkg: point CMAKE_PREFIX_PATH at an install of it. Sonde::Embedded
    # brings QtCore and QtNetwork into the process (Sonde's design 0068).
    find_package(Sonde 1.12 REQUIRED COMPONENTS Embedded)
    # Public: <mote/marks.h> calls Sonde::mark() in the game's own code.
    target_link_libraries(mote_engine PUBLIC Sonde::Embedded)
    target_compile_definitions(mote_engine PUBLIC MOTE_WITH_SONDE=1)
else()
    target_compile_definitions(mote_engine PUBLIC MOTE_WITH_SONDE=0)
endif()
