# ReplayTraceStore: the replay trace database (the engine's -replayTrace, GeneralsMD GameLogic/ReplayTrace.h):
# its schema in sqlite_orm and the writer. Plain C++20 with no engine headers, like EndMap: it links only
# the project's pinned SQLite (cmake/sqlite.cmake) and uses the pinned sqlite_orm (cmake/sqlite_orm.cmake).
# One type per header: include/replay_trace/ is the public API (no sqlite_orm in it), src/ the parts only
# the library uses. Readers: scripts/qa/replays/trace_summary.py and trace_text.py (Python's sqlite3).
include(${CMAKE_CURRENT_LIST_DIR}/../../../../cmake/sqlite.cmake)
include(${CMAKE_CURRENT_LIST_DIR}/../../../../cmake/sqlite_orm.cmake)

add_library(replay_trace_store STATIC
    src/trace_writer.cpp
)
target_include_directories(replay_trace_store PUBLIC include PRIVATE src)
if(NOT END_SQLITE_ORM_INCLUDE_DIR)
    message(FATAL_ERROR "the pinned sqlite_orm (cmake/sqlite_orm.cmake) gave no include folder")
endif()
target_include_directories(replay_trace_store BEFORE PRIVATE ${END_SQLITE_ORM_INCLUDE_DIR})
target_link_libraries(replay_trace_store PUBLIC end_sqlite3)
target_compile_features(replay_trace_store PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(replay_trace_store PRIVATE /W4 /utf-8 /bigobj)
else()
    target_compile_options(replay_trace_store PRIVATE -Wall -Wextra)
endif()
