# The flight model and the renderer use one runway in both players and CPU tests.
include_guard(GLOBAL)
if(NOT COMMAND capy_settings)
    include(tools/engine/settings.cmake)
endif()
capy_settings(runway data/flight/runway.json)
