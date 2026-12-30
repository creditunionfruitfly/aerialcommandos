function(capy_ui_texture name source)
    set(path "${content}/ui/${name}.rgba")
    add_custom_command(OUTPUT "${path}"
        COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/engine/texture.mjs" "${engine}"
            "${CMAKE_CURRENT_SOURCE_DIR}/${source}" "${path}"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/${source}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/engine/texture.mjs"
        COMMENT "Preparing ${name} for the HUD" VERBATIM)
    set(files ${files} "${path}" PARENT_SCOPE)
endfunction()

capy_ui_texture(command art/ui/command.png)
capy_ui_texture(crest art/ui/crest.png)
capy_ui_texture(deck art/ui/deck.png)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/art/review/title.png")
    capy_ui_texture(title art/review/title.png)
    target_compile_definitions(game PRIVATE CAPY_TITLE_SCENE)
endif()
