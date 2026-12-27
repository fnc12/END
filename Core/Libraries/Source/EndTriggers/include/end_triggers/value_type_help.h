#pragma once

#include "value_type.h"

#include <string_view>

namespace etg {

    // The "?" help of a value type that is an engine term (kind_of, object_status, death_type,
    // radar_event_type, area, object_type, position, side, difficulty): what
    // it is in the engine and where it comes from; "" for the other types.
    std::string_view valueTypeHelp(ValueType valueType);
}
