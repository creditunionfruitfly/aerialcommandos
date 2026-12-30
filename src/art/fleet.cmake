# Only flight theater rigs use Stage::load(bytes). Import a whole self-contained
# pack for each one and leave it outside the starter's boot list and game.data.
capy_settings(fleet_art "${CMAKE_CURRENT_SOURCE_DIR}/data/art/sortie.json" fleet)
capy_settings(course_art "${CMAKE_CURRENT_SOURCE_DIR}/data/art/sortie.json" course)
capy_settings(breach_art "${CMAKE_CURRENT_SOURCE_DIR}/data/art/sortie.json" breach)
block()
    set(roster "${CMAKE_CURRENT_SOURCE_DIR}/data/art/vessels.json")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${roster}")
    file(READ "${roster}" fleet)
    string(JSON count LENGTH "${fleet}" theater)
    math(EXPR last "${count} - 1")
    set(options ${model_options} --no-virtual-geometry)
    list(REMOVE_ITEM options --stream)
    list(REMOVE_DUPLICATES options)
    set(streams)
    foreach(index RANGE 0 ${last})
        string(JSON name MEMBER "${fleet}" theater ${index})
        string(JSON area GET "${fleet}" theater "${name}")
        set(source "${CMAKE_CURRENT_SOURCE_DIR}/theaters/${area}/models/${name}.glb")
        file(SIZE "${source}" bytes)
        if(bytes LESS 256)
            message(FATAL_ERROR "Fetch theaters/*/models/*.glb with Git LFS before importing ${name}.")
        endif()
        file(SHA256 "${source}" digest)
        set(pack "${stage}/fleet/${name}.pack")
        file(GENERATE OUTPUT "${pack}.sha256"
             CONTENT "${digest}:${GAME_TEXTURES}:${tool_revision_digest}:${options}")
        add_custom_command(OUTPUT "${pack}"
            COMMAND "${NODE_EXECUTABLE}" "${importer}" "${source}" "${pack}"
                --project "${CMAKE_CURRENT_SOURCE_DIR}" --textures "${GAME_TEXTURES}" ${options}
            DEPENDS "${source}" "${pack}.sha256" "${importer}" ${import_writers}
                "${CMAKE_CURRENT_SOURCE_DIR}/game.json"
            COMMENT "Importing ${area} flight model ${name}" VERBATIM)
        if(EMSCRIPTEN)
            set(destination "${player}/${name}.pack")
        else()
            set(destination "${content}/${name}.pack")
        endif()
        add_custom_command(OUTPUT "${destination}"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${pack}" "${destination}"
            DEPENDS "${pack}" VERBATIM)
        list(APPEND streams "${destination}")
    endforeach()
    add_custom_target(fleet_streams DEPENDS ${streams})
    add_dependencies(game fleet_streams)
endblock()
include("${CMAKE_CURRENT_LIST_DIR}/livery.cmake")
