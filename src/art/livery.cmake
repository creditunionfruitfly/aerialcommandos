# Fit the two decal surfaces to the same GLBs the starter imports. Store only
# compressed artwork and the small patches. No additional aircraft or boot list.
block()
    set(root "${CMAKE_CURRENT_SOURCE_DIR}")
    set(plates "${root}/data/art/livery.json")
    capy_settings(coating "${plates}" coating)
    set(atlas "${stage}/fleet/livery.rgba")
    set(header "${CMAKE_CURRENT_BINARY_DIR}/generated/markings.inc")
    add_custom_command(OUTPUT "${header}"
        BYPRODUCTS "${atlas}"
        COMMAND "${NODE_EXECUTABLE}" "${root}/tools/engine/texture.mjs" "${engine}"
            "${root}/art/jets/livery.png" "${atlas}"
        COMMAND "${NODE_EXECUTABLE}" "${root}/tools/art/markings.mjs" "${atlas}" "${header}"
        DEPENDS "${root}/art/jets/livery.png" "${root}/tools/engine/texture.mjs" "${engine}/engine/assets/textures.mjs"
            "${root}/tools/art/markings.mjs" "${root}/tools/art/geometry.mjs" "${plates}" "${root}/data/art/design.json"
            "${root}/models/tangent.glb" "${root}/models/pulp_wagon.glb" "${root}/models/zephyr_peel.glb"
        WORKING_DIRECTORY "${root}" COMMENT "Fitting medal rewards to the flight surfaces" VERBATIM)
    add_custom_target(flight_paint DEPENDS "${header}")
    add_dependencies(game flight_paint)
endblock()
