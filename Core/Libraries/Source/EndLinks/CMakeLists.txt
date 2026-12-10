# EndLinks: the game's links from the web (endrts://map/<owner>/<map>). Plain C++20
# with no engine headers, like EndMap and EndOnline, unit tested in Tests/Catch2:
# - MapLinkParser: the link, read strictly (names that cannot leave a folder or mean something in a URL);
# - MapManifestParser, MapFileChecker, MapSite: the site's map.json, the download's size and SHA-256, the addresses;
# - MapLinkStartCommand: the command that opens links (Windows), so a start by a link is the player's own start;
# - InstanceHandoffServer/Client: the single-instance handoff (a second start gives its link to the running game
#   over 127.0.0.1 and quits).
# The download itself (libcurl) is EndOnline's HttpFileDownload; the engine side is Common/MapLinks.
include(${CMAKE_CURRENT_LIST_DIR}/../../../../cmake/end_map_sha256.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../../../cmake/nlohmann_json.cmake)
add_library(end_links STATIC
    src/map_name_rules.cpp
    src/map_link_parser.cpp
    src/map_manifest_parser.cpp
    src/map_file_checker.cpp
    src/map_site.cpp
    src/loopback_sockets.cpp
    src/instance_handoff_server.cpp
    src/instance_handoff_client.cpp
    src/map_link_start_command.cpp
)
target_include_directories(end_links PUBLIC include PRIVATE src)
target_include_directories(end_links BEFORE PRIVATE ${END_NLOHMANN_JSON_INCLUDE_DIR})
target_link_libraries(end_links PRIVATE end_map_sha256)
target_compile_features(end_links PUBLIC cxx_std_20)
if(WIN32)
    target_link_libraries(end_links PRIVATE ws2_32)
endif()
if(MSVC)
    target_compile_options(end_links PRIVATE /W4 /utf-8)
else()
    target_compile_options(end_links PRIVATE -Wall -Wextra)
endif()
