# sqlite_orm, the one C++ layer over SQLite in the project (the editor core's store, the EndMap
# library: docs/WORKDIR/planning/END-TRIGGERS-DESIGN.md 7.2). Header only, pinned to one commit.
# The Flatpak manifests (flatpak/*.yml) download the same archive for their offline build: a new
# commit here changes them too.
#
# Use: include(<repository>/cmake/sqlite_orm.cmake), then
#     target_include_directories(<target> BEFORE PRIVATE ${END_SQLITE_ORM_INCLUDE_DIR})
# Plain -I, not SYSTEM: Apple clang searches /usr/local/include before -isystem paths, so a
# sqlite_orm installed there would silently replace the pinned one. It needs the pinned SQLite
# (cmake/sqlite.cmake, `end_sqlite3`).
include_guard(GLOBAL)
include(FetchContent)

# SOURCE_SUBDIR points at a folder without a CMakeLists.txt so its own build (which needs
# find_package(SQLite3)) is not added.
FetchContent_Declare(sqlite_orm
    # dev after v1.9.1 (2026-11-18): read-only open (connection_control::open_mode) and the
    # multi_order_by binding fix (#1405) are not released yet.
    URL https://github.com/fnc12/sqlite_orm/archive/a202bd11574abab0b8e720e5c4e5ae942bd7cd0c.tar.gz
    URL_HASH SHA256=97a8518abb45446844d7a93654af86a0807d3faaee9ef595535e56afd3b27c1f
    SOURCE_SUBDIR do-not-build
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(sqlite_orm)
# A cache variable: include_guard(GLOBAL) skips this file in every later directory that includes it, and
# a plain variable would exist only in the first one's scope (the next library would then build against
# whatever sqlite_orm the compiler finds, e.g. one in /opt/homebrew/include).
set(END_SQLITE_ORM_INCLUDE_DIR ${sqlite_orm_SOURCE_DIR}/include CACHE INTERNAL "The pinned sqlite_orm's include folder")
