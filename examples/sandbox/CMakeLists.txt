# The sandbox: milestones 1 to 3 grow it into the material sandbox (design 0002, D1).
add_executable(mote-sandbox main.cpp)
target_link_libraries(mote-sandbox PRIVATE mote::engine)
# Its scripts run from the source folder, so an edit takes effect at F5, with no build
# (design 0006, D9). --scripts DIR runs others. The showcase scene's scripts are a folder
# of their own (design 0032, D2).
target_compile_definitions(mote-sandbox
    PRIVATE MOTE_SANDBOX_SCRIPTS="${CMAKE_CURRENT_SOURCE_DIR}/scripts"
            MOTE_SANDBOX_SHOWCASE="${CMAKE_CURRENT_SOURCE_DIR}/showcase"
)
mote_set_warnings(mote-sandbox)
