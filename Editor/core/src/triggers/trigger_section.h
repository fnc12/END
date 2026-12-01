#pragma once

#include <cstdint>
#include <optional>
#include <string_view>

namespace end_editor {

    // The three blocks of a trigger (END-TRIGGERS-DESIGN.md 6): its events, conditions and actions.
    enum class TriggerSection : std::uint8_t {
        events,
        conditions,
        actions,
    };

    // The word a path uses for the section: "events", "conditions", "actions".
    constexpr std::string_view triggerSectionName(TriggerSection triggerSection) {
        switch (triggerSection) {
            case TriggerSection::events:
                return "events";
            case TriggerSection::conditions:
                return "conditions";
            case TriggerSection::actions:
                break;
        }
        return "actions";
    }

    constexpr std::optional<TriggerSection> triggerSectionFromName(std::string_view name) {
        if (name == "events") {
            return TriggerSection::events;
        }
        if (name == "conditions") {
            return TriggerSection::conditions;
        }
        if (name == "actions") {
            return TriggerSection::actions;
        }
        return std::nullopt;
    }
}
