capy_settings(mix_levels data/mix.json flight)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS data/strings.json)
# Editorial sources for Bath Time’s Over. A failed playback returns to the
# briefing or Extras, so a second mix is never played by the game.
set(film_sources
    sounds/film/bath_times_over.ogg
    sounds/vo/vo_commando_film_minutes.ogg
    sounds/vo/vo_honeybell_film_towels.ogg
    sounds/vo/vo_marmalade_film_bath.ogg
    sounds/vo/vo_marmalade_film_cadet.ogg)
list(REMOVE_ITEM sounds ${film_sources})

file(READ data/strings.json lines)
string(JSON n LENGTH "${lines}")
math(EXPR last "${n}-1")
set(header "#pragma once\n#include <string_view>\nnamespace radio {\nstruct Line { std::string_view id, file, speaker, caption; float length; };\ninline constexpr Line lines[]{\n")
foreach(i RANGE 0 ${last})
    string(JSON id MEMBER "${lines}" ${i})
    # The Keys broadcast lives in the finished film only. Never preload its voices.
    if(id MATCHES "^film[.]keys[.]")
        continue()
    endif()
    string(JSON type TYPE "${lines}" "${id}")
    if(type STREQUAL "OBJECT")
        foreach(key IN ITEMS file speaker caption duration_s)
            string(JSON ${key} GET "${lines}" "${id}" ${key})
        endforeach()
        if("sounds/${file}.ogg" IN_LIST film_sources)
            if(NOT id MATCHES "^film[.]")
                message(FATAL_ERROR "Live line ${id} uses excluded opening source ${file}")
            endif()
            continue()
        endif()
        string(APPEND header "{\"${id}\",\"${file}\",\"${speaker}\",R\"line(${speaker}: ${caption})line\",float(${duration_s})},\n")
    endif()
endforeach()
string(APPEND header "};\ninline constexpr std::string_view flight_cues[]{\n")
foreach(path IN LISTS sounds)
    if(path MATCHES "^sounds/((fx|loops)/[^.]+)[.](wav|ogg|mp3)$")
        string(APPEND header "\"${CMAKE_MATCH_1}\",\n")
    endif()
endforeach()
string(APPEND header "};\n")
foreach(beat cap rush cheeks gulp eyes)
    string(JSON label GET "${lines}" "bottle.${beat}")
    string(APPEND header "inline constexpr std::string_view ${beat}=R\"line(${label})line\";\n")
endforeach()
file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/generated/radio.hpp" CONTENT "${header}}\n")
include(src/sound/bank.cmake)
