# The engine unit tests: Catch2 (as Tests/Catch2) linked against the game's own libraries as
# the game links them (z_gameengine and z_gameenginedevice: the logic refers to device code such as MapObject and the
# name keys, which live in the W3D device), built in the game's build tree. Linked, not started: the device's window,
# renderer and audio are never created. Each test gives the class
# under test its dependencies through the constructor: fakes of the engine's interfaces, small synthetic data. Nothing
# opens a window, starts a GPU or audio, or reads game data; the engine's globals (The*) stay null.
#   cmake --preset macos-vulkan -DEND_BUILD_ENGINE_TESTS=ON
#   cmake --build build/macos-vulkan --target z_engine_tests && build/macos-vulkan/Tests/Engine/z_engine_tests
include(FetchContent)
if(NOT TARGET Catch2::Catch2)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.8.0
        GIT_SHALLOW TRUE
        FIND_PACKAGE_ARGS 3 CONFIG
    )
    FetchContent_MakeAvailable(Catch2)
endif()

add_executable(z_engine_tests
    EngineTestMain.cpp
    EngineTestProcess.cpp
    TestableGameEngine.cpp
    ExecutableGlobals.cpp
    TemporaryFile.cpp
    StandardErrorCapture.cpp
    TestMapMock.cpp
    GameStateFoldersMock.cpp
    ReplayFilesMock.cpp
    MapFileStampsMock.cpp
    TemporaryReplayFolder.cpp
    MenuWindows.cpp
    CameraFollowContextMock.cpp
    FramePacerSettingsMock.cpp
    LobbySlotsMock.cpp
    ComboBoxEntriesMock.cpp
    ObjectContentsServicesMock.cpp
    ItemPurchaseServicesMock.cpp
    MapAudioServicesMock.cpp
    EndTriggerClientServicesMock.cpp
    PlayerTemplateIndexesMock.cpp
    RallyPointTargetMock.cpp
    TerrainLayerLookupMock.cpp
    PathfindServicesMock.cpp
    SyntheticPathfindGrid.cpp
    PathfindRequestQueueXfer.cpp
    PathfinderXfer.cpp
    armor_store_tests.cpp
    rank_info_store_tests.cpp
    ascii_string_tests.cpp
    auto_replay_keeper_tests.cpp
    camera_follow_tests.cpp
    cash_bounty_text_rule_tests.cpp
    combo_box_drop_down_button_size_tests.cpp
    combo_box_next_entry_tests.cpp
    control_bar_layout_width_tests.cpp
    container_swallow_rule_tests.cpp
    death_type_flags_parser_tests.cpp
    default_modules_rule_tests.cpp
    die_module_death_rule_tests.cpp
    game_engine_tests.cpp
    game_frame_pacing_tests.cpp
    game_start_map_slot_rows_tests.cpp
    game_start_slot_rules_tests.cpp
    general_powers_windows_tests.cpp
    global_data_tests.cpp
    shell_clicks_tests.cpp
    game_state_tests.cpp
    item_inventory_tests.cpp
    item_purchase_rule_tests.cpp
    lobby_slot_rules_tests.cpp
    lobby_slot_state_cycle_tests.cpp
    main_menu_transition_tests.cpp
    name_key_generator_tests.cpp
    map_audio_events_tests.cpp
    end_trigger_client_effects_tests.cpp
    end_map_source_tests.cpp
    map_identity_check_tests.cpp
    map_identity_sources_tests.cpp
    map_identity_store_tests.cpp
    map_identity_text_tests.cpp
    map_ini_layer_tests.cpp
    object_contents_loader_tests.cpp
    object_contents_parser_tests.cpp
    object_definition_rule_tests.cpp
    rally_point_target_rule_tests.cpp
    replay_files_impl_tests.cpp
    replay_map_availability_tests.cpp
    random_player_templates_tests.cpp
    save_file_type_tests.cpp
    save_game_read_failure_message_tests.cpp
    save_game_replay_tests.cpp
    test_map_tests.cpp
    test_map_ai_difficulties_tests.cpp
    test_map_animation_report_tests.cpp
    test_map_audio_event_report_tests.cpp
    test_map_attack_orders_tests.cpp
    test_map_build_orders_tests.cpp
    test_map_camera_orders_tests.cpp
    test_map_camera_report_tests.cpp
    test_map_can_make_name_tests.cpp
    test_map_cell_report_tests.cpp
    test_map_death_log_tests.cpp
    test_map_frame_crc_report_tests.cpp
    test_map_game_starter_tests.cpp
    test_map_kill_orders_tests.cpp
    test_map_list_parser_tests.cpp
    test_map_player_name_tests.cpp
    test_map_player_report_tests.cpp
    test_map_rally_point_tests.cpp
    test_map_result_report_tests.cpp
    test_map_road_report_tests.cpp
    view_dummy_tests.cpp
    test_map_sound_report_tests.cpp
    tick_rate_preference_tests.cpp
    pathfind_request_queue_tests.cpp
    pathfind_zone_manager_tests.cpp
    pathfinder_unit_cells_tests.cpp
    xfer_load_block_tests.cpp
    object_pool_tests.cpp
    spectre_gunship_legacy_decal_tests.cpp
    CellAlongLineProcMock.cpp
    TestablePathfinder.cpp
    cell_line_walker_tests.cpp
    line_of_sight_queries_tests.cpp
    path_existence_queries_tests.cpp
    command_line_arguments_tests.cpp
    command_line_flag_name_tests.cpp
    command_line_flag_table_tests.cpp
    GlobalDataOwner.cpp
    test_map_command_line_flags_tests.cpp
    lan_test_command_line_flags_tests.cpp
    campaign_test_command_line_flags_tests.cpp
    startup_command_line_flags_tests.cpp
    CommandLineFlagsMock.cpp
    command_line_parser_tests.cpp
    aligned_operator_new_tests.cpp
)

# The FreeType text of macOS, Linux and the mobile ports against what GDI draws on Windows (data/gdi-fonts).
if(UNIX)
    target_sources(z_engine_tests PRIVATE
        FontconfigTestConfiguration.cpp
        FreetypeFace.cpp
        GdiFontReference.cpp
        StbImageImplementation.cpp
        fontconfig_family_lookup_tests.cpp
        gdi_coverage_curve_tests.cpp
        gdi_style_font_rasterizer_tests.cpp
        sfnt_table_reader_tests.cpp
        true_type_gasp_table_tests.cpp
        true_type_vdmx_table_tests.cpp
    )
    target_compile_definitions(z_engine_tests PRIVATE
        END_TEST_DATA_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/data"
        END_REPOSITORY_FONTS_DIRECTORY="${CMAKE_SOURCE_DIR}/assets/fonts"
    )
    if(DEFINED VCPKG_INSTALLED_DIR AND DEFINED VCPKG_TARGET_TRIPLET)
        target_compile_definitions(z_engine_tests PRIVATE
            END_TEST_FONTCONFIG_FILE="${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/etc/fonts/fonts.conf"
        )
    endif()
    target_link_libraries(z_engine_tests PRIVATE stb)
endif()

target_link_libraries(z_engine_tests PRIVATE
    # WWLib (object_pool_tests.cpp: WWLib/mempool.h) and the WWVegas include root, on every platform; outside
    # Windows WWLib's own folder also reaches the tests through d3dx8 (CompatLib), on Windows it does not.
    core_wwvegas
    core_profile_legacy
    d3dx8
    z_gameengine
    z_gameenginedevice
    zi_always
    Catch2::Catch2
)
if(SAGE_USE_SDL3)
    target_link_libraries(z_engine_tests PRIVATE sdl3lib)
endif()
# Windows: the engine's libraries call the system's IME (IMEManager, imm32) and Video for
# Windows (FrameGrabClass, vfw32), which z_generals links itself (GeneralsMD/Code/Main); without them the link fails
# with 21 unresolved externals (LNK1120).
if(WIN32)
    target_link_libraries(z_engine_tests PRIVATE imm32 vfw32)
endif()

add_test(NAME z_engine_tests
    COMMAND z_engine_tests
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
