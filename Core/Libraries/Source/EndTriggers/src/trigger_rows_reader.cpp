#include "end_triggers/trigger_rows_reader.h"

#include "end_triggers/parser.h"

namespace etg {

    namespace {
        std::string quotedName(std::string_view name) {
            return "\"" + std::string(name) + "\"";
        }
    }

    TriggerRowsReader::TriggerRowsReader(const FunctionTable& functionTable) : functionTable(functionTable) {}

    bool TriggerRowsReader::hasTriggerRows(const end_map::MapContent& mapContent) const {
        return !mapContent.triggerCategories.empty() || !mapContent.triggerVariables.empty() ||
               !mapContent.triggers.empty() || !mapContent.predefinedInitials.empty();
    }

    std::variant<TriggerMap, std::string> TriggerRowsReader::read(const end_map::MapContent& mapContent) const {
        const Parser parser(this->functionTable);
        TriggerMap triggerMap;
        for (const end_map::TriggerCategoryRow& triggerCategoryRow: mapContent.triggerCategories) {
            triggerMap.categories.emplace_back(Spanned<Category>{{}, Category{triggerCategoryRow.name}});
        }
        for (const end_map::TriggerVariableRow& triggerVariableRow: mapContent.triggerVariables) {
            const std::string where = "variable " + quotedName(triggerVariableRow.name) + " (trigger_variables row " +
                                      std::to_string(triggerVariableRow.position) + "): ";
            const std::optional<ValueType> valueType = valueTypeFromName(triggerVariableRow.type);
            if (!valueType) {
                return where + "no type " + quotedName(triggerVariableRow.type);
            }
            ParseResult<Expression> initial = parser.parseExpression(triggerVariableRow.initialValue);
            if (const auto* error = std::get_if<Error>(&initial)) {
                return where + error->describe();
            }
            Variable variable;
            variable.name = triggerVariableRow.name;
            variable.valueType = *valueType;
            variable.initialExpression = std::move(std::get<Spanned<Expression>>(initial));
            triggerMap.variables.emplace_back(Spanned<Variable>{{}, std::move(variable)});
        }
        for (const end_map::PredefinedInitialRow& predefinedInitialRow: mapContent.predefinedInitials) {
            const std::string where = "initial value of " + predefinedInitialRow.variable +
                                      " (predefined_initials row " + std::to_string(predefinedInitialRow.position) +
                                      "): ";
            ParseResult<Expression> variable = parser.parseExpression(predefinedInitialRow.variable);
            if (const auto* error = std::get_if<Error>(&variable)) {
                return where + error->describe();
            }
            auto& variableExpression = std::get<Spanned<Expression>>(variable);
            auto* variableReference = std::get_if<VariableReference>(&variableExpression.node.node);
            if (!variableReference) {
                return where + "not a variable";
            }
            ParseResult<Expression> value = parser.parseExpression(predefinedInitialRow.value);
            if (const auto* error = std::get_if<Error>(&value)) {
                return where + error->describe();
            }
            PredefinedInitialValue predefinedInitialValue;
            predefinedInitialValue.variableReference =
                Spanned<VariableReference>{variableExpression.sourceSpan, std::move(*variableReference)};
            predefinedInitialValue.expression = std::move(std::get<Spanned<Expression>>(value));
            triggerMap.predefinedInitialValues.emplace_back(
                Spanned<PredefinedInitialValue>{{}, std::move(predefinedInitialValue)});
        }
        for (const end_map::TriggerRow& triggerRow: mapContent.triggers) {
            const std::string where = "trigger " + quotedName(triggerRow.name) + " (triggers row " +
                                      std::to_string(triggerRow.position) + "): ";
            ParseResult<Trigger> parsed = parser.parseTrigger(triggerRow.text);
            if (const auto* error = std::get_if<Error>(&parsed)) {
                return where + error->describe();
            }
            auto& trigger = std::get<Spanned<Trigger>>(parsed);
            if (trigger.node.name != triggerRow.name || trigger.node.categoryName != triggerRow.category ||
                trigger.node.enabled != triggerRow.enabled || trigger.node.initiallyOn != triggerRow.initiallyOn) {
                return where + "its name, category or flags are not those of its text";
            }
            triggerMap.triggers.emplace_back(std::move(trigger));
        }
        return triggerMap;
    }
}
