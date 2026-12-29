# Keep the starter support checks, canvas, controls, downloads, and renderer selector intact.
# Add the game skin to the staged document only. User settings live in the C++ Options pages.
configure_file(host/web/index.html "${CMAKE_CURRENT_BINARY_DIR}/starter.html" @ONLY)
file(READ "${CMAKE_CURRENT_BINARY_DIR}/starter.html" page)
string(REPLACE "<link rel=\"icon\" href=\"data:,\">" "<link rel=\"icon\" href=\"./pilot.png\">" page "${page}")
string(REPLACE "</head>" "<link rel=\"stylesheet\" href=\"./flight.css\">\n  <script defer src=\"./flight.js\"></script>\n</head>" page "${page}")
file(WRITE "${player}/index.html" "${page}")
configure_file(src/platform/flight.css "${player}/flight.css" COPYONLY)
configure_file(src/platform/flight.js "${player}/flight.js" COPYONLY)
configure_file(art/ui/command.png "${player}/command.png" COPYONLY)
configure_file(art/ui/app-icon.png "${player}/pilot.png" COPYONLY)
