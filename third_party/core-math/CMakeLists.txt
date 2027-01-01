# CORE-MATH's correctly rounded sin, cos, atan2, exp, log and pow (design 0070, D2): the
# same bits on every platform, in place of the C library's. Vendored as they are: see
# README.md. Built as their authors build them, with none of Mote's warnings.
add_library(mote_core_math STATIC
    sin/sin.c
    cos/cos.c
    atan2/atan2.c
    exp/exp.c
    log/log.c
    c_pow.c
)
target_include_directories(mote_core_math INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
set_target_properties(mote_core_math PROPERTIES
    C_STANDARD 11
    C_EXTENSIONS ON
    COMPILE_WARNING_AS_ERROR OFF
    POSITION_INDEPENDENT_CODE ON
)
target_compile_options(mote_core_math PRIVATE
    $<$<C_COMPILER_ID:GNU,Clang,AppleClang>:-w -ffp-contract=off>
)
