#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace etg {

    // The value types of the trigger language. Text form: integer, boolean, player, object,
    // object_type, area, text, trigger, kind_of, object_status, death_type, radar_event_type, position, side,
    // difficulty, fixed. kind_of to radar_event_type and difficulty are the engine's own enumerations (KindOfType,
    // ObjectStatusTypes, DeathType, RadarEventType, GameDifficulty): a value is the engine's enumerator, linked from its
    // engine name (kind_of("STRUCTURE")). A position is a point of the map in whole world units packed in one cell
    // (position.h). A side is the Side of a PlayerTemplate (PlayerTemplate.ini: "America", "ChinaTankGeneral"), linked
    // from its name (side("America")). A fixed number is a decimal number, Q16.16 in one cell (fixed_point.h).
    enum class ValueType : std::uint8_t {
        integer,
        boolean,
        player,
        object,
        objectType,
        area,
        text,
        trigger,
        kindOf,
        objectStatus,
        deathType,
        radarEventType,
        position,
        side,
        difficulty,
        fixed,
    };

    // The text form's names of the types, in the order of ValueType.
    inline constexpr std::array<std::string_view, 16> valueTypeNames{
        "integer",
        "boolean",
        "player",
        "object",
        "object_type",
        "area",
        "text",
        "trigger",
        "kind_of",
        "object_status",
        "death_type",
        "radar_event_type",
        "position",
        "side",
        "difficulty",
        "fixed",
    };

    // The text form's name of a type: "object_type" for ValueType::objectType.
    constexpr std::string_view valueTypeName(ValueType valueType) {
        return valueTypeNames.at(static_cast<std::size_t>(valueType));
    }

    // The type a text form name stands for; none when it names no type.
    constexpr std::optional<ValueType> valueTypeFromName(std::string_view name) {
        for (std::size_t index = 0; index < valueTypeNames.size(); ++index) {
            if (valueTypeNames.at(index) == name) {
                return static_cast<ValueType>(index);
            }
        }
        return std::nullopt;
    }
}
