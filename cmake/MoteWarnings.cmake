# The warnings Mote's own targets compile with. They are errors in every preset
# (CMAKE_COMPILE_WARNING_AS_ERROR); third-party headers come in as SYSTEM includes.
function(mote_set_warnings target)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
    elseif(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    endif()
endfunction()
