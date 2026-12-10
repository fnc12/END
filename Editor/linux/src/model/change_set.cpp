#include "model/change_set.h"

namespace end_editor::client {

    ChangeSet::ChangeSet(std::initializer_list<Change> changes) {
        for (const Change change: changes) {
            this->add(change);
        }
    }

    ChangeSet& ChangeSet::add(Change change) {
        this->bits |= std::uint32_t(1) << unsigned(change);
        return *this;
    }

    ChangeSet& ChangeSet::add(const ChangeSet& changeSet) {
        this->bits |= changeSet.bits;
        return *this;
    }

    bool ChangeSet::has(Change change) const {
        return (this->bits & (std::uint32_t(1) << unsigned(change))) != 0;
    }

    bool ChangeSet::any(std::initializer_list<Change> changes) const {
        for (const Change change: changes) {
            if (this->has(change)) {
                return true;
            }
        }
        return false;
    }

    bool ChangeSet::empty() const {
        return this->bits == 0;
    }
}
