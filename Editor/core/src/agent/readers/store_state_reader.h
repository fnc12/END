#pragma once

#include "agent/readers/state_reader.h"
#include "storage.h"

namespace end_editor::agent {

    // StateReader over the core's store, with sqlite_orm.
    class StoreStateReader : public StateReader {
      public:
        explicit StoreStateReader(Storage& storage);

        EditorState editorState() const override;

      private:
        Storage& storage;
    };
}
