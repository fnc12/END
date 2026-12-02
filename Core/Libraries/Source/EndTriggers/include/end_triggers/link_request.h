#pragma once

#include "function_id.h"
#include "link_argument.h"

#include <vector>

namespace etg {

    // A constant call of an engine function (area("Strait"), object_type("TechOilDerrick"),
    // start_player(1)): the engine resolves it once per load to a value of this game (Linker).
    struct LinkRequest {
        FunctionId functionId = 0;
        std::vector<LinkArgument> linkArguments;

        bool operator==(const LinkRequest&) const = default;
    };
}
