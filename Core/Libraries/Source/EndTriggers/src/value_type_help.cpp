#include "end_triggers/value_type_help.h"

#include "engine_help_texts.h"

namespace etg {

    std::string_view valueTypeHelp(ValueType valueType) {
        switch (valueType) {
            case ValueType::kindOf:
                return kindOfHelp;
            case ValueType::objectStatus:
                return objectStatusHelp;
            case ValueType::deathType:
                return deathTypeHelp;
            case ValueType::radarEventType:
                return radarEventTypeHelp;
            case ValueType::area:
                return areaHelp;
            case ValueType::objectType:
                return objectTypeHelp;
            case ValueType::position:
                return positionHelp;
            case ValueType::side:
                return sideHelp;
            case ValueType::difficulty:
                return difficultyHelp;
            case ValueType::fixed:
                return fixedHelp;
            default:
                return "";
        }
    }
}
