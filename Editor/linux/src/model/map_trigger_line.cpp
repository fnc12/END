#include "model/map_trigger_line.h"

namespace end_editor::client {

    bool MapTriggerLine::isHeader() const {
        const auto& kind = this->mapTriggerLineRow.kind;
        return kind == "section" || kind == "then" || kind == "else";
    }
}
