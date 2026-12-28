# Shaders (design 0019, D1): GLSL, compiled when building to SPIR-V with glslang and to
# MSL with SPIRV-Cross, both host tools from vcpkg, and built into the engine as arrays in
# a header for each shader. A shader that doesn't compile fails the build.
# For Metal, SPIRV-Cross keeps each texture's binding (--msl-decoration-binding): by
# default it numbers them in the order the shader first uses them.

set(_mote_tools "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools")
if(DEFINED VCPKG_HOST_TRIPLET AND NOT VCPKG_HOST_TRIPLET STREQUAL "")
    set(_mote_tools "${VCPKG_INSTALLED_DIR}/${VCPKG_HOST_TRIPLET}/tools" ${_mote_tools})
endif()
list(TRANSFORM _mote_tools APPEND "/glslang" OUTPUT_VARIABLE _mote_glslang_paths)
list(TRANSFORM _mote_tools APPEND "/spirv-cross" OUTPUT_VARIABLE _mote_spirv_cross_paths)
find_program(MOTE_GLSLANG glslangValidator PATHS ${_mote_glslang_paths} REQUIRED NO_DEFAULT_PATH)
find_program(MOTE_SPIRV_CROSS spirv-cross PATHS ${_mote_spirv_cross_paths} REQUIRED NO_DEFAULT_PATH)
set(MOTE_EMBED_SHADER "${CMAKE_CURRENT_LIST_DIR}/embed_shader.cmake")

# mote_add_shaders(target source...): each source, such as shaders/composite.frag, becomes
# shaders/composite_frag.h in the target's build folder, with composite_frag_spv (the
# SPIR-V) and composite_frag_msl (the MSL, whose entry point is main0).
function(mote_add_shaders target)
    set(out "${CMAKE_CURRENT_BINARY_DIR}/shaders")
    file(MAKE_DIRECTORY "${out}")
    set(headers)
    foreach(source IN LISTS ARGN)
        get_filename_component(name "${source}" NAME)
        string(REPLACE "." "_" id "${name}")
        set(spv "${out}/${name}.spv")
        set(msl "${out}/${name}.msl")
        set(header "${out}/${id}.h")
        add_custom_command(
            OUTPUT "${header}"
            COMMAND "${MOTE_GLSLANG}" -V --quiet --target-env vulkan1.0 -o "${spv}"
                    "${CMAKE_CURRENT_SOURCE_DIR}/${source}"
            COMMAND "${MOTE_SPIRV_CROSS}" --msl --msl-version 20100 --msl-decoration-binding --output "${msl}" "${spv}"
            COMMAND "${CMAKE_COMMAND}" "-DSPV=${spv}" "-DMSL=${msl}" "-DID=${id}"
                    "-DOUT=${header}" -P "${MOTE_EMBED_SHADER}"
            DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${source}" "${MOTE_EMBED_SHADER}"
            COMMENT "Compiling the shader ${name}"
            VERBATIM)
        list(APPEND headers "${header}")
    endforeach()
    target_sources(${target} PRIVATE ${headers})
    target_include_directories(${target} PRIVATE "${out}")
endfunction()
