#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TickRatePreference.h"

#include <cstdlib>

std::optional<Int> TickRatePreference::find(const PreferenceMap& preferenceMap) const {
    PreferenceMap::const_iterator it = preferenceMap.find("TickRate");
    if (it == preferenceMap.end()) {
        it = preferenceMap.find("GameSpeed");
    }
    if (it == preferenceMap.end()) {
        it = preferenceMap.find("SkirmishTickRate");
    }
    if (it == preferenceMap.end()) {
        return std::nullopt;
    }
    const Int rate = std::atoi(it->second.str());
    if (rate <= 0) {
        return std::nullopt;
    }
    return clamp(5, rate, 120);
}
