#pragma once

#include "model/change.h"

#include <cstdint>
#include <initializer_list>

namespace end_editor::client {

    // A set of changes (Change), what EditorModel tells its views after a store read.
    class ChangeSet {
      public:
        ChangeSet() = default;

        ChangeSet(std::initializer_list<Change> changes);

        ChangeSet& add(Change change);

        ChangeSet& add(const ChangeSet& changeSet);

        bool has(Change change) const;

        // Whether any of the changes is in the set.
        bool any(std::initializer_list<Change> changes) const;

        bool empty() const;

        bool operator==(const ChangeSet&) const = default;

      private:
        std::uint32_t bits = 0;
    };
}
