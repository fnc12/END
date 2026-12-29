# EndMap: the END map file, `.endmap` (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 7): its schema in
# sqlite_orm, the canonical writer, the hardened reader of untrusted files from memory, the canonical
# content digest (the engine's CRC, the canonical size, SHA-256), map.str read the engine's way, and
# the EA map converter. Plain C++20 with no engine headers; it links only the project's pinned SQLite
# (cmake/sqlite.cmake) and uses the pinned sqlite_orm (cmake/sqlite_orm.cmake), so the editor core
# uses it now and the engine can later. The editor core adds it by path (Editor/core/CMakeLists.txt);
# its tests are in the editor core's suite (Editor/core/tests/end_map_*_tests.cpp). One type per
# header: include/end_map/ is the public API (no sqlite_orm in it), src/*.h the parts only the
# library uses.
include(${CMAKE_CURRENT_LIST_DIR}/../../../../cmake/sqlite.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../../../cmake/sqlite_orm.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../../../cmake/end_map_sha256.cmake)

add_library(end_map STATIC
    src/engine_crc.cpp
    src/content_digest.cpp
    src/digest_sink.cpp
    src/content_digester.cpp
    src/utf8_text.cpp
    src/content_checker.cpp
    src/end_map_writer.cpp
    src/file_header_checker.cpp
    src/end_map_reader.cpp
    src/map_string_reader.cpp
    src/map_string_file.cpp
    src/ea_map_converter.cpp
    src/ea_map_cache_key.cpp
    src/format_version_probe.cpp
    src/format_version_rule.cpp
    src/map_animation_files.cpp
    src/map_asset_file_name.cpp
    src/map_audio_file_checker.cpp
    src/map_audio_file_name.cpp
    src/map_audio_files.cpp
    src/minimum_end_version_column.cpp
    src/database_image.cpp
    src/w3d_animation_file_checker.cpp
    src/slot_rules_checker.cpp
    src/slot_rules_cache_text.cpp
    src/object_contents_parser.cpp
    src/victory_rule.cpp
    src/general_powers_rule.cpp
    src/radar_rule.cpp
)
target_include_directories(end_map PUBLIC include PRIVATE src)
target_include_directories(end_map BEFORE PRIVATE ${END_SQLITE_ORM_INCLUDE_DIR})
target_link_libraries(end_map PUBLIC end_sqlite3 end_map_sha256)
target_compile_features(end_map PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(end_map PRIVATE /W4 /utf-8 /bigobj)
else()
    target_compile_options(end_map PRIVATE -Wall -Wextra)
endif()
