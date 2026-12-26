#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "PlayerTemplateIndexesMock.h"

std::optional<Int> PlayerTemplateIndexesMock::findPlayerTemplateIndex(std::string_view playerTemplateName) const {
    this->calls.push_back(FindPlayerTemplateIndexCall{std::string(playerTemplateName)});
    if (const auto found = this->playerTemplateIndexes.find(std::string(playerTemplateName));
        found != this->playerTemplateIndexes.end()) {
        return found->second;
    }
    return std::nullopt;
}
