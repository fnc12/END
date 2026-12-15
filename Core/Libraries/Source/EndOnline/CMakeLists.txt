# EndOnline: the game's side of the END relay (the online lobby: the LAN lobby and game over a WebSocket
# to our server, with virtual addresses). Plain C++20 with no engine headers, like EndMap and
# ReplayTraceStore. The wire format is the END server's docs/protocol.md (a private repository).
# - end_online_protocol: the messages (ClientFrameWriter, ServerMessageParser) and the sign-in's parts
#   that need no libcurl (PKCE, the server's addresses, the loopback listener, the token answer, the
#   refresh token file); unit tested in Tests/Catch2. SHA-256 from EndMap (cmake/end_map_sha256.cmake),
#   JSON from the pinned nlohmann/json (cmake/nlohmann_json.cmake).
# - end_online: RelayConnection, the WebSocket through libcurl (vcpkg's, with WebSocket support), and
#   the sign-in's HTTP requests and flow (SignInFlow, SignOut); the engine's OnlineRelay and
#   OnlineConnectDialog use it. The bot sign-in's links, answers and poll timing are in
#   end_online_protocol (tested without a network), so is the headless sign-in's plan (HeadlessSignInPlan, the
#   bot host's -lanTestSignIn).
# - The update check's parts (the engine's Common/UpdateCheck.h): latest.json (LatestReleaseParser), Semantic
#   Versioning (ReleaseVersionParser, ReleaseVersionComparator), UpdateAvailability and the User-Agent
#   (UpdateCheckUserAgent) are in end_online_protocol, unit tested; the download is end_online's HttpFileDownload.
include(${CMAKE_CURRENT_LIST_DIR}/../../../../cmake/end_map_sha256.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../../../cmake/nlohmann_json.cmake)
add_library(end_online_protocol STATIC
    src/big_endian_reader.cpp
    src/big_endian_writer.cpp
    src/client_frame_writer.cpp
    src/server_message_parser.cpp
    src/secure_random_source.cpp
    src/base64_url_encoder.cpp
    src/pkce_generator.cpp
    src/url_encoder.cpp
    src/sign_in_endpoints.cpp
    src/loopback_request_parser.cpp
    src/loopback_listener.cpp
    src/token_response_parser.cpp
    src/sign_in_store.cpp
    src/telegram_bot_links.cpp
    src/bot_sign_in_answers.cpp
    src/sign_in_provider_answers.cpp
    src/poll_schedule.cpp
    src/rate_bucket.cpp
    src/relay_send_pacer.cpp
    src/headless_sign_in_plan.cpp
    src/game_report_builder.cpp
    src/release_version_parser.cpp
    src/release_version_comparator.cpp
    src/latest_release_parser.cpp
    src/update_availability.cpp
    src/update_check_user_agent.cpp
)
target_include_directories(end_online_protocol PUBLIC include PRIVATE src)
target_include_directories(end_online_protocol BEFORE PUBLIC ${END_NLOHMANN_JSON_INCLUDE_DIR})
target_link_libraries(end_online_protocol PRIVATE end_map_sha256)
target_compile_features(end_online_protocol PUBLIC cxx_std_20)
if(WIN32)
    target_link_libraries(end_online_protocol PRIVATE ws2_32)
endif()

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
    add_library(end_online STATIC
        src/curl_defaults.cpp
        src/relay_connection.cpp
        src/http_json_request.cpp
        src/http_file_download.cpp
        src/sign_in_flow.cpp
        src/sign_out.cpp)
    target_include_directories(end_online PUBLIC include PRIVATE src)
    find_package(Threads REQUIRED)
    target_link_libraries(end_online PUBLIC end_online_protocol PRIVATE CURL::libcurl Threads::Threads)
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
