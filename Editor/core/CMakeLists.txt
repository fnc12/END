# END editor core: headless C++20 library with the editor logic up to the view-model layer.
# Native clients (macOS Swift first; later C# on Windows, gtkmm on Linux) link it.
# Core -> client: a shared SQLite file (WAL), the core is the only writer.
# Client -> core: command strings through the C ABI in include/end_editor/editor_core_c.h.
# It does not link the game engine and needs no vcpkg.
cmake_minimum_required(VERSION 3.25)
project(end_editor_core VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(END_EDITOR_BUILD_CLI "Build the headless command line harness" ON)
option(END_EDITOR_BUILD_TESTS "Build the unit tests" ON)

include(FetchContent)

# sqlite_orm: header only, pinned once for the editor and the EndMap library (cmake/sqlite_orm.cmake).
include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/sqlite_orm.cmake)

# nlohmann/json: header only, pinned once (cmake/nlohmann_json.cmake); the agent server's JSON.
include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/nlohmann_json.cmake)

# SQLite: the project's one pinned amalgamation (cmake/sqlite.cmake), on every platform; never the
# system library. The macOS client links the same static library and includes its sqlite3.h (both
# copied below to a known path); on Windows the same build is also a DLL (end_sqlite3.dll) that the
# WPF client loads for its read-only connection.
include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/sqlite.cmake)
set_target_properties(end_sqlite3 PROPERTIES ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
configure_file(${END_SQLITE_SOURCE_DIR}/sqlite3.h ${CMAKE_BINARY_DIR}/include/sqlite3.h COPYONLY)
if(WIN32)
    end_sqlite_add_shared_library(end_sqlite3_shared end_sqlite3)
endif()

# libhv: the event loop of the local agent server (src/agent/agent_server.cpp). No thread of its own: the
# core advances the loop without waiting in each end_editor_update(). Only libhv's C core is built
# (base, event, util; no C++ layer, HTTP library or examples; its ssl/ glue for the system's own TLS
# is part of that core and links Security.framework on macOS, but nothing uses TLS). The options
# are plain variables its option() calls take (it sets CMP0077).
set(BUILD_SHARED OFF)
set(BUILD_STATIC ON)
set(BUILD_EXAMPLES OFF)
set(BUILD_UNITTEST OFF)
set(WITH_EVPP OFF)
set(WITH_HTTP OFF)
set(WITH_HTTP_SERVER OFF)
set(WITH_HTTP_CLIENT OFF)
set(WITH_MQTT OFF)
set(WITH_PROTOCOL OFF)
# Windows: no install rules (libhv's name the PDB of its shared library, which is not built, and
# CMake cannot generate them); the editor installs nothing.
if(WIN32)
    set(CMAKE_SKIP_INSTALL_RULES ON)
endif()
FetchContent_Declare(libhv
    URL https://github.com/ithewei/libhv/archive/refs/tags/v1.3.4.tar.gz
    URL_HASH SHA256=f0a9a197f90da55cc3ff104f9c7a27cc927f117b6c18613c3292726068588e10
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(libhv)

add_library(end_editor_core STATIC
    src/big_archive.cpp
    src/ini_text.cpp
    src/ini_objects.cpp
    src/map_strings.cpp
    src/string_table.cpp
    src/game_catalog.cpp
    src/map_layer.cpp
    src/single_chunk_file.cpp
    src/scripts_import/scripts_file_reader.cpp
    src/scripts_import/script_chunk_translator.cpp
    src/scripts_import/sides_list_splicer.cpp
    src/scripts_import/scripts_importer.cpp
    src/game_files.cpp
    src/cameos/model_cameo_reader.cpp
    src/game_data.cpp
    src/compression.cpp
    src/data_chunk.cpp
    src/data_chunk_writer.cpp
    src/map_file.cpp
    src/terrain/cliff_rule.cpp
    src/terrain/integer_math.cpp
    src/terrain/shape_distance.cpp
    src/terrain/terrain_height_writer.cpp
    src/terrain/terrain_shape_parser.cpp
    src/terrain_atlas_builder.cpp
    src/terrain_chunk_builder.cpp
    src/textures/cliff_texture_mapper.cpp
    src/textures/paint_brush.cpp
    src/textures/texture_atlas_fit.cpp
    src/textures/texture_class_allocator.cpp
    src/textures/texture_command_parser.cpp
    src/textures/texture_editor.cpp
    src/textures/texture_filler.cpp
    src/textures/texture_help.cpp
    src/textures/texture_painter.cpp
    src/textures/texture_usage_meter.cpp
    src/textures/texture_usage_publisher.cpp
    src/textures/tile_optimizer.cpp
    src/passability/passability_command_parser.cpp
    src/passability/passability_editor.cpp
    src/passability/passability_help.cpp
    src/heights/brush_falloff.cpp
    src/heights/height_brush.cpp
    src/heights/height_command_parser.cpp
    src/heights/height_editor.cpp
    src/heights/height_help.cpp
    src/heights/height_shaper.cpp
    src/heights/terrain_ramp.cpp
    src/terrain/terrain_decoder.cpp
    src/terrain/terrain_block_copier.cpp
    src/terrain/terrain_publisher.cpp
    src/terrain/terrain_encoder.cpp
    src/terrain_ini.cpp
    src/map_scene.cpp
    src/map_document.cpp
    src/command_arguments.cpp
    src/command_argument_codec.cpp
    src/commands.cpp
    src/map_editor.cpp
    src/polygons/polygon_trigger_command_parser.cpp
    src/polygons/polygon_trigger_editor.cpp
    src/polygons/polygon_trigger_help.cpp
    src/water/water_command_parser.cpp
    src/water/water_editor.cpp
    src/water/water_locator.cpp
    src/water/water_tracer.cpp
    src/new_map/game_data_reader.cpp
    src/new_map/new_map_builder.cpp
    src/new_map/new_map_command_parser.cpp
    src/new_map/new_map_help.cpp
    src/new_map/new_map_size.cpp
    src/new_map/new_map_writer.cpp
    src/new_map/start_position_editor.cpp
    src/new_map/start_position_ring.cpp
    src/map_properties/editor_term_help.cpp
    src/map_properties/map_list_namer.cpp
    src/map_preview.cpp
    src/game_launch.cpp
    src/editor_core.cpp
    src/editor_core_agent.cpp
    src/editor_core_layer.cpp
    src/editor_core_polygons.cpp
    src/editor_core_properties.cpp
    src/editor_core_scripts.cpp
    src/editor_core_end_map.cpp
    src/map_animation_folder.cpp
    src/editor_core_new_map.cpp
    src/editor_core_terrain.cpp
    src/editor_core_textures.cpp
    src/editor_core_c.cpp
    src/agent/request_parser.cpp
    src/agent/agent_server.cpp
    src/agent/agent_loop.c
    src/agent/agent_router.cpp
    src/agent/agent_service.cpp
    src/agent/base64_encoder.cpp
    src/agent/json/cameo_json.cpp
    src/agent/json/json_text.cpp
    src/agent/json/state_json.cpp
    src/agent/json/map_object_json.cpp
    src/agent/json/player_json.cpp
    src/agent/json/polygon_trigger_json.cpp
    src/agent/json/map_properties_json.cpp
    src/agent/json/map_slot_rules_json.cpp
    src/agent/json/layer_json.cpp
    src/agent/json/catalog_json.cpp
    src/agent/json/script_json.cpp
    src/agent/json/trigger_json.cpp
    src/agent/json/terrain_json.cpp
    src/agent/json/trigger_function_json.cpp
    src/agent/json/answer_json.cpp
    src/agent/readers/store_state_reader.cpp
    src/agent/readers/store_map_reader.cpp
    src/agent/readers/store_catalog_reader.cpp
    src/agent/readers/store_script_reader.cpp
    src/agent/readers/store_trigger_reader.cpp
    src/agent/readers/store_terrain_reader.cpp
    src/script_templates.cpp
    src/map_scripts.cpp
    src/pinned_sqlite.cpp
    src/triggers/path_parser.cpp
    src/triggers/line_parser.cpp
    src/triggers/line_printer.cpp
    src/triggers/trigger_command_parser.cpp
    src/triggers/trigger_lines.cpp
    src/triggers/argument_finder.cpp
    src/triggers/reference_renamer.cpp
    src/triggers/trigger_editor.cpp
    src/triggers/predefined_defaults.cpp
    src/triggers/map_triggers.cpp
    src/triggers/phrase_builder.cpp
    src/triggers/engine_term_help.cpp
    src/triggers/trigger_publisher.cpp
    src/triggers/map_predefined_defaults.cpp
    src/triggers/editor_map_names.cpp
    src/editor_core_triggers.cpp
    src/map_audio/map_audio_command_parser.cpp
    src/map_audio/map_audio_editor.cpp
    src/slot_rules/map_slot_column_names.cpp
    src/slot_rules/slot_rules_command_parser.cpp
    src/slot_rules/slot_rules_editor.cpp
    src/slot_rules/slot_start_position_check.cpp
    src/slot_rules/slot_rules_check.cpp
    src/editor_core_slot_rules.cpp
    src/editor_core_map_audio.cpp
    src/play/trigger_error_line_parser.cpp
    src/play/play_log_reader.cpp
    src/editor_core_play_errors.cpp
)
# The END trigger model, shared with the engine later (Core/Libraries/Source/EndTriggers).
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Libraries/Source/EndTriggers ${CMAKE_CURRENT_BINARY_DIR}/end_triggers)
target_link_libraries(end_editor_core PUBLIC end_triggers)
# The END map file (.endmap) and the EA map converter, shared with the engine later
# (Core/Libraries/Source/EndMap). After sqlite.cmake: it links end_sqlite3.
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Libraries/Source/EndMap ${CMAKE_CURRENT_BINARY_DIR}/end_map)
target_link_libraries(end_editor_core PUBLIC end_map)
# The game's models (W3D, textures, the model loader, the cameo renderer), shared with the engine
# (Core/Libraries/Source/EndModel).
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Libraries/Source/EndModel ${CMAKE_CURRENT_BINARY_DIR}/end_model)
target_link_libraries(end_editor_core PUBLIC end_model)
set_target_properties(end_model PROPERTIES ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
# The Swift client links it next to the core (Editor/macos/build.sh).
set_target_properties(end_map PROPERTIES ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
set_target_properties(end_triggers PROPERTIES ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)
# agent_loop.c reaches into libhv's loop struct (event/hevent.h, not an installed header).
set_source_files_properties(src/agent/agent_loop.c PROPERTIES INCLUDE_DIRECTORIES
    "${libhv_SOURCE_DIR};${libhv_SOURCE_DIR}/base;${libhv_SOURCE_DIR}/event;${libhv_SOURCE_DIR}/ssl")
target_include_directories(end_editor_core
    PUBLIC include
    PRIVATE src)
# Plain -I, not SYSTEM: Apple clang searches /usr/local/include before -isystem paths, so a
# sqlite_orm installed there would silently replace the pinned one.
target_include_directories(end_editor_core BEFORE PRIVATE ${END_SQLITE_ORM_INCLUDE_DIR} ${END_NLOHMANN_JSON_INCLUDE_DIR})
target_link_libraries(end_editor_core PUBLIC end_sqlite3 hv_static)
# zlib unpacks the rare "ZL" compressed maps (one of the 150 maps of the archives). The system's
# (always on macOS and Linux); where there is none (Windows) its sources are built.
find_package(ZLIB)
if(ZLIB_FOUND)
    target_link_libraries(end_editor_core PUBLIC ZLIB::ZLIB)
else()
    FetchContent_Declare(zlib_source
        URL https://github.com/madler/zlib/releases/download/v1.3.1/zlib-1.3.1.tar.gz
        URL_HASH SHA256=9a93b2b7dfdac77ceba5a558a580e74667dd6fede4585b91eefb60f03b72df23
        SOURCE_SUBDIR do-not-build
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(zlib_source)
    set(END_EDITOR_ZLIB_SOURCES adler32 compress crc32 deflate gzclose gzlib gzread gzwrite infback inffast inflate
        inftrees trees uncompr zutil)
    list(TRANSFORM END_EDITOR_ZLIB_SOURCES PREPEND ${zlib_source_SOURCE_DIR}/)
    list(TRANSFORM END_EDITOR_ZLIB_SOURCES APPEND .c)
    add_library(end_editor_zlib STATIC ${END_EDITOR_ZLIB_SOURCES})
    target_include_directories(end_editor_zlib PUBLIC ${zlib_source_SOURCE_DIR})
    if(MSVC)
        target_compile_definitions(end_editor_zlib PRIVATE _CRT_SECURE_NO_DEPRECATE _CRT_NONSTDC_NO_DEPRECATE)
    endif()
    target_link_libraries(end_editor_core PUBLIC end_editor_zlib)
endif()
target_compile_definitions(end_editor_core PRIVATE END_EDITOR_HAS_ZLIB=1)
if(MSVC)
    target_compile_options(end_editor_core PRIVATE /W4 /utf-8 /bigobj)  # the store's sqlite_orm types: many sections
else()
    target_compile_options(end_editor_core PRIVATE -Wall -Wextra)
    # The cliff texture coordinates are floats worked out like WorldBuilder's: no fused multiply-add, so the
    # same command gives the same map bytes on every platform (arm64 compilers contract a * b + c otherwise;
    # MSVC does not by default).
    set_source_files_properties(src/textures/cliff_texture_mapper.cpp PROPERTIES COMPILE_OPTIONS -ffp-contract=off)
endif()
# The Swift client links the static library directly; keep it at a known path.
set_target_properties(end_editor_core PROPERTIES ARCHIVE_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/lib)

# Windows: the C ABI as a DLL (end_editor_core_c.dll) for the C# client, which calls it through
# P/Invoke. Only the functions of editor_core_c.h are exported (src/end_editor_core_c.def). Paths
# cross the ABI as UTF-8, so the host process runs with the UTF-8 code page (src/utf8.manifest;
# the C# client's app.manifest says the same).
if(WIN32)
    add_library(end_editor_core_c SHARED src/end_editor_core_c.def)
    target_link_libraries(end_editor_core_c PRIVATE end_editor_core)
    # The client ships the pinned SQLite DLL next to the core's: build them together.
    add_dependencies(end_editor_core_c end_sqlite3_shared)
    set_target_properties(end_editor_core_c PROPERTIES LINKER_LANGUAGE CXX)
    set(END_EDITOR_MANIFEST src/utf8.manifest)
endif()

if(END_EDITOR_BUILD_CLI)
    add_executable(end-editor-cli cli/main.cpp tools/script_template_source.cpp tools/end_map_maker.cpp tools/cameo_maker.cpp tools/map_preview_maker.cpp ${END_EDITOR_MANIFEST})
    target_link_libraries(end-editor-cli PRIVATE end_editor_core)
    # The round-trip check reads the original map bytes with the core's own file and unpacking code.
    target_include_directories(end-editor-cli PRIVATE src tools)
    # --script-templates writes the generated tables into the sources.
    target_compile_definitions(end-editor-cli PRIVATE END_EDITOR_CORE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src")
    target_include_directories(end-editor-cli BEFORE PRIVATE ${END_SQLITE_ORM_INCLUDE_DIR})
    if(MSVC)
        target_compile_options(end-editor-cli PRIVATE /utf-8 /bigobj)
    endif()
endif()

if(END_EDITOR_BUILD_TESTS)
    enable_testing()
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.8.0
        GIT_SHALLOW TRUE
        FIND_PACKAGE_ARGS 3 CONFIG)
    FetchContent_MakeAvailable(Catch2)
    add_executable(end_editor_tests tests/big_archive_tests.cpp tests/ini_objects_tests.cpp tests/editor_core_tests.cpp
        tests/model_tests.cpp tests/cameo_tests.cpp tests/map_tests.cpp tests/map_edit_tests.cpp
        tests/map_flow_tests.cpp tests/command_tests.cpp tests/game_launch_tests.cpp tests/agent_server_tests.cpp tests/agent_json_tests.cpp
        tests/agent_router_tests.cpp tests/map_layer_tests.cpp
        tests/map_scripts_tests.cpp tests/end_triggers_text_tests.cpp tests/end_triggers_highlight_tests.cpp tests/end_triggers_check_tests.cpp tests/pinned_sqlite_tests.cpp
        tests/end_map_file_tests.cpp tests/end_map_animation_tests.cpp tests/end_map_audio_tests.cpp tests/map_audio_tests.cpp tests/map_audio_flow_tests.cpp tests/end_map_string_tests.cpp tests/temporary_folder.cpp tests/end_map_converter_tests.cpp tests/end_map_slot_rules_tests.cpp tests/end_map_slot_rules_cache_text_tests.cpp tests/editor_triggers_tests.cpp
        tests/end_triggers_machine_tests.cpp tests/end_triggers_position_tests.cpp tests/end_triggers_fixed_tests.cpp tests/end_triggers_saved_process_tests.cpp tests/end_triggers_save_migration_tests.cpp tests/end_triggers_fixtures.cpp tests/end_triggers_engine_functions_mock.cpp tests/play_trigger_errors_tests.cpp
        tests/map_properties_tests.cpp tests/map_slot_rules_flow_tests.cpp tests/slot_rules_tests.cpp tests/scripts_import_tests.cpp tests/terrain_tests.cpp tests/heights_tests.cpp tests/textures_tests.cpp tests/passability_tests.cpp tests/water_tests.cpp tests/new_map_tests.cpp
        tools/script_template_source.cpp
        ${END_EDITOR_MANIFEST})
    # The EndMap tests edit files the way hostile ones are made, with the library's own schema (src/schema.h).
    target_include_directories(end_editor_tests PRIVATE src tools ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Libraries/Source/EndMap/src)
    # The script templates test compares the core's tables with the engine's source when this
    # checkout has it (Editor/ copied alone: the test says it skipped).
    target_compile_definitions(end_editor_tests PRIVATE
        END_EDITOR_CORE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/src"
        END_EDITOR_REPOSITORY_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
    target_include_directories(end_editor_tests BEFORE PRIVATE ${END_SQLITE_ORM_INCLUDE_DIR} ${END_NLOHMANN_JSON_INCLUDE_DIR})
    target_link_libraries(end_editor_tests PRIVATE end_editor_core Catch2::Catch2WithMain)
    if(MSVC)
        # The tests' text (map and folder names) is UTF-8 like the core's.
        target_compile_options(end_editor_tests PRIVATE /utf-8 /bigobj)
    endif()
    if(WIN32)
        # A stand-in for the game app (Play tests): records what it got, runs a child, quits
        # when its window is closed (tests/fake_game.cpp). On macOS and Linux a shell script is.
        add_executable(end_editor_fake_game WIN32 tests/fake_game.cpp ${END_EDITOR_MANIFEST})
        target_link_libraries(end_editor_fake_game PRIVATE shell32)
        add_dependencies(end_editor_tests end_editor_fake_game)
        target_compile_definitions(end_editor_tests PRIVATE END_EDITOR_FAKE_GAME="$<TARGET_FILE:end_editor_fake_game>")
    endif()
    add_test(NAME end_editor_tests COMMAND end_editor_tests WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endif()
