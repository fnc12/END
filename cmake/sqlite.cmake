# The one SQLite of the project (docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 4.1).
#
# Every build of the game and of the END editor (core and both clients) uses this pinned release of
# the SQLite amalgamation, built with the options below; never the system SQLite, on any platform
# (Apple included). Updating SQLite = changing the version, URL and hash here, on purpose, and testing
# it like any dependency update (core tests, UI checks, replays once the game uses it). The Flatpak
# manifests (flatpak/*.yml) download the same file for their offline build: change them too.
#
# Use: include(<repository>/cmake/sqlite.cmake), then link the static library `end_sqlite3`:
#     target_link_libraries(<target> PRIVATE end_sqlite3)
# It carries sqlite3.h and the compile definitions END_SQLITE_PINNED_VERSION ("3.54.1") and
# END_SQLITE_PINNED_VERSION_NUMBER (3054001), which a start-up check compares with
# sqlite3_libversion() (the editor core does in end_editor_initialize()). The game has no SQLite yet;
# its EndMap library will include this file and link the same target.
#
# end_sqlite_add_shared_library(<target> <output name>) adds the same build as a shared library that
# exports the whole SQLite API (the WPF client loads it, Editor/windows/EndEditor/Core/PinnedSqlite.cs).
include_guard(GLOBAL)
include(FetchContent)

set(END_SQLITE_VERSION 3.54.1)
set(END_SQLITE_VERSION_NUMBER 3054001)
# sqlite.org publishes SHA3-256 (92281c86e2957f9b9305890f9ac04204caa7b677cc868dc326d942689df28e30 for
# this file, checked when pinned); CMake checks the SHA-256 of the same bytes.
FetchContent_Declare(end_sqlite_amalgamation
    URL https://www.sqlite.org/2026/sqlite-amalgamation-3540100.zip
    URL_HASH SHA256=0a9c8e34352dad46006aa82836d5383bff9dc6bc9ce5a60553c05aa30e6ad1f9
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(end_sqlite_amalgamation)
set(END_SQLITE_SOURCE_DIR ${end_sqlite_amalgamation_SOURCE_DIR})

# Fixed options, the same for every user:
# - SQLITE_DQS=0: "text" is always an identifier, never a string literal.
# - SQLITE_DEFAULT_PAGE_SIZE=4096, SQLITE_DEFAULT_FOREIGN_KEYS=1.
# - SQLITE_OMIT_LOAD_EXTENSION: no native code loaded from a file (a map is data, never code).
# - SQLITE_THREADSAFE=1 (serialized): the WPF client reads from more than one thread.
set(END_SQLITE_COMPILE_DEFINITIONS
    SQLITE_DQS=0
    SQLITE_DEFAULT_PAGE_SIZE=4096
    SQLITE_DEFAULT_FOREIGN_KEYS=1
    SQLITE_OMIT_LOAD_EXTENSION
    SQLITE_THREADSAFE=1)

find_package(Threads REQUIRED)

function(end_sqlite_configure target)
    target_include_directories(${target} PUBLIC ${END_SQLITE_SOURCE_DIR})
    target_compile_definitions(${target}
        PRIVATE ${END_SQLITE_COMPILE_DEFINITIONS}
        PUBLIC END_SQLITE_PINNED_VERSION="${END_SQLITE_VERSION}"
               END_SQLITE_PINNED_VERSION_NUMBER=${END_SQLITE_VERSION_NUMBER})
    target_link_libraries(${target} PUBLIC Threads::Threads)
    if(MSVC)
        # The amalgamation is third-party code: no warnings of ours on it.
        target_compile_options(${target} PRIVATE /W0)
    else()
        target_compile_options(${target} PRIVATE -w)
    endif()
endfunction()

add_library(end_sqlite3 STATIC ${END_SQLITE_SOURCE_DIR}/sqlite3.c)
end_sqlite_configure(end_sqlite3)
set_target_properties(end_sqlite3 PROPERTIES POSITION_INDEPENDENT_CODE ON)

function(end_sqlite_add_shared_library target output_name)
    add_library(${target} SHARED ${END_SQLITE_SOURCE_DIR}/sqlite3.c)
    end_sqlite_configure(${target})
    if(WIN32)
        target_compile_definitions(${target} PRIVATE "SQLITE_API=__declspec(dllexport)")
    endif()
    # Its import library must not take the static library's name (MSVC: both are .lib).
    set_target_properties(${target} PROPERTIES OUTPUT_NAME ${output_name} ARCHIVE_OUTPUT_NAME ${output_name}_import)
endfunction()
