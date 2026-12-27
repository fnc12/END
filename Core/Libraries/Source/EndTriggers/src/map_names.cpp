#include "end_triggers/map_names.h"

namespace etg {

    bool MapNames::hasArea(std::string_view) const {
        return true;
    }

    bool MapNames::hasObjectType(std::string_view) const {
        return true;
    }

    bool MapNames::hasLabel(std::string_view) const {
        return true;
    }

    bool MapNames::hasObjectName(std::string_view) const {
        return true;
    }

    bool MapNames::hasWaypointName(std::string_view) const {
        return true;
    }

    bool MapNames::hasSide(std::string_view) const {
        return true;
    }
}
