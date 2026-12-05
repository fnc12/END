#pragma once

namespace end_editor {

    // What terrain.height does with its value (END-TERRAIN-EDITOR-DESIGN.md 4.2): set pulls the ground to
    // it (WorldBuilder's plateau brush), raise and lower add or take it away (the mound and dig tools),
    // at_least raises what is lower without cutting the hills (an island), at_most digs what is higher
    // without filling the valleys (a sea bed).
    enum class HeightMode {
        set,
        raise,
        lower,
        atLeast,
        atMost,
    };
}
