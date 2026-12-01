#include "end_triggers/map_names.h"

namespace etg {

    bool MapNames::hasArea(std::string_view) const {
        return true;
    }

    bool MapNames::hasUnitType(std::string_view) const {
        return true;
    }

    bool MapNames::hasLabel(std::string_view) const {
        return true;
    }
}
