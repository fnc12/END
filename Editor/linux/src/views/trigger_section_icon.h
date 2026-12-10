#pragma once

#include <string_view>

namespace end_editor::client {

    // The icon in front of a trigger section's header (Events, Conditions, Actions), as the Warcraft III trigger
    // editor had them; the other clients' TriggerSectionIcon. "" for any other section.
    std::string_view triggerSectionIcon(std::string_view section);
}
