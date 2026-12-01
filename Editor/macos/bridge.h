#include "end_editor/editor_core_c.h"
/* The project's pinned SQLite (cmake/sqlite.cmake), the same static library the core links; never the
 * system's SQLite3 module. build.sh puts its header (copied by the core's CMake) on the include path. */
#include "sqlite3.h"
