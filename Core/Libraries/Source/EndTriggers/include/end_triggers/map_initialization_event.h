#pragma once

namespace etg {

    // map.init(): once, in the first pass, before any other event.
    struct MapInitializationEvent {
        bool operator==(const MapInitializationEvent&) const = default;
    };
}
