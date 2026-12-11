#pragma once

// The table "damages": An object took damage (ActiveBody::attemptDamage, after the damage was applied): the attacker
// object and player, the attacker's weapon in its slot of the moment, the damage type, the amount the weapon dealt,
// what the victim's armor made of it, what came off its health and the health left.

#include <cstdint>
#include <optional>
#include <string>

namespace replay_trace {

    struct DamageRow {
        std::int64_t sequence = 0;

        std::int64_t frame = 0;

        std::int64_t objectID = 0;

        std::optional<std::int64_t> attackerObjectID;

        std::optional<std::int64_t> attackerPlayerIndex;

        std::string damageType;

        double amount = 0.0;

        double armorAdjustedAmount = 0.0;

        double dealtAmount = 0.0;

        double healthAfter = 0.0;

        bool operator==(const DamageRow&) const = default;
    };
}
