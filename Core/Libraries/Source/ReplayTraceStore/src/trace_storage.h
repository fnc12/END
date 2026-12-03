#pragma once

// The sqlite_orm storage of an open trace (schema.h), behind TraceWriter.

#include "schema.h"

namespace replay_trace {

    class TraceStorage {
      public:
        explicit TraceStorage(std::string path);

        Storage storage;
    };
}
