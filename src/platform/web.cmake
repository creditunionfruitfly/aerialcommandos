# Keep the starter support checks, canvas, controls, downloads, and renderer selector intact.
# Add the game skin to the staged document only. User settings live in the C++ Options pages.
configure_file(host/web/index.html "${CMAKE_CURRENT_BINARY_DIR}/starter.html" @ONLY)
file(READ "${CMAKE_CURRENT_BINARY_DIR}/starter.html" page)
file(READ "data/presets.json" presets)
string(JSON WEB_AUTO GET "${presets}" web_auto)
# The scope keeps the original module available to the game's adapter.
set(mapping [=[<script type="importmap">{"scopes":{"./host.js":{"./support.js":"./browser.js"}}}</script>]=])
file(READ "src/platform/flight.css" skin)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "src/platform/flight.css")
string(REPLACE "<link rel=\"icon\" href=\"data:,\">" "<link rel=\"icon\" href=\"./pilot.png\">" page "${page}")
string(REPLACE "</head>" "<style>${skin}</style>\n  ${mapping}\n  <script type=\"module\" src=\"./flight.js\"></script>\n</head>" page "${page}")
file(WRITE "${player}/index.html" "${page}")
configure_file(src/film/video.mjs "${player}/video.js" COPYONLY)
configure_file(src/platform/browser.mjs "${player}/browser.js" COPYONLY)
configure_file(src/platform/flight-size.mjs "${player}/flight-size.js" COPYONLY)
configure_file(src/platform/flight.js "${player}/flight.js" @ONLY)
configure_file(art/ui/command.png "${player}/command.png" COPYONLY)
configure_file(art/ui/app-icon.png "${player}/pilot.png" COPYONLY)
