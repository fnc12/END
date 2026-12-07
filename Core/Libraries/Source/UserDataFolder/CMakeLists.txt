# GeneralsX @bugfix fnc12 07/12/2026 Windows: copies the user data of builds before the UTF-8 code page from the folder
# they used by mistake (LegacyUserDataFolderMigration.h, docs/WORKDIR/planning/WINDOWS-UTF8-PATHS.md). Plain C++17
# and Win32, no engine headers, so the unit tests (Tests/Catch2) build it as it is.
add_library(core_user_data_folder STATIC
    LegacyUserDataFolderMigration.cpp
    LegacyUserDataFolderMigration.h
)
target_include_directories(core_user_data_folder PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_features(core_user_data_folder PUBLIC cxx_std_17)
target_link_libraries(core_user_data_folder PUBLIC advapi32)
