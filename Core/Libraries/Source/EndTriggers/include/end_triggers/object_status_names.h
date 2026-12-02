#pragma once

#include <array>
#include <string_view>

namespace etg {

    // The engine's ObjectStatus names, in the order of its ObjectStatusTypes (ObjectStatusTypes.cpp,
    // ObjectStatusMaskType::s_bitNameList): the status flags the engine sets on a live object. The index
    // of a name is its ObjectStatusTypes. The game checks at a map load that its own list is the same.
    inline constexpr std::array<std::string_view, 45> objectStatusNames{
        "NONE",
        "DESTROYED",
        "CAN_ATTACK",
        "UNDER_CONSTRUCTION",
        "UNSELECTABLE",
        "NO_COLLISIONS",
        "NO_ATTACK",
        "AIRBORNE_TARGET",
        "PARACHUTING",
        "REPULSOR",
        "HIJACKED",
        "AFLAME",
        "BURNED",
        "WET",
        "IS_FIRING_WEAPON",
        "IS_BRAKING",
        "STEALTHED",
        "DETECTED",
        "CAN_STEALTH",
        "SOLD",
        "UNDERGOING_REPAIR",
        "RECONSTRUCTING",
        "MASKED",
        "IS_ATTACKING",
        "USING_ABILITY",
        "IS_AIMING_WEAPON",
        "NO_ATTACK_FROM_AI",
        "IGNORING_STEALTH",
        "IS_CARBOMB",
        "DECK_HEIGHT_OFFSET",
        "STATUS_RIDER1",
        "STATUS_RIDER2",
        "STATUS_RIDER3",
        "STATUS_RIDER4",
        "STATUS_RIDER5",
        "STATUS_RIDER6",
        "STATUS_RIDER7",
        "STATUS_RIDER8",
        "FAERIE_FIRE",
        "KILLING_SELF",
        "REASSIGN_PARKING",
        "BOOBY_TRAPPED",
        "IMMOBILE",
        "DISGUISED",
        "DEPLOYED",
    };
}
