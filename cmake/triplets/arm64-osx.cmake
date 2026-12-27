# vcpkg's own arm64-osx triplet, plus the settings Mote needs for some ports (design 0002).
set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)

set(VCPKG_CMAKE_SYSTEM_NAME Darwin)
set(VCPKG_OSX_ARCHITECTURES arm64)

# The glad port generates the compatibility profile unless a triplet says otherwise;
# the renderer uses a 3.3 core context, so the header declares only what that has.
if(PORT STREQUAL "glad")
    set(GLAD_PROFILE "core")
endif()
