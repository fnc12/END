#include "end_triggers/linker.h"

namespace etg {

    Links Linker::link(const Program& program, EngineFunctions& engineFunctions) const {
        Links links;
        links.values.reserve(program.linkRequests.size());
        for (const LinkRequest& linkRequest: program.linkRequests) {
            links.values.push_back(engineFunctions.link(linkRequest));
        }
        return links;
    }
}
