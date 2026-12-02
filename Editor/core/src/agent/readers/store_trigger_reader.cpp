#include "agent/readers/store_trigger_reader.h"

#include <algorithm>
#include <cctype>
#include <string>

namespace end_editor::agent {

    namespace {
        std::string lower(std::string_view text) {
            std::string result(text);
            std::transform(result.begin(), result.end(), result.begin(), [](unsigned char character) {
                return char(std::tolower(character));
            });
            return result;
        }

        // The store keeps a function's parameter types comma separated; the answer is a list of them.
        std::vector<std::string> parameterTypes(std::string_view types) {
            std::vector<std::string> parameters;
            while (!types.empty()) {
                const auto comma = types.find(',');
                parameters.emplace_back(types.substr(0, comma));
                if (comma == std::string_view::npos) {
                    break;
                }
                types.remove_prefix(comma + 1);
            }
            return parameters;
        }

        TriggerRunError triggerRunError(MapTriggerRunErrorRow&& mapTriggerRunErrorRow) {
            return TriggerRunError{std::move(mapTriggerRunErrorRow.triggerName),
                                   std::move(mapTriggerRunErrorRow.subject),
                                   std::move(mapTriggerRunErrorRow.linePath),
                                   mapTriggerRunErrorRow.line,
                                   mapTriggerRunErrorRow.column,
                                   mapTriggerRunErrorRow.length,
                                   mapTriggerRunErrorRow.frame,
                                   std::move(mapTriggerRunErrorRow.kind),
                                   std::move(mapTriggerRunErrorRow.message)};
        }
    }

    StoreTriggerReader::StoreTriggerReader(Storage& storage) : storage(storage) {}

    TriggerOverview StoreTriggerReader::triggerOverview() const {
        using namespace sqlite_orm;
        TriggerOverview triggerOverview;
        for (auto& mapTriggerCategoryRow:
             this->storage.iterate<MapTriggerCategoryRow>(order_by(&MapTriggerCategoryRow::position))) {
            triggerOverview.triggerCategories.push_back(TriggerCategory{std::move(mapTriggerCategoryRow.name),
                                                                        mapTriggerCategoryRow.triggerCount,
                                                                        mapTriggerCategoryRow.purple});
        }
        for (auto& mapTriggerRow: this->storage.iterate<MapTriggerRow>(order_by(&MapTriggerRow::position))) {
            triggerOverview.triggerSummaries.push_back(TriggerSummary{std::move(mapTriggerRow.name),
                                                                      std::move(mapTriggerRow.category),
                                                                      mapTriggerRow.enabled,
                                                                      mapTriggerRow.initiallyOn,
                                                                      std::move(mapTriggerRow.comment),
                                                                      mapTriggerRow.eventCount,
                                                                      mapTriggerRow.conditionCount,
                                                                      mapTriggerRow.actionCount,
                                                                      mapTriggerRow.errorCount,
                                                                      mapTriggerRow.purple,
                                                                      mapTriggerRow.failed,
                                                                      mapTriggerRow.position});
        }
        for (auto& mapTriggerVariableRow:
             this->storage.iterate<MapTriggerVariableRow>(order_by(&MapTriggerVariableRow::position))) {
            triggerOverview.triggerVariables.push_back(TriggerVariable{std::move(mapTriggerVariableRow.name),
                                                                       std::move(mapTriggerVariableRow.type),
                                                                       std::move(mapTriggerVariableRow.initialValue),
                                                                       std::move(mapTriggerVariableRow.error),
                                                                       mapTriggerVariableRow.purple});
        }
        for (auto& mapPredefinedVariableRow:
             this->storage.iterate<MapPredefinedVariableRow>(order_by(&MapPredefinedVariableRow::id))) {
            triggerOverview.predefinedVariables.push_back(
                PredefinedVariable{std::move(mapPredefinedVariableRow.reference),
                                   std::move(mapPredefinedVariableRow.label),
                                   std::move(mapPredefinedVariableRow.defaultValue),
                                   std::move(mapPredefinedVariableRow.initialValue),
                                   std::move(mapPredefinedVariableRow.error),
                                   mapPredefinedVariableRow.purple});
        }
        for (auto& mapTriggerErrorRow: this->storage.iterate<MapTriggerErrorRow>(order_by(&MapTriggerErrorRow::id))) {
            triggerOverview.triggerSetErrors.push_back(TriggerSetError{std::move(mapTriggerErrorRow.subject),
                                                                       std::move(mapTriggerErrorRow.linePath),
                                                                       mapTriggerErrorRow.line,
                                                                       mapTriggerErrorRow.column,
                                                                       std::move(mapTriggerErrorRow.message)});
        }
        for (auto& mapTriggerRunErrorRow:
             this->storage.iterate<MapTriggerRunErrorRow>(order_by(&MapTriggerRunErrorRow::id))) {
            triggerOverview.triggerRunErrors.push_back(triggerRunError(std::move(mapTriggerRunErrorRow)));
        }
        return triggerOverview;
    }

    std::optional<TriggerDetail> StoreTriggerReader::triggerDetail(std::string_view name) const {
        using namespace sqlite_orm;
        auto found =
            this->storage.get_all<MapTriggerRow>(where(c(&MapTriggerRow::name) == std::string(name)), limit(1));
        if (found.empty()) {
            return std::nullopt;
        }
        auto& mapTriggerRow = found.front();
        TriggerDetail triggerDetail;
        triggerDetail.name = std::move(mapTriggerRow.name);
        triggerDetail.category = std::move(mapTriggerRow.category);
        triggerDetail.enabled = mapTriggerRow.enabled;
        triggerDetail.initiallyOn = mapTriggerRow.initiallyOn;
        triggerDetail.comment = std::move(mapTriggerRow.comment);
        triggerDetail.text = std::move(mapTriggerRow.text);
        triggerDetail.errors = mapTriggerRow.errorCount;
        triggerDetail.failed = mapTriggerRow.failed;
        for (auto& mapTriggerLineRow:
             this->storage.iterate<MapTriggerLineRow>(where(c(&MapTriggerLineRow::triggerId) == mapTriggerRow.id),
                                                      order_by(&MapTriggerLineRow::position))) {
            TriggerLine triggerLine;
            triggerLine.kind = std::move(mapTriggerLineRow.kind);
            triggerLine.section = std::move(mapTriggerLineRow.section);
            triggerLine.path = std::move(mapTriggerLineRow.path);
            triggerLine.depth = mapTriggerLineRow.depth;
            triggerLine.enabled = mapTriggerLineRow.enabled;
            triggerLine.text = std::move(mapTriggerLineRow.text);
            triggerLine.phrase = std::move(mapTriggerLineRow.phrase);
            triggerLine.error = std::move(mapTriggerLineRow.error);
            triggerLine.runError = std::move(mapTriggerLineRow.runError);
            for (auto& mapTriggerPartRow:
                 this->storage.iterate<MapTriggerPartRow>(where(c(&MapTriggerPartRow::lineId) == mapTriggerLineRow.id),
                                                          order_by(&MapTriggerPartRow::position))) {
                TriggerPart triggerPart;
                triggerPart.text = std::move(mapTriggerPartRow.text);
                // Plain text has no path; a piece of an argument has the argument's.
                if (!mapTriggerPartRow.path.empty()) {
                    triggerPart.path = std::move(mapTriggerPartRow.path);
                    triggerPart.valueType = std::move(mapTriggerPartRow.valueType);
                    triggerPart.slot = std::move(mapTriggerPartRow.slot);
                    triggerPart.textForm = std::move(mapTriggerPartRow.textForm);
                }
                triggerLine.triggerParts.push_back(std::move(triggerPart));
            }
            triggerDetail.triggerLines.push_back(std::move(triggerLine));
        }
        for (auto& mapTriggerErrorRow:
             this->storage.iterate<MapTriggerErrorRow>(where(c(&MapTriggerErrorRow::triggerId) == mapTriggerRow.id),
                                                       order_by(&MapTriggerErrorRow::id))) {
            triggerDetail.triggerLineErrors.push_back(TriggerLineError{std::move(mapTriggerErrorRow.linePath),
                                                                       mapTriggerErrorRow.line,
                                                                       mapTriggerErrorRow.column,
                                                                       mapTriggerErrorRow.length,
                                                                       std::move(mapTriggerErrorRow.message)});
        }
        for (auto& mapTriggerRunErrorRow: this->storage.iterate<MapTriggerRunErrorRow>(
                 where(c(&MapTriggerRunErrorRow::triggerId) == mapTriggerRow.id),
                 order_by(&MapTriggerRunErrorRow::id))) {
            triggerDetail.triggerRunErrors.push_back(triggerRunError(std::move(mapTriggerRunErrorRow)));
        }
        return triggerDetail;
    }

    std::vector<TriggerFunction> StoreTriggerReader::triggerFunctions(std::string_view search) const {
        using namespace sqlite_orm;
        const auto needle = lower(search);
        std::vector<TriggerFunction> triggerFunctions;
        for (auto& triggerFunctionRow: this->storage.iterate<TriggerFunctionRow>(order_by(&TriggerFunctionRow::id))) {
            // The phrase too: it is what a line reads ("Every 5 seconds of game time").
            if (!needle.empty() &&
                lower(triggerFunctionRow.functionId + " " + triggerFunctionRow.name + " " +
                      triggerFunctionRow.category + " " + triggerFunctionRow.phrase + " " + triggerFunctionRow.hint)
                        .find(needle) == std::string::npos) {
                continue;
            }
            triggerFunctions.push_back(TriggerFunction{std::move(triggerFunctionRow.functionId),
                                                       std::move(triggerFunctionRow.kind),
                                                       std::move(triggerFunctionRow.category),
                                                       std::move(triggerFunctionRow.name),
                                                       std::move(triggerFunctionRow.phrase),
                                                       std::move(triggerFunctionRow.hint),
                                                       std::move(triggerFunctionRow.help),
                                                       parameterTypes(triggerFunctionRow.parameterTypes),
                                                       std::move(triggerFunctionRow.returnType),
                                                       std::move(triggerFunctionRow.defaultText)});
        }
        return triggerFunctions;
    }
}
