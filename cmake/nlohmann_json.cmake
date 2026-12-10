# nlohmann/json, the editor core's JSON (the agent server's answers: Editor/core/src/agent/json/).
# Header only, pinned to one release. Only the release's two single-header assets are downloaded
# (json.hpp, and json_fwd.hpp for headers that only name the types), never the repository or its
# source archive: both are large and not needed.
#
# Use: include(<repository>/cmake/nlohmann_json.cmake), then
#     target_include_directories(<target> BEFORE PRIVATE ${END_NLOHMANN_JSON_INCLUDE_DIR})
# and #include <nlohmann/json.hpp> in .cpp files, <nlohmann/json_fwd.hpp> in headers.
# Plain -I, not SYSTEM: Apple clang searches /usr/local/include before -isystem paths, so a
# nlohmann/json installed there would silently replace the pinned one.
# GeneralsX @build fnc12 09/12/2026 The include folder is set before the guard: a second library in another directory
# (EndLinks next to EndOnline) gets the variable too, while the download runs once.
set(END_NLOHMANN_JSON_INCLUDE_DIR ${CMAKE_BINARY_DIR}/_deps/nlohmann_json-3.12.0/include)
include_guard(GLOBAL)

# v3.12.0 (2025-04-11). json.hpp's SHA-256 is the one the release notes give; json_fwd.hpp's was
# checked against single_include/nlohmann/json_fwd.hpp at the v3.12.0 tag.
set(END_NLOHMANN_JSON_VERSION 3.12.0)
set(END_NLOHMANN_JSON_FILES json.hpp json_fwd.hpp)
set(END_NLOHMANN_JSON_HASHES
    aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63
    fb6aa70cbece087f37ab4685c182b287c53be54f785f981b9db9d30d2d028b37)

if(NOT END_NLOHMANN_JSON_INCLUDE_DIR STREQUAL "${CMAKE_BINARY_DIR}/_deps/nlohmann_json-${END_NLOHMANN_JSON_VERSION}/include")
    message(FATAL_ERROR "nlohmann_json.cmake: the folder above the guard names another version")
endif()
foreach(end_nlohmann_json_file end_nlohmann_json_hash IN ZIP_LISTS END_NLOHMANN_JSON_FILES END_NLOHMANN_JSON_HASHES)
    set(end_nlohmann_json_path ${END_NLOHMANN_JSON_INCLUDE_DIR}/nlohmann/${end_nlohmann_json_file})
    # Downloaded once per build folder; a file that does not match (cut off, changed) is fetched again.
    set(end_nlohmann_json_have "")
    if(EXISTS ${end_nlohmann_json_path})
        file(SHA256 ${end_nlohmann_json_path} end_nlohmann_json_have)
    endif()
    # GeneralsX @build fnc12 10/12/2026 END_NLOHMANN_JSON_SOURCE_DIR: a folder that already holds the two headers (the
    # Flatpak build has no network; flatpak/*.yml downloads them as sources with these hashes).
    if(NOT end_nlohmann_json_have STREQUAL end_nlohmann_json_hash AND DEFINED END_NLOHMANN_JSON_SOURCE_DIR
        AND EXISTS ${END_NLOHMANN_JSON_SOURCE_DIR}/${end_nlohmann_json_file})
        file(SHA256 ${END_NLOHMANN_JSON_SOURCE_DIR}/${end_nlohmann_json_file} end_nlohmann_json_have)
        if(end_nlohmann_json_have STREQUAL end_nlohmann_json_hash)
            file(COPY ${END_NLOHMANN_JSON_SOURCE_DIR}/${end_nlohmann_json_file} DESTINATION ${END_NLOHMANN_JSON_INCLUDE_DIR}/nlohmann)
        endif()
    endif()
    if(NOT end_nlohmann_json_have STREQUAL end_nlohmann_json_hash)
        file(DOWNLOAD
            https://github.com/nlohmann/json/releases/download/v${END_NLOHMANN_JSON_VERSION}/${end_nlohmann_json_file}
            ${end_nlohmann_json_path}
            EXPECTED_HASH SHA256=${end_nlohmann_json_hash}
            TLS_VERIFY ON
            STATUS end_nlohmann_json_status)
        list(GET end_nlohmann_json_status 0 end_nlohmann_json_code)
        if(NOT end_nlohmann_json_code EQUAL 0)
            file(REMOVE ${end_nlohmann_json_path})
            message(FATAL_ERROR "nlohmann/json ${END_NLOHMANN_JSON_VERSION}: cannot download ${end_nlohmann_json_file}: ${end_nlohmann_json_status}")
        endif()
    endif()
endforeach()
