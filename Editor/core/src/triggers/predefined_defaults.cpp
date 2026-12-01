#include "predefined_defaults.h"

namespace end_editor {

    std::optional<std::int32_t> PredefinedDefaults::defaultValue(const etg::VariableReference&) const {
        return std::nullopt;
    }
}
