# Unit tests (Catch2, same setup as sqlite_orm).
# Off by default: configure with -DGENERALSX_BUILD_TESTS=ON, then
#   cmake --build <build dir> --target unit_tests && ctest --test-dir <build dir> --output-on-failure
# Tests link only small engine libraries, never the whole game, and need no game data.
#
# The folder is also a project of its own (what CI uses): it builds only the libraries the tests
# need, without vcpkg, SDL3 or the game, in a minute on any platform:
#   cmake -S Tests/Catch2 -B build/unit-tests && cmake --build build/unit-tests && ctest --test-dir build/unit-tests
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    cmake_minimum_required(VERSION 3.25)
    project(generalsx_unit_tests LANGUAGES C CXX)
    set(CMAKE_CXX_STANDARD 17)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    enable_testing()

    set(GENERALSX_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)
    include(${GENERALSX_ROOT}/cmake/compilers.cmake)  # same compiler flags as the game
    include(FetchContent)
    include(${GENERALSX_ROOT}/cmake/lzhl.cmake)
    add_subdirectory(${GENERALSX_ROOT}/Dependencies/Precompiled precompiled)
    # The parts of Dependencies/CMakeLists.txt the utility library needs.
    add_library(depsi_always INTERFACE)
    target_link_libraries(depsi_always INTERFACE deps_precompiled)
    add_subdirectory(${GENERALSX_ROOT}/Dependencies/Utility utility)

    # The parts of Core/CMakeLists.txt the libraries below need.
    add_library(corei_libraries_include INTERFACE)
    target_include_directories(corei_libraries_include INTERFACE ${GENERALSX_ROOT}/Core/Libraries/Include)
    add_library(corei_always INTERFACE)
    target_link_libraries(corei_always INTERFACE deps_precompiled deps_utility corei_libraries_include)
    # The game force-includes its base types into every C++ file (core_libraries in
    # Core/Libraries/Source/Lib/CMakeLists.txt); the engine headers rely on it.
    target_include_directories(corei_always INTERFACE ${GENERALSX_ROOT}/Core/Libraries/Source/Lib/Include)
    if(MSVC)
        target_compile_options(corei_always INTERFACE "$<$<COMPILE_LANGUAGE:CXX>:/FIPrecompiled/BasePrecomp.h>")
    else()
        target_compile_options(corei_always INTERFACE "$<$<COMPILE_LANGUAGE:CXX>:SHELL:-include Precompiled/BasePrecomp.h>")
    endif()

    add_subdirectory(${GENERALSX_ROOT}/Core/Libraries/Source/Compression compression)
    if(WIN32)
        add_subdirectory(${GENERALSX_ROOT}/Core/Libraries/Source/UserDataFolder user_data_folder)
    endif()
endif()

include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.8.0
    GIT_SHALLOW TRUE
    # prefer find_package() over building from source
    FIND_PACKAGE_ARGS 3 CONFIG
)
FetchContent_MakeAvailable(Catch2)

add_executable(unit_tests
    compression_tests.cpp
    trackpad_gesture_tests.cpp
    start_position_owner_tests.cpp
    start_position_side_rule_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/StartPositionSideRule.cpp
    lan_adapter_order_tests.cpp
    user_data_path_tests.cpp
    end_online_protocol_tests.cpp
    # END online: the game report (0x06) and the server's features (0x88).
    end_online_game_report_tests.cpp
    # END online: the datagrams keep within the relay's limits (RelaySendPacer).
    end_online_relay_pacing_tests.cpp
    end_online_sign_in_tests.cpp
    # The update check: Semantic Versioning, latest.json, the User-Agent.
    end_online_update_check_tests.cpp
    # END online: the sign-in through the Telegram bot and the sign-in windows (with
    # Esc through EscapeRouting); standalone, no engine types.
    end_online_bot_sign_in_tests.cpp
    online_sign_in_windows_tests.cpp
    # END online: the bot host's headless sign-in (HeadlessSignInPlan) and its lobby
    # name (BotRoomName, standalone: no engine types).
    end_online_headless_sign_in_tests.cpp
    bot_room_name_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/BotRoomName.cpp
    # The bot pool's rooms (BotRoomConfiguration) and the host's slot settings
    # (LanTestSlotSettingParser), standalone: no engine types.
    bot_room_configuration_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/BotRoomConfiguration.cpp
    lan_test_slot_setting_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/LanTestSlotSetting.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/LanTestSlotSettingParser.cpp
    # Unknown game options keys are skipped (GameOptionsReader), so a newer host's
    # keys do not lock older clients out; standalone, no engine types.
    game_options_reader_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameNetwork/GameOptionsReader.cpp
    # The LAN lobby keeps END builds apart (EndLobbyBuild); the map lists' "needs a newer
    # END" text (EndMenuText is in end_menu_text_tests); standalone, no engine types.
    end_lobby_build_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameNetwork/EndLobbyBuild.cpp
    # Map links from the web: the link, map.json, the download's check, the
    # single-instance handoff (Core/Libraries/Source/EndLinks).
    end_links_tests.cpp
    # Map links: the command that opens them starts the game as the player does.
    map_link_start_command_tests.cpp
    # Map links: a link that starts the game skips the intro and the main menu;
    # a fresh install's resolution is the desktop's (standalone: no engine types).
    map_link_start_flow_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/MapLinkStartFlow.cpp
    default_resolution_choice_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/DefaultResolutionChoice.cpp
    # Changing the resolution: the menu's modes and the dialog's countdown
    # (standalone: no engine types).
    display_mode_filter_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/DisplayModeFilter.cpp
    resolution_confirmation_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/ResolutionConfirmation.cpp
    map_link_texts_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/MapLinkTexts.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/OnlineSignInWindows.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/OnlineSignInTexts.cpp
    # The sign-in windows: EA's message box sized to its words (standalone).
    message_box_fit_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/MessageBoxFit.cpp
    # The "Requires:" line names each alternative of an "or" prerequisite once
    # (standalone: no engine types).
    alternative_requirement_names_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/AlternativeRequirementNames.cpp
    # The control bar's build queue: the same unit in a row is one icon with its
    # count (standalone: no engine types).
    build_queue_stacking_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/BuildQueueStacking.cpp
    # A memory pool blob's free blocks, the never used ones untouched (header only).
    pool_blob_free_list_tests.cpp
    terrain_texture_size_tests.cpp
    # The terrain textures' width (standalone: no engine types).
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/TerrainTextureSize.cpp
    # The first player release: the END version and finding the player's Zero Hour
    # data (standalone: no engine types).
    end_version_tests.cpp
    game_data_locator_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/EndVersionText.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/GameDataLocator.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/ValveDataNode.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/ValveDataReader.cpp
    # The remembered Zero Hour folder and the "Where is Zero Hour?" dialog's logic
    # (standalone: no engine types, a fake system and a fake dialog).
    game_data_startup_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/GameDataFolderCheck.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/GameDataPathText.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/GameDataPromptTexts.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/GameDataSettings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/GameDataStartupFlow.cpp
    # Downloading Zero Hour from the player's Steam account: DepotDownloader's commands
    # and output (standalone: no engine types, no tool run).
    depot_downloader_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/DepotDownloaderCommands.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/DepotDownloaderOutputReader.cpp
    # What Esc acts on in a game and in the shell (standalone: no engine types).
    escape_routing_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/EscapeRouting.cpp
    # Esc skips a campaign mission's cinematic (standalone: no engine types).
    cinematic_skip_tests.cpp
    CinematicSceneMock.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/CinematicSkip.cpp
    # END's main menu buttons in capitals (standalone: no engine types).
    end_menu_text_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/EndMenuText.cpp
    # The map dialog: its tabs and its places (standalone: no engine types).
    map_list_tabs_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/MapListTabs.cpp
    # The END Editor's Play test copy, which the map dialogs do not list (standalone: no engine types).
    editor_test_map_path_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/EditorTestMapPath.cpp
    scratch_pad_map_files_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/ScratchPadMapFiles.cpp
    map_select_dialog_layout_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/MapSelectDialogLayout.cpp
    # The map dialog's text under the preview and its sharper preview (standalone).
    map_info_text_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/MapInfoText.cpp
    map_preview_upscaler_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/MapPreviewUpscaler.cpp
    # The Options menu's GENERALSX OPTIONS button (standalone: no engine types).
    options_menu_generalsx_button_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/OptionsMenuGeneralsXButton.cpp
    # The camera higher than EA's: the Options menu's slider, its place next to the scroll speed, the
    # map's limit and the faster scrolling (standalone: no engine types).
    options_menu_camera_height_layout_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/OptionsMenuCameraHeightLayout.cpp
    camera_height_percent_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/CameraHeightPercent.cpp
    camera_zoom_out_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/CameraZoomOut.cpp
    # The pathfinder's answers of checkForMovement within one search (standalone:
    # only the engine's base types).
    movement_check_cache_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameLogic/AI/Pathfinder/MovementCheckCache.cpp
    # The open list's cost index, the line walks' cell cache and the footprint
    # cell counts of a path search (standalone: only the engine's base types).
    open_list_cost_index_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameLogic/AI/Pathfinder/OpenListCostIndex.cpp
    line_walk_cell_cache_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameLogic/AI/Pathfinder/LineWalkCellCache.cpp
    footprint_cell_counts_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameLogic/AI/Pathfinder/FootprintCellCounts.cpp
    # Each water cell's distance to the shore, the ships' clearance (standalone).
    shore_distances_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameLogic/AI/Pathfinder/ShoreDistances.cpp
    # -testMapAgent's order lines and what it shows of a health bar (standalone).
    test_map_agent_order_parser_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/TestMapAgentOrder.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/TestMapAgentOrderParser.cpp
    health_bar_band_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/Common/HealthBarBand.cpp
    # The old TV's switch-off that closes the game: its timing and its star (standalone).
    crt_power_off_tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/CrtPowerOffCurve.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Source/GameClient/CrtPowerOffStar.cpp
)
target_compile_definitions(unit_tests PRIVATE END_VERSION_FILE="${CMAKE_CURRENT_SOURCE_DIR}/../../end-version.txt")

# Windows: user data paths outside ASCII (user_data_path_tests.cpp). The
# test program embeds the game's own manifest, so it runs with the code page the game runs with, and checks
# the narrow file functions and SQLite (the project's pinned one) against wide paths.
if(WIN32)
    include(${CMAKE_CURRENT_SOURCE_DIR}/../../cmake/sqlite.cmake)
    target_link_libraries(unit_tests PRIVATE core_user_data_folder end_sqlite3)
    if(MSVC)
        target_sources(unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../GeneralsMD/Code/Main/app.manifest)
    endif()
endif()

# TrackpadGesture.h is header-only and standalone.
target_include_directories(unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/GameEngine/Include)
# The END map file's header-only constants (end_map/editor_test_map.h for EditorTestMapPath).
target_include_directories(unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Libraries/Source/EndMap/include)

# END online: the relay messages (no libcurl needed for them).
if(NOT TARGET end_online_protocol)
    set(END_ONLINE_PROTOCOL_ONLY ON)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Libraries/Source/EndOnline end_online)
endif()
target_link_libraries(unit_tests PRIVATE end_online_protocol)
if(NOT TARGET end_links)
    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../Core/Libraries/Source/EndLinks end_links)
endif()
target_link_libraries(unit_tests PRIVATE end_links)

target_link_libraries(unit_tests PRIVATE
    core_compression
    corei_libraries_include
    corei_always
    Catch2::Catch2WithMain
)

add_test(NAME "All_in_one_unit_test"
    COMMAND unit_tests
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
