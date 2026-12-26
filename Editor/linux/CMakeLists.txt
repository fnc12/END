# END Editor for Linux: a native gtkmm-4 client of the editor core (../core), like the macOS (SwiftUI) and Windows
# (WPF) clients. It links the core's static library and its C ABI, reads the core's SQLite store with its own
# read-only connection through sqlite_orm (the core's storage.h) on the project's pinned SQLite, and draws the map
# with OpenGL 3.3 in a GtkGLArea. Never Qt.
#
#   cmake -S Editor/linux -B build/editor-linux -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build build/editor-linux
#   ctest --test-dir build/editor-linux --output-on-failure
cmake_minimum_required(VERSION 3.25)
project(end_editor_linux VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(END_EDITOR_LINUX_TESTS "Build the Linux client's tests" ON)
option(END_EDITOR_LINUX_CORE_TESTS "Build the core's own tests too" OFF)

# The core (and through it the pinned SQLite, sqlite_orm, nlohmann/json and libhv).
set(END_EDITOR_BUILD_TESTS ${END_EDITOR_LINUX_CORE_TESTS} CACHE BOOL "" FORCE)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../core ${CMAKE_CURRENT_BINARY_DIR}/core)

find_package(PkgConfig REQUIRED)
pkg_check_modules(GTKMM REQUIRED IMPORTED_TARGET gtkmm-4.0)
pkg_check_modules(EPOXY REQUIRED IMPORTED_TARGET epoxy)
find_package(glm CONFIG REQUIRED)

# Everything but main(): the tests link it too.
add_library(end_editor_client STATIC
    src/core/command_text.cpp
    src/core/core_library.cpp
    src/core/core_queue.cpp
    src/core/number_text.cpp
    src/core/store_changes.cpp
    src/core/store_reader.cpp
    src/model/change_set.cpp
    src/model/editor_model.cpp
    src/model/game_folders.cpp
    src/model/map_polygon_trigger.cpp
    src/model/map_scene.cpp
    src/model/map_scripts.cpp
    src/model/new_map_sizes.cpp
    src/model/map_trigger_line.cpp
    src/model/preview_model.cpp
    src/model/settings.cpp
    src/model/side_choices.cpp
    src/model/tool_kinds.cpp
    src/render/gl_buffer.cpp
    src/render/gl_program.cpp
    src/render/gl_texture.cpp
    src/render/gpu_mesh.cpp
    src/render/gpu_uploader.cpp
    src/render/uploaded_models.cpp
    src/render/uploaded_scene.cpp
    src/render/map_camera.cpp
    src/render/map_renderer.cpp
    src/render/preview_camera.cpp
    src/render/preview_playback.cpp
    src/render/preview_renderer.cpp
    src/theme/system_color_scheme.cpp
    src/views/argument_dialog.cpp
    src/views/button_choice_dialog.cpp
    src/views/choice_drop_down.cpp
    src/views/commit_entry.cpp
    src/views/help_mark.cpp
    src/views/inspector.cpp
    src/views/main_window.cpp
    src/views/map_properties_dialog.cpp
    src/views/map_object_panel.cpp
    src/views/map_screen.cpp
    src/views/map_side_filter.cpp
    src/views/map_slot_rule_row.cpp
    src/views/map_slot_rules_section.cpp
    src/views/model_preview.cpp
    src/views/name_prompt.cpp
    src/views/map_view.cpp
    src/views/new_map_dialog.cpp
    src/views/new_line_dialog.cpp
    src/views/object_choice_dialog.cpp
    src/views/object_for_side_choice.cpp
    src/views/object_list_item.cpp
    src/views/object_picker.cpp
    src/views/objects_screen.cpp
    src/views/placement_bar.cpp
    src/views/play_check.cpp
    src/views/play_settings_view.cpp
    src/views/polygon_trigger_panel.cpp
    src/views/save_map_dialog.cpp
    src/views/screenshot_run.cpp
    src/views/scripts_panel.cpp
    src/views/segmented_choice.cpp
    src/views/texture_palette.cpp
    src/views/texture_swatch.cpp
    src/views/ui_check.cpp
    src/views/trigger_name_dialog.cpp
    src/views/trigger_section_icon.cpp
    src/views/trigger_text_highlighter.cpp
    src/views/triggers_panel.cpp
    src/views/variables_dialog.cpp
    src/views/window_screenshot.cpp
)
target_include_directories(end_editor_client PUBLIC src)
# The store's row types and sqlite_orm storage (the core's storage.h), read-only from the client.
target_include_directories(end_editor_client BEFORE PUBLIC ${END_SQLITE_ORM_INCLUDE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/../core/src)
target_link_libraries(end_editor_client PUBLIC end_editor_core end_sqlite3 PkgConfig::GTKMM PkgConfig::EPOXY glm::glm)
target_compile_options(end_editor_client PRIVATE -Wall -Wextra)

add_executable(end-editor src/main.cpp)
target_link_libraries(end-editor PRIVATE end_editor_client)
install(TARGETS end-editor RUNTIME DESTINATION bin)

if(END_EDITOR_LINUX_TESTS)
    enable_testing()
    include(FetchContent)
    if(NOT TARGET Catch2::Catch2WithMain)
        FetchContent_Declare(Catch2
            GIT_REPOSITORY https://github.com/catchorg/Catch2.git
            GIT_TAG v3.8.0
            GIT_SHALLOW TRUE
            FIND_PACKAGE_ARGS 3 CONFIG)
        FetchContent_MakeAvailable(Catch2)
    endif()
    add_executable(end_editor_linux_tests
        tests/command_text_tests.cpp
        tests/number_text_tests.cpp
        tests/change_set_tests.cpp
        tests/map_scene_tests.cpp
        tests/map_camera_tests.cpp
        tests/game_folders_tests.cpp
        tests/editor_model_tests.cpp
        tests/new_map_sizes_tests.cpp
        tests/triggers_model_tests.cpp
        tests/trigger_tokens_tests.cpp
        tests/preview_tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../core/tests/temporary_folder.cpp
    )
    # The core tests' fixtures: small .big archives and maps made in memory, no game data.
    target_include_directories(end_editor_linux_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../core/tests)
    target_link_libraries(end_editor_linux_tests PRIVATE end_editor_client Catch2::Catch2WithMain)
    target_compile_definitions(end_editor_linux_tests PRIVATE END_EDITOR_REPOSITORY_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../..")
    add_test(NAME end_editor_linux_tests COMMAND end_editor_linux_tests WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
endif()
