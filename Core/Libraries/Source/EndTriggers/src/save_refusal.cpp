#include "end_triggers/save_refusal.h"

namespace etg {

    std::string_view SaveRefusal::playerMessage() const {
        switch (this->saveRefusalKind) {
            case SaveRefusalKind::newerVersion:
                return "This save was made by a newer version of END and cannot be loaded by this one.";
            case SaveRefusalKind::olderVersion:
                return "This save was made by an early test build of END and cannot be loaded.";
            case SaveRefusalKind::unknownContent:
                return "This save holds END trigger data this version of END does not know, so it cannot be loaded.";
            case SaveRefusalKind::damaged:
                return "This save's END trigger data is damaged, so it cannot be loaded.";
            case SaveRefusalKind::notMapped:
                return "This save's END trigger state does not fit its map's triggers, so it cannot be loaded.";
        }
        return "This save cannot be loaded.";
    }
}
