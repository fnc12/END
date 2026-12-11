#pragma once

#include "save_refusal_kind.h"

#include <string>
#include <string_view>

namespace etg {

    // A save game's END triggers chunk that cannot be loaded: the kind of the problem and the reason in words for
    // the log ("the record kind \"timer\" is not known").
    struct SaveRefusal {
        SaveRefusalKind saveRefusalKind = SaveRefusalKind::damaged;
        std::string reason;

        // What the player is told (the load menu, -loadsave): one sentence for each kind, without the details.
        std::string_view playerMessage() const;

        bool operator==(const SaveRefusal&) const = default;
    };
}
