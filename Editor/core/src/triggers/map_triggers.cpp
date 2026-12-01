#include "map_triggers.h"

#include "trigger_editor.h"

#include "end_triggers/node_comparator.h"
#include "end_triggers/parser.h"
#include "end_triggers/printer.h"

namespace end_editor {

    MapTriggers::MapTriggers(const etg::FunctionTable& functionTable) : functionTable(functionTable) {
        this->clear();
    }

    std::string MapTriggers::load(std::string_view text) {
        const etg::Parser parser(this->functionTable);
        auto parsed = parser.parseTriggerMap(text);
        if (auto* error = std::get_if<etg::Error>(&parsed)) {
            this->clear();
            return error->describe();
        }
        return this->commit(std::move(std::get<etg::Spanned<etg::TriggerMap>>(parsed).node));
    }

    void MapTriggers::clear() {
        this->currentTriggerMap = etg::TriggerMap{};
        this->canonicalText = etg::Printer(this->functionTable).print(this->currentTriggerMap);
    }

    const std::string& MapTriggers::text() const {
        return this->canonicalText;
    }

    const etg::TriggerMap& MapTriggers::triggerMap() const {
        return this->currentTriggerMap;
    }

    bool MapTriggers::empty() const {
        const auto& triggerMap = this->currentTriggerMap;
        return triggerMap.categories.empty() && triggerMap.variables.empty() &&
               triggerMap.predefinedInitialValues.empty() && triggerMap.triggers.empty();
    }

    std::string MapTriggers::commit(etg::TriggerMap triggerMap) {
        const etg::Printer printer(this->functionTable);
        auto text = printer.print(triggerMap);
        const etg::Parser parser(this->functionTable);
        auto parsed = parser.parseTriggerMap(text);
        if (auto* error = std::get_if<etg::Error>(&parsed)) {
            return "cannot be written as text: " + error->describe();
        }
        auto& reread = std::get<etg::Spanned<etg::TriggerMap>>(parsed).node;
        if (!etg::NodeComparator().compare(reread, triggerMap)) {
            return "cannot be written as text: it reads back as something else";
        }
        this->currentTriggerMap = std::move(reread);
        this->canonicalText = std::move(text);
        return "";
    }

    TriggerEditResult MapTriggers::run(TriggerEdit triggerEdit, const PredefinedDefaults& predefinedDefaults) {
        const etg::Parser parser(this->functionTable);
        auto parsed = parser.parseTriggerMap(this->canonicalText);
        if (auto* error = std::get_if<etg::Error>(&parsed)) {
            return TriggerEditResult{"the trigger set does not read back: " + error->describe(), {}};
        }
        auto working = std::move(std::get<etg::Spanned<etg::TriggerMap>>(parsed).node);
        TriggerEditor triggerEditor(working, this->functionTable, predefinedDefaults);
        auto result = std::visit(
            [&triggerEditor](auto&& edit) {
                return triggerEditor.edit(std::move(edit));
            },
            std::move(triggerEdit));
        if (!result.error.empty()) {
            return result;
        }
        if (auto problem = this->commit(std::move(working)); !problem.empty()) {
            return TriggerEditResult{"Not changed: the trigger set " + problem, {}};
        }
        return result;
    }

    const etg::Spanned<etg::Trigger>* MapTriggers::findTrigger(std::string_view name) const {
        for (const auto& entry: this->currentTriggerMap.triggers) {
            if (const auto* trigger = std::get_if<etg::Spanned<etg::Trigger>>(&entry);
                trigger && trigger->node.name == name) {
                return trigger;
            }
        }
        return nullptr;
    }

    std::string MapTriggers::triggerText(const etg::Trigger& trigger) const {
        return etg::Printer(this->functionTable).print(trigger);
    }

    void MapTriggers::writeContent(end_map::MapContent& mapContent) const {
        const etg::Printer printer(this->functionTable);
        const auto& triggerMap = this->currentTriggerMap;
        mapContent.triggerCategories.clear();
        mapContent.triggerVariables.clear();
        mapContent.triggers.clear();
        mapContent.predefinedInitials.clear();
        for (const auto& entry: triggerMap.categories) {
            if (const auto* category = std::get_if<etg::Spanned<etg::Category>>(&entry)) {
                mapContent.triggerCategories.push_back(
                    end_map::TriggerCategoryRow{std::int64_t(mapContent.triggerCategories.size()),
                                                category->node.name});
            }
        }
        for (const auto& entry: triggerMap.variables) {
            if (const auto* variable = std::get_if<etg::Spanned<etg::Variable>>(&entry)) {
                end_map::TriggerVariableRow triggerVariableRow;
                triggerVariableRow.position = std::int64_t(mapContent.triggerVariables.size());
                triggerVariableRow.name = variable->node.name;
                triggerVariableRow.type = std::string(etg::valueTypeName(variable->node.valueType));
                triggerVariableRow.initialValue = printer.print(variable->node.initialExpression.node);
                mapContent.triggerVariables.push_back(std::move(triggerVariableRow));
            }
        }
        for (const auto& entry: triggerMap.triggers) {
            if (const auto* trigger = std::get_if<etg::Spanned<etg::Trigger>>(&entry)) {
                end_map::TriggerRow triggerRow;
                triggerRow.position = std::int64_t(mapContent.triggers.size());
                triggerRow.name = trigger->node.name;
                triggerRow.category = trigger->node.categoryName;
                triggerRow.enabled = trigger->node.enabled;
                triggerRow.initiallyOn = trigger->node.initiallyOn;
                triggerRow.text = printer.print(trigger->node);
                mapContent.triggers.push_back(std::move(triggerRow));
            }
        }
        for (const auto& entry: triggerMap.predefinedInitialValues) {
            if (const auto* initial = std::get_if<etg::Spanned<etg::PredefinedInitialValue>>(&entry)) {
                end_map::PredefinedInitialRow predefinedInitialRow;
                predefinedInitialRow.position = std::int64_t(mapContent.predefinedInitials.size());
                predefinedInitialRow.variable = printer.print(initial->node.variableReference.node);
                predefinedInitialRow.value = printer.print(initial->node.expression.node);
                mapContent.predefinedInitials.push_back(std::move(predefinedInitialRow));
            }
        }
    }

    std::string MapTriggers::readContent(const end_map::MapContent& mapContent) {
        const etg::Parser parser(this->functionTable);
        etg::TriggerMap triggerMap;
        for (const auto& triggerCategoryRow: mapContent.triggerCategories) {
            triggerMap.categories.emplace_back(etg::Spanned<etg::Category>{{}, etg::Category{triggerCategoryRow.name}});
        }
        for (const auto& triggerVariableRow: mapContent.triggerVariables) {
            const auto where = "trigger_variables row " + std::to_string(triggerVariableRow.position) + ": ";
            const auto valueType = etg::valueTypeFromName(triggerVariableRow.type);
            if (!valueType) {
                return where + "no type \"" + triggerVariableRow.type + "\"";
            }
            auto initial = parser.parseExpression(triggerVariableRow.initialValue);
            if (auto* error = std::get_if<etg::Error>(&initial)) {
                return where + error->describe();
            }
            etg::Variable variable;
            variable.name = triggerVariableRow.name;
            variable.valueType = *valueType;
            variable.initialExpression = std::move(std::get<etg::Spanned<etg::Expression>>(initial));
            triggerMap.variables.emplace_back(etg::Spanned<etg::Variable>{{}, std::move(variable)});
        }
        for (const auto& predefinedInitialRow: mapContent.predefinedInitials) {
            const auto where = "predefined_initials row " + std::to_string(predefinedInitialRow.position) + ": ";
            auto variable = parser.parseExpression(predefinedInitialRow.variable);
            if (auto* error = std::get_if<etg::Error>(&variable)) {
                return where + error->describe();
            }
            auto& variableExpression = std::get<etg::Spanned<etg::Expression>>(variable);
            auto* variableReference = std::get_if<etg::VariableReference>(&variableExpression.node.node);
            if (!variableReference) {
                return where + "not a variable: " + predefinedInitialRow.variable;
            }
            auto value = parser.parseExpression(predefinedInitialRow.value);
            if (auto* error = std::get_if<etg::Error>(&value)) {
                return where + error->describe();
            }
            etg::PredefinedInitialValue predefinedInitialValue;
            predefinedInitialValue.variableReference =
                etg::Spanned<etg::VariableReference>{{}, std::move(*variableReference)};
            predefinedInitialValue.expression = std::move(std::get<etg::Spanned<etg::Expression>>(value));
            triggerMap.predefinedInitialValues.emplace_back(
                etg::Spanned<etg::PredefinedInitialValue>{{}, std::move(predefinedInitialValue)});
        }
        for (const auto& triggerRow: mapContent.triggers) {
            const auto where = "triggers row " + std::to_string(triggerRow.position) + ": ";
            auto parsed = parser.parseTrigger(triggerRow.text);
            if (auto* error = std::get_if<etg::Error>(&parsed)) {
                return where + error->describe();
            }
            auto& trigger = std::get<etg::Spanned<etg::Trigger>>(parsed).node;
            if (trigger.name != triggerRow.name || trigger.categoryName != triggerRow.category ||
                trigger.enabled != triggerRow.enabled || trigger.initiallyOn != triggerRow.initiallyOn) {
                return where + "its name, category or flags are not those of its text";
            }
            triggerMap.triggers.emplace_back(etg::Spanned<etg::Trigger>{{}, std::move(trigger)});
        }
        if (auto problem = this->commit(std::move(triggerMap)); !problem.empty()) {
            return "the trigger set " + problem;
        }
        return "";
    }
}
