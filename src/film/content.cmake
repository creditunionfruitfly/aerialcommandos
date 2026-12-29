capy_settings(brief_data data/cinema.json briefing)
capy_settings(cinema_data data/cinema.json screen)
capy_settings(officer data/art/briefing.json actor)
capy_settings(stairs_data data/art/briefing.json stairs)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    tools/film/cut.mjs data/art/opening-tracks.json data/art/previs.json
    data/audio/briefing.json film/out/bath-times-over.en.vtt)
execute_process(COMMAND "${NODE_EXECUTABLE}" tools/film/cut.mjs "${CMAKE_CURRENT_BINARY_DIR}/generated/film_cut.hpp"
                WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" COMMAND_ERROR_IS_FATAL ANY)
configure_file(film/out/bath-times-over.en.vtt "${player}/bath-times-over.en.vtt" COPYONLY)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/film/out/bath-times-over.mp4")
    target_compile_definitions(game PRIVATE CAPY_MOVIE)
    configure_file(film/out/bath-times-over.mp4 "${player}/bath-times-over.mp4" COPYONLY)
endif()
