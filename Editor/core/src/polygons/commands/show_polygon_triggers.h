#pragma once

namespace end_editor {

    // "polygon.show\t<1|0>": the map view's layer of polygon triggers on or off.
    struct ShowPolygonTriggers {
        bool shown = true;

        bool operator==(const ShowPolygonTriggers&) const = default;
    };
}
