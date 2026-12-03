#pragma once

#include <array>
#include <string_view>

namespace etg {

    // The engine's radar event types, in the order of its RadarEventType (Radar.h), without the
    // RADAR_EVENT_ prefix and without RADAR_EVENT_INVALID (0, "no event"): the name at index i is the
    // enumerator i + 1. What a radar event looks like on the radar: Radar.cpp's
    // radarColorLookupTable and W3DRadar::drawEvents. The engine has no name list of its own; the
    // game static_asserts that this one has as many names as the enumeration.
    inline constexpr std::array<std::string_view, 10> radarEventTypeNames{
        "CONSTRUCTION",
        "UPGRADE",
        "UNDER_ATTACK",
        "INFORMATION",
        "BEACON_PULSE",
        "INFILTRATION",
        "BATTLE_PLAN",
        "STEALTH_DISCOVERED",
        "STEALTH_NEUTRALIZED",
        "FAKE",
    };
}
