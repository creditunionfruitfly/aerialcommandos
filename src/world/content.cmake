# Include after model, sound and font staging, before the starter's content
# target. Only the permanent base joins game.data. The browser package also
# copies loose files next to index.html. Every detail URL stays relative.
set(world_streams)
foreach(i RANGE 0 ${world_last})
    string(JSON id GET "${world_entries}" ${i} id)
    string(JSON ring GET "${world_entries}" ${i} ring)
    string(JSON bytes GET "${world_entries}" ${i} bytes)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/theaters/florida/${id}.tile")
    file(SIZE "${source}" actual)
    if(NOT actual EQUAL bytes)
        message(FATAL_ERROR "${id}.tile has ${actual} bytes, expected ${bytes}. Fetch theaters/florida/*.tile with Git LFS.")
    endif()
    if(EMSCRIPTEN AND NOT ring STREQUAL "base")
        set(destination "${player}/${id}.tile")
    else()
        set(destination "${content}/${id}.tile")
    endif()
    add_custom_command(OUTPUT "${destination}"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${source}" "${destination}"
        DEPENDS "${source}" VERBATIM)
    if(ring STREQUAL "base")
        list(APPEND files "${destination}")
    else()
        list(APPEND world_streams "${destination}")
    endif()
endforeach()
add_custom_target(world_streams DEPENDS ${world_streams})
add_dependencies(game world_streams)
