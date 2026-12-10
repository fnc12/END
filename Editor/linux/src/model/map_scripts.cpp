#include "model/map_scripts.h"

#include <algorithm>

namespace end_editor::client {

    bool MapScripts::isEmpty() const {
        return std::any_of(this->hints.begin(), this->hints.end(), [](const MapScriptHintRow& mapScriptHintRow) {
            return mapScriptHintRow.topic == "empty";
        });
    }

    int MapScripts::scriptCount() const {
        return int(std::count_if(this->nodes.begin(), this->nodes.end(), [](const MapScriptRow& mapScriptRow) {
            return mapScriptRow.kind != "group";
        }));
    }
}
