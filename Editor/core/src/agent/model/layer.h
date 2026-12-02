#pragma once

#include "agent/model/layer_note.h"
#include "agent/model/layer_object.h"
#include "agent/model/layer_summary.h"

#include <optional>
#include <vector>

namespace end_editor::agent {

    // GET /map/layer: the layer's row (when the store has it), the map's own objects, its notes.
    struct Layer {
        std::optional<LayerSummary> layerSummary;
        std::vector<LayerObject> layerObjects;
        std::vector<LayerNote> layerNotes;

        bool operator==(const Layer&) const = default;
    };
}
