#pragma once

namespace end_links {

    // What a map link asks the game to open: endrts://map/<owner>/<map>?mode=skirmish|online.
    // Without ?mode it is skirmish.
    enum class MapLinkMode {
        skirmish,
        online,
    };

}
