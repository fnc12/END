#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine
#define DEFINE_DEATH_NAMES

#include "Common/DeathTypeFlagsParser.h"
#include "Common/INI.h"

#include <string>

DeathTypeFlags DeathTypeFlagsParser::applyToken(DeathTypeFlags deathTypeFlags, std::string_view token) const {
    // stricmp and INI::scanIndexList want terminated strings: a string_view is not one, so the token is copied.
    const std::string terminatedToken(token);
    if (stricmp(terminatedToken.c_str(), "ALL") == 0) {
        return DEATH_TYPE_FLAGS_ALL;
    }
    if (stricmp(terminatedToken.c_str(), "NONE") == 0) {
        return DEATH_TYPE_FLAGS_NONE;
    }
    if (token.starts_with('+')) {
        const auto deathType = static_cast<DeathType>(INI::scanIndexList(terminatedToken.c_str() + 1, TheDeathNames));
        return setDeathTypeFlag(deathTypeFlags, deathType);
    }
    if (token.starts_with('-')) {
        const auto deathType = static_cast<DeathType>(INI::scanIndexList(terminatedToken.c_str() + 1, TheDeathNames));
        return clearDeathTypeFlag(deathTypeFlags, deathType);
    }
    throw INI_UNKNOWN_TOKEN;
}
