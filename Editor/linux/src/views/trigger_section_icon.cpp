#include "views/trigger_section_icon.h"

namespace end_editor::client {

    std::string_view triggerSectionIcon(std::string_view section) {
        if (section == "events") {
            return "🚩";
        }
        if (section == "conditions") {
            return "❓";
        }
        if (section == "actions") {
            return "⚡";
        }
        return "";
    }
}
