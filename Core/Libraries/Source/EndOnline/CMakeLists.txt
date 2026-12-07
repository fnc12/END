# EndOnline: the game's side of the END relay (the online lobby: the LAN lobby and game over a WebSocket
# to our server, with virtual addresses). Plain C++20 with no engine headers, like EndMap and
# ReplayTraceStore. The wire format is the END server's docs/protocol.md (a private repository).
# - end_online_protocol: the messages (ClientFrameWriter, ServerMessageParser); no dependencies, unit
#   tested in Tests/Catch2.
# - end_online: RelayConnection, the WebSocket through libcurl (vcpkg's, with WebSocket support);
#   the engine's OnlineRelay (Core/GameEngine/Source/GameNetwork/OnlineRelay.cpp) uses it.
add_library(end_online_protocol STATIC
    src/big_endian_reader.cpp
    src/big_endian_writer.cpp
    src/client_frame_writer.cpp
    src/server_message_parser.cpp
)
target_include_directories(end_online_protocol PUBLIC include PRIVATE src)
target_compile_features(end_online_protocol PUBLIC cxx_std_20)

# Native desktop builds only for now (iOS later): libcurl comes from vcpkg (vcpkg.json, "websockets").
# END_ONLINE_PROTOCOL_ONLY: the unit tests need only the messages.
set(end_online_with_connection OFF)
if(NOT END_ONLINE_PROTOCOL_ONLY AND NOT EMSCRIPTEN AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
    if(NOT TARGET CURL::libcurl)
        find_package(CURL CONFIG QUIET)
    endif()
    if(TARGET CURL::libcurl)
        set(end_online_with_connection ON)
    endif()
endif()
if(end_online_with_connection)
    add_library(end_online STATIC src/relay_connection.cpp)
    target_include_directories(end_online PUBLIC include PRIVATE src)
    target_link_libraries(end_online PUBLIC end_online_protocol PRIVATE CURL::libcurl)
    target_compile_features(end_online PUBLIC cxx_std_20)
endif()

foreach(end_online_target end_online_protocol end_online)
    if(TARGET ${end_online_target})
        if(MSVC)
            target_compile_options(${end_online_target} PRIVATE /W4 /utf-8)
        else()
            target_compile_options(${end_online_target} PRIVATE -Wall -Wextra)
        endif()
    endif()
endforeach()
