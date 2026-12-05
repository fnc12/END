#pragma once

namespace end_editor::agent {

    // The part of the map a snapshot's grid layers cover (GET /map/snapshot's region=x0,y0,x1,y1, world
    // units from the playable area's corner); none: the playable area.
    struct SnapshotRegion {
        double x0 = 0;
        double y0 = 0;
        double x1 = 0;
        double y1 = 0;

        bool operator==(const SnapshotRegion&) const = default;
    };
}
