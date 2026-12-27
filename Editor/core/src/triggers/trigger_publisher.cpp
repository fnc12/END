#include "trigger_publisher.h"

#include "engine_term_help.h"
#include "line_parser.h"
#include "line_printer.h"
#include "phrase_builder.h"

#include "overloaded.h"

#include "end_triggers/printer.h"
#include "end_triggers/value_type_help.h"

#include <charconv>
#include <map>
#include <optional>

namespace end_editor {

    namespace {
        // The first error of each text line of one part of the set.
        using ErrorsByLine = std::multimap<std::uint32_t, const etg::Error*>;

        // The last test play's first runtime error message at each line path of one trigger.
        using RunErrorsByPath = std::map<std::string, std::string, std::less<>>;

        // The line rows of one trigger by their path.
        using LineIdsByPath = std::map<std::string, std::int64_t, std::less<>>;

        // The index in "variables/3", "initials/0" of a start value's path with that prefix.
        std::optional<std::size_t> startValueIndex(std::string_view linePath, std::string_view prefix) {
            if (!linePath.starts_with(prefix)) {
                return std::nullopt;
            }
            const std::string_view digits = linePath.substr(prefix.size());
            std::size_t index = 0;
            const auto [at, error] = std::from_chars(digits.data(), digits.data() + digits.size(), index);
            if (digits.empty() || error != std::errc() || at != digits.data() + digits.size()) {
                return std::nullopt;
            }
            return index;
        }

        std::string firstError(const ErrorsByLine& errorsByLine, std::uint32_t line) {
            const auto found = errorsByLine.find(line);
            if (found == errorsByLine.end()) {
                return "";
            }
            return found->second->message;
        }

        // Writes one trigger's rows: its section headers and lines, depth first.
        class LineWriter {
          public:
            LineWriter(Storage& storage,
                       const etg::TriggerMap& triggerMap,
                       const etg::FunctionTable& functionTable,
                       std::int64_t triggerId,
                       const ErrorsByLine& errorsByLine,
                       const RunErrorsByPath& runErrorsByPath) :
                storage(storage), phraseBuilder(triggerMap, functionTable), lineParser(functionTable),
                linePrinter(functionTable), engineTermHelp(functionTable), triggerId(triggerId),
                errorsByLine(errorsByLine), runErrorsByPath(runErrorsByPath) {}

            void write(const etg::Trigger& trigger) {
                this->header("events", "Events", "events/0", "events/" + std::to_string(trigger.events.size()), 0);
                for (std::size_t index = 0; index < trigger.events.size(); ++index) {
                    const LinePath linePath{TriggerSection::events, index, {}};
                    std::visit(Overloaded{[&](const etg::Spanned<etg::Event>& event) {
                                              this->line(linePath,
                                                         "event",
                                                         this->linePrinter.print(event.node),
                                                         this->phraseBuilder.build(event.node, linePath.describe()),
                                                         event.sourceSpan.line,
                                                         0,
                                                         this->engineTermHelp.of(event.node));
                                          },
                                          [&](const etg::Spanned<etg::Comment>& comment) {
                                              this->comment(linePath, comment.node, comment.sourceSpan.line, 0);
                                          }},
                               trigger.events.at(index));
                }
                this->header("conditions",
                             "Conditions",
                             "conditions/0",
                             "conditions/" + std::to_string(trigger.conditions.size()),
                             0);
                for (std::size_t index = 0; index < trigger.conditions.size(); ++index) {
                    const LinePath linePath{TriggerSection::conditions, index, {}};
                    std::visit(Overloaded{[&](const etg::Spanned<etg::Condition>& condition) {
                                              this->line(linePath,
                                                         "condition",
                                                         this->linePrinter.print(condition.node),
                                                         this->phraseBuilder.build(condition.node, linePath.describe()),
                                                         condition.sourceSpan.line,
                                                         0,
                                                         this->engineTermHelp.of(condition.node));
                                          },
                                          [&](const etg::Spanned<etg::Comment>& comment) {
                                              this->comment(linePath, comment.node, comment.sourceSpan.line, 0);
                                          }},
                               trigger.conditions.at(index));
                }
                this->header("actions", "Actions", "actions/0", "actions/" + std::to_string(trigger.actions.size()), 0);
                this->actions(trigger.actions, nullptr, IfBranch::thenActions, 0);
            }

            // The text line of every line written, and its path: where an error is.
            const std::map<std::uint32_t, std::string>& paths() const {
                return this->linePaths;
            }

            // The row of every line written, by its path (where a runtime error is), taken once written.
            LineIdsByPath takeLineIds() {
                return std::move(this->lineIdsByPath);
            }

          private:
            void header(std::string_view section,
                        std::string_view title,
                        std::string path,
                        std::string addPath,
                        int depth,
                        std::string_view kind = "section") {
                MapTriggerLineRow row;
                row.triggerId = this->triggerId;
                row.position = this->position++;
                row.section = std::string(section);
                row.kind = std::string(kind);
                row.dropPath = path;
                row.path = std::move(path);
                row.addPath = std::move(addPath);
                row.depth = depth;
                row.phrase = std::string(title);
                this->storage.insert(row);
            }

            std::int64_t line(const LinePath& linePath,
                              std::string_view kind,
                              std::string text,
                              std::vector<PhrasePart> phraseParts,
                              std::uint32_t sourceLine,
                              int depth,
                              std::string help,
                              bool enabled = true) {
                auto dropPath = linePath;
                if (dropPath.blockSteps.empty()) {
                    ++dropPath.index;
                } else {
                    ++dropPath.blockSteps.back().index;
                }
                MapTriggerLineRow row;
                row.triggerId = this->triggerId;
                row.position = this->position++;
                row.section = std::string(triggerSectionName(linePath.triggerSection));
                row.kind = std::string(kind);
                row.path = linePath.describe();
                row.dropPath = dropPath.describe();
                row.depth = depth;
                row.enabled = enabled;
                row.text = std::move(text);
                row.phrase = this->phraseBuilder.join(phraseParts);
                row.help = std::move(help);
                row.error = firstError(this->errorsByLine, sourceLine);
                if (const auto runError = this->runErrorsByPath.find(row.path);
                    runError != this->runErrorsByPath.end()) {
                    row.runError = runError->second;
                }
                this->linePaths.emplace(sourceLine, row.path);
                const auto lineId = this->storage.insert(row);
                this->lineIdsByPath.emplace(row.path, lineId);
                int partPosition = 0;
                for (auto& phrasePart: phraseParts) {
                    MapTriggerPartRow part;
                    part.lineId = lineId;
                    part.position = partPosition++;
                    part.text = std::move(phrasePart.text);
                    part.path = std::move(phrasePart.path);
                    part.valueType = std::move(phrasePart.valueType);
                    part.slot = std::move(phrasePart.slot);
                    part.textForm = std::move(phrasePart.textForm);
                    part.depth = phrasePart.depth;
                    if (const auto valueType = etg::valueTypeFromName(part.valueType)) {
                        part.help = std::string(etg::valueTypeHelp(*valueType));
                    }
                    this->storage.insert(part);
                }
                return lineId;
            }

            // A comment, or a line turned off: a comment that reads as a line of its section.
            void comment(const LinePath& linePath, const etg::Comment& comment, std::uint32_t sourceLine, int depth) {
                const auto text = this->linePrinter.print(comment);
                auto parsed = this->lineParser.parse(linePath.triggerSection, comment.text);
                if (auto* triggerLine = std::get_if<TriggerLine>(&parsed);
                    triggerLine && !std::holds_alternative<etg::Comment>(triggerLine->node)) {
                    const auto path = linePath.describe();
                    auto phraseParts = std::visit(Overloaded{[&](const etg::Event& event) {
                                                                 return this->phraseBuilder.build(event, path);
                                                             },
                                                             [&](const etg::Condition& condition) {
                                                                 return this->phraseBuilder.build(condition, path);
                                                             },
                                                             [&](const etg::Action& action) {
                                                                 return this->phraseBuilder.build(action, path);
                                                             },
                                                             [](const etg::Comment&) {
                                                                 return std::vector<PhrasePart>();
                                                             }},
                                                  triggerLine->node);
                    this->line(linePath,
                               std::visit(Overloaded{[](const etg::Event&) {
                                                         return std::string_view("event");
                                                     },
                                                     [](const etg::Condition&) {
                                                         return std::string_view("condition");
                                                     },
                                                     [](const etg::Action& action) {
                                                         if (std::holds_alternative<etg::SetVariable>(action.node)) {
                                                             return std::string_view("set");
                                                         }
                                                         return std::string_view("action");
                                                     },
                                                     [](const etg::Comment&) {
                                                         return std::string_view("comment");
                                                     }},
                                          triggerLine->node),
                               text,
                               this->phraseBuilder.plain(std::move(phraseParts)),
                               sourceLine,
                               depth,
                               std::visit(Overloaded{[&](const etg::Comment&) {
                                                         return std::string();
                                                     },
                                                     [&](const auto& node) {
                                                         return this->engineTermHelp.of(node);
                                                     }},
                                          triggerLine->node),
                               false);
                    return;
                }
                PhrasePart phrasePart;
                phrasePart.text = text;
                this->line(linePath, "comment", text, {phrasePart}, sourceLine, depth, "");
            }

            void actions(const std::vector<etg::Spanned<etg::Action>>& actions,
                         const LinePath* parent,
                         IfBranch ifBranch,
                         int depth) {
                for (std::size_t index = 0; index < actions.size(); ++index) {
                    LinePath linePath{TriggerSection::actions, index, {}};
                    if (parent) {
                        linePath = *parent;
                        linePath.blockSteps.push_back(BlockStep{ifBranch, index});
                    }
                    const auto& action = actions.at(index);
                    const auto sourceLine = action.sourceSpan.line;
                    if (const auto* comment = std::get_if<etg::Comment>(&action.node.node)) {
                        this->comment(linePath, *comment, sourceLine, depth);
                        continue;
                    }
                    const auto path = linePath.describe();
                    std::string_view kind = "action";
                    if (std::holds_alternative<etg::SetVariable>(action.node.node)) {
                        kind = "set";
                    }
                    const auto* ifThenElse = std::get_if<etg::IfThenElse>(&action.node.node);
                    if (ifThenElse) {
                        kind = "if";
                    }
                    this->line(linePath,
                               kind,
                               this->linePrinter.print(action.node),
                               this->phraseBuilder.build(action.node, path),
                               sourceLine,
                               depth,
                               this->engineTermHelp.of(action.node));
                    if (ifThenElse) {
                        this->header("actions",
                                     "Then",
                                     path + "/then/0",
                                     path + "/then/" + std::to_string(ifThenElse->thenActions.size()),
                                     depth + 1,
                                     "then");
                        this->actions(ifThenElse->thenActions, &linePath, IfBranch::thenActions, depth + 1);
                        this->header("actions",
                                     "Else",
                                     path + "/else/0",
                                     path + "/else/" + std::to_string(ifThenElse->elseActions.size()),
                                     depth + 1,
                                     "else");
                        this->actions(ifThenElse->elseActions, &linePath, IfBranch::elseActions, depth + 1);
                    }
                }
            }

            Storage& storage;
            PhraseBuilder phraseBuilder;
            LineParser lineParser;
            LinePrinter linePrinter;
            EngineTermHelp engineTermHelp;
            std::int64_t triggerId = 0;
            const ErrorsByLine& errorsByLine;
            const RunErrorsByPath& runErrorsByPath;
            int position = 0;
            std::map<std::uint32_t, std::string> linePaths;
            LineIdsByPath lineIdsByPath;
        };

        std::string_view functionKindName(etg::FunctionKind functionKind) {
            switch (functionKind) {
                case etg::FunctionKind::event:
                    return "event";
                case etg::FunctionKind::call:
                    return "call";
                case etg::FunctionKind::action:
                    break;
            }
            return "action";
        }
    }

    TriggerPublisher::TriggerPublisher(Storage& storage, const etg::FunctionTable& functionTable) :
        storage(storage), functionTable(functionTable) {}

    void TriggerPublisher::clear() const {
        this->storage.remove_all<MapTriggerPartRow>();
        this->storage.remove_all<MapTriggerLineRow>();
        this->storage.remove_all<MapTriggerErrorRow>();
        this->storage.remove_all<MapTriggerRunErrorRow>();
        this->storage.remove_all<MapTriggerRow>();
        this->storage.remove_all<MapTriggerCategoryRow>();
        this->storage.remove_all<MapTriggerVariableRow>();
        this->storage.remove_all<MapPredefinedVariableRow>();
        this->storage.remove_all<MapTriggerPresetRow>();
    }

    void TriggerPublisher::publishFunctions() const {
        this->storage.remove_all<TriggerFunctionRow>();
        for (const auto& functionEntry: this->functionTable.functions()) {
            this->publishFunction(functionEntry, functionEntry.functionKind);
            if (functionEntry.usableAsAction) {
                this->publishFunction(functionEntry, etg::FunctionKind::action);
            }
        }
    }

    void TriggerPublisher::publishFunction(const etg::FunctionEntry& functionEntry,
                                           etg::FunctionKind functionKind) const {
        TriggerFunctionRow row;
        row.functionId = std::string(functionEntry.id);
        row.kind = std::string(functionKindName(functionKind));
        row.category = std::string(functionEntry.category);
        row.name = std::string(functionEntry.name);
        row.phrase = std::string(functionEntry.phrase);
        row.hint = std::string(functionEntry.hint);
        row.help = std::string(functionEntry.help);
        row.defaultText = std::string(functionEntry.id) + "(";
        for (std::size_t index = 0; index < functionEntry.parameters.size(); ++index) {
            const auto& parameter = functionEntry.parameters[index];
            if (index > 0) {
                row.parameterTypes += ',';
                row.defaultText += ", ";
            }
            row.parameterTypes += etg::valueTypeName(parameter.valueType);
            row.defaultText += parameter.defaultText;
        }
        row.defaultText += ")";
        if (functionKind == etg::FunctionKind::call) {
            row.returnType = std::string(etg::valueTypeName(functionEntry.returnValueType));
        }
        if (etg::contains(functionEntry.gameSet, etg::Game::zeroHour)) {
            row.games = "zero_hour";
        }
        if (etg::contains(functionEntry.gameSet, etg::Game::generals)) {
            row.games += row.games.empty() ? "generals" : ",generals";
        }
        this->storage.insert(row);
    }

    int TriggerPublisher::publish(const MapTriggers& mapTriggers,
                                  const std::vector<etg::Error>& errors,
                                  const std::vector<PredefinedVariableKey>& predefinedVariableKeys,
                                  const std::vector<TriggerPreset>& triggerPresets,
                                  const std::vector<PlayTriggerError>& playTriggerErrors) const {
        this->clear();
        const auto& triggerMap = mapTriggers.triggerMap();
        const etg::Printer printer(this->functionTable);
        std::map<std::size_t, ErrorsByLine> triggerErrors;
        ErrorsByLine otherErrors;
        for (const auto& error: errors) {
            if (error.triggerIndex) {
                triggerErrors[*error.triggerIndex].emplace(error.sourceSpan.line, &error);
            } else {
                otherErrors.emplace(error.sourceSpan.line, &error);
            }
        }
        int position = 0;
        for (const auto& entry: triggerMap.categories) {
            if (const auto* category = std::get_if<etg::Spanned<etg::Category>>(&entry)) {
                MapTriggerCategoryRow row;
                row.position = position++;
                row.name = category->node.name;
                row.triggerCount =
                    int(std::count_if(triggerMap.triggers.begin(), triggerMap.triggers.end(), [&](const auto& item) {
                        const auto* trigger = std::get_if<etg::Spanned<etg::Trigger>>(&item);
                        return trigger && trigger->node.categoryName == category->node.name;
                    }));
                this->storage.insert(row);
            }
        }
        std::map<std::string, RunErrorsByPath, std::less<>> runErrorsByTrigger;
        for (const auto& playTriggerError: playTriggerErrors) {
            if (!playTriggerError.triggerName.empty()) {
                runErrorsByTrigger[playTriggerError.triggerName].emplace(playTriggerError.linePath,
                                                                         playTriggerError.message);
            }
        }
        // The rows written of each trigger, by its name: its id and its lines.
        std::map<std::string, std::pair<std::int64_t, LineIdsByPath>, std::less<>> writtenTriggers;
        const ErrorsByLine noErrors;
        const RunErrorsByPath noRunErrors;
        position = 0;
        for (std::size_t index = 0; index < triggerMap.triggers.size(); ++index) {
            const auto* spanned = std::get_if<etg::Spanned<etg::Trigger>>(&triggerMap.triggers.at(index));
            if (!spanned) {
                continue;
            }
            const auto& trigger = spanned->node;
            const auto found = triggerErrors.find(index);
            const auto& errorsByLine = found == triggerErrors.end() ? noErrors : found->second;
            MapTriggerRow row;
            row.position = position++;
            row.name = trigger.name;
            row.category = trigger.categoryName;
            row.enabled = trigger.enabled;
            row.initiallyOn = trigger.initiallyOn;
            for (const auto& comment: trigger.comments) {
                if (!row.comment.empty()) {
                    row.comment += '\n';
                }
                row.comment += comment.node.text;
            }
            row.text = mapTriggers.triggerText(trigger);
            row.errorCount = int(errorsByLine.size());
            const auto runErrors = runErrorsByTrigger.find(trigger.name);
            row.failed = runErrors != runErrorsByTrigger.end();
            const auto& runErrorsByPath = row.failed ? runErrors->second : noRunErrors;
            row.eventCount = int(trigger.events.size());
            row.conditionCount = int(trigger.conditions.size());
            row.actionCount = int(trigger.actions.size());
            const auto triggerId = this->storage.insert(row);
            LineWriter lineWriter(this->storage,
                                  triggerMap,
                                  this->functionTable,
                                  triggerId,
                                  errorsByLine,
                                  runErrorsByPath);
            lineWriter.write(trigger);
            writtenTriggers.emplace(trigger.name, std::make_pair(triggerId, lineWriter.takeLineIds()));
            const auto firstLine = spanned->sourceSpan.line;
            for (const auto& [line, error]: errorsByLine) {
                MapTriggerErrorRow errorRow;
                errorRow.triggerId = triggerId;
                errorRow.subject = trigger.name;
                const auto path = lineWriter.paths().find(line);
                if (path != lineWriter.paths().end()) {
                    errorRow.linePath = path->second;
                }
                errorRow.line = line >= firstLine ? int(line - firstLine + 1) : 1;
                errorRow.column = int(error->sourceSpan.column);
                errorRow.length = int(error->sourceSpan.length);
                errorRow.message = error->message;
                this->storage.insert(errorRow);
            }
        }
        // What a start value error is about: the variable, or the predefined variable and its keys.
        std::vector<std::string> variableNames;
        std::vector<std::string> initialReferences;
        position = 0;
        for (const auto& entry: triggerMap.variables) {
            if (const auto* variable = std::get_if<etg::Spanned<etg::Variable>>(&entry)) {
                variableNames.push_back(variable->node.name);
                MapTriggerVariableRow row;
                row.position = position++;
                row.name = variable->node.name;
                row.type = std::string(etg::valueTypeName(variable->node.valueType));
                row.initialValue = printer.print(variable->node.initialExpression.node);
                row.error = firstError(otherErrors, variable->sourceSpan.line);
                this->storage.insert(row);
            }
        }
        // The predefined variables: every key the game data has, then the map's initial values of
        // other keys.
        std::map<std::string, const etg::Spanned<etg::PredefinedInitialValue>*> initials;
        for (const auto& entry: triggerMap.predefinedInitialValues) {
            if (const auto* initial = std::get_if<etg::Spanned<etg::PredefinedInitialValue>>(&entry)) {
                initialReferences.push_back(printer.print(initial->node.variableReference.node));
                initials.emplace(initialReferences.back(), initial);
            }
        }
        const auto writePredefined = [&](std::string_view name,
                                         std::string reference,
                                         std::string label,
                                         std::optional<std::int32_t> defaultValue) {
            const auto* predefined = this->functionTable.findPredefinedVariable(name);
            MapPredefinedVariableRow row;
            row.name = std::string(name);
            row.reference = reference;
            row.label = std::move(label);
            if (predefined) {
                row.displayName = std::string(predefined->displayName);
                row.valueType = std::string(etg::valueTypeName(predefined->valueType));
            }
            if (defaultValue) {
                row.defaultValue = std::to_string(*defaultValue);
            }
            const auto initial = initials.find(reference);
            if (initial != initials.end()) {
                row.initialValue = printer.print(initial->second->node.expression.node);
                row.error = firstError(otherErrors, initial->second->sourceSpan.line);
                // Purple: a start value other than the default (an equal one is never stored).
                row.purple = row.initialValue != row.defaultValue;
                initials.erase(initial);
            }
            this->storage.insert(row);
        };
        for (const auto& predefinedVariableKey: predefinedVariableKeys) {
            writePredefined(predefinedVariableKey.name,
                            predefinedVariableKey.reference,
                            predefinedVariableKey.label,
                            predefinedVariableKey.defaultValue);
        }
        while (!initials.empty()) {
            const auto first = initials.begin();
            const auto& variableReference = first->second->node.variableReference.node;
            writePredefined(variableReference.name, first->first, first->first, std::nullopt);
        }
        for (const auto& triggerPreset: triggerPresets) {
            this->storage.insert(
                MapTriggerPresetRow{0, triggerPreset.valueType, triggerPreset.label, triggerPreset.textForm});
        }
        for (const auto& playTriggerError: playTriggerErrors) {
            MapTriggerRunErrorRow row;
            row.triggerName = playTriggerError.triggerName;
            row.subject = playTriggerError.triggerName;
            row.linePath = playTriggerError.linePath;
            row.line = playTriggerError.line;
            row.column = playTriggerError.column;
            row.length = playTriggerError.length;
            row.frame = playTriggerError.frame;
            row.kind = std::string(etg::runtimeErrorKindName(playTriggerError.runtimeErrorKind));
            row.message = playTriggerError.message;
            if (!playTriggerError.triggerName.empty()) {
                const auto written = writtenTriggers.find(playTriggerError.triggerName);
                if (written != writtenTriggers.end()) {
                    row.triggerId = written->second.first;
                    const auto lineId = written->second.second.find(playTriggerError.linePath);
                    if (lineId != written->second.second.end()) {
                        row.lineId = lineId->second;
                    }
                }
            } else if (const auto variableIndex = startValueIndex(playTriggerError.linePath, "variables/");
                       variableIndex && *variableIndex < variableNames.size()) {
                row.subject = variableNames.at(*variableIndex);
            } else if (const auto initialIndex = startValueIndex(playTriggerError.linePath, "initials/");
                       initialIndex && *initialIndex < initialReferences.size()) {
                row.subject = initialReferences.at(*initialIndex);
            }
            this->storage.insert(row);
        }
        return int(errors.size());
    }
}
