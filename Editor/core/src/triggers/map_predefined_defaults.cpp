#include "map_predefined_defaults.h"

namespace end_editor {

    MapPredefinedDefaults::MapPredefinedDefaults(std::function<const ObjectInfo*(std::string_view)> findObject,
                                                 const etg::FunctionTable& functionTable) :
        findObject(std::move(findObject)), functionTable(functionTable) {}

    std::optional<std::int32_t>
    MapPredefinedDefaults::defaultValue(const etg::VariableReference& variableReference) const {
        if (variableReference.name != "DepositAmount" || variableReference.keys.size() != 1) {
            return std::nullopt;
        }
        const auto* call = std::get_if<etg::Call>(&variableReference.keys.front().node.node);
        if (!call || call->functionId != this->functionTable.findFunction("object_type") ||
            call->arguments.size() != 1) {
            return std::nullopt;
        }
        const auto* textLiteral = std::get_if<etg::TextLiteral>(&call->arguments.front().node.node);
        if (!textLiteral || !this->findObject) {
            return std::nullopt;
        }
        const auto* objectInfo = this->findObject(textLiteral->utf8);
        if (!objectInfo || !objectInfo->depositAmount) {
            return std::nullopt;
        }
        return *objectInfo->depositAmount;
    }
}
