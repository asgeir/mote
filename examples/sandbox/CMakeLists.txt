# The sandbox: milestones 1 to 3 grow it into the material sandbox (design 0002, D1).
add_executable(mote-sandbox main.cpp)
target_link_libraries(mote-sandbox PRIVATE mote::engine)
mote_set_warnings(mote-sandbox)
