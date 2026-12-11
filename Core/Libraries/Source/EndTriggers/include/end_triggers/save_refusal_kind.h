#pragma once

#include <cstdint>

namespace etg {

    // Why the END triggers chunk of a save game cannot be loaded (SaveRefusal).
    enum class SaveRefusalKind : std::uint8_t {
        newerVersion,  // a save version above this build's: a newer build made it
        olderVersion,  // a save version no migration starts from (only dev builds wrote it)
        unknownContent,  // a record kind or a field this build does not know
        damaged,  // bytes that are not the format, a field of the wrong type, a required field missing
        notMapped,  // a state that does not fit the trigger set compiled now (ProcessMapper)
    };
}
