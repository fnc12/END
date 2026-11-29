#include "script_templates.h"

#include <algorithm>
#include <iterator>

namespace end_editor {

    namespace {
        using P = ScriptParameterType;

#include "script_templates.inc"

        constexpr std::string_view parameterTypeNames[] = {
#define END_EDITOR_PARAMETER_TYPE(name) #name,
#include "script_parameter_types.inc"
#undef END_EDITOR_PARAMETER_TYPE
        };
    }

    std::span<const ScriptTemplate> scriptTemplates(ScriptLineKind kind) {
        if (kind == ScriptLineKind::condition) {
            return conditionTemplateData;
        }
        return actionTemplateData;
    }

    std::optional<std::int32_t> findScriptTemplate(ScriptLineKind kind, std::string_view internalName) {
        const auto templates = scriptTemplates(kind);
        const auto found = std::find_if(templates.begin(), templates.end(), [&](const ScriptTemplate& t) {
            return t.internalName == internalName;
        });
        if (found == templates.end()) {
            return std::nullopt;
        }
        return std::int32_t(found - templates.begin());
    }

    std::string_view scriptParameterTypeName(std::int32_t code) {
        if (code < 0 || std::size_t(code) >= std::size(parameterTypeNames)) {
            return {};
        }
        return parameterTypeNames[code];
    }

    std::size_t scriptParameterTypeCount() {
        return std::size(parameterTypeNames);
    }
}
