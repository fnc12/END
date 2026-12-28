#include "check_pass.h"

#include "end_triggers/death_type_names.h"
#include "end_triggers/difficulty_names.h"
#include "end_triggers/fixed_point.h"
#include "end_triggers/format_version.h"
#include "end_triggers/keywords.h"
#include "end_triggers/kind_of_names.h"
#include "end_triggers/node_comparator.h"
#include "end_triggers/object_status_names.h"
#include "end_triggers/radar_event_type_names.h"

#include <algorithm>
#include <utility>
#include <variant>

namespace etg {

    namespace {
        std::string quote(std::string_view name) {
            return "'" + std::string(name) + "'";
        }

        std::string_view kindName(FunctionKind functionKind) {
            switch (functionKind) {
                case FunctionKind::event:
                    return "an event";
                case FunctionKind::call:
                    return "a value";
                default:
                    return "an action";
            }
        }

        std::string argumentName(std::size_t index) {
            return "argument " + std::to_string(index + 1);
        }

        std::string typeText(ValueType valueType) {
            return std::string(valueTypeName(valueType));
        }

        // The variable types of a format version. 1: what the first map needs, and player for start_player(N)
        // (5.4). 2: object, position and fixed too, starting from no_object(), no_position(), a waypoint or a
        // number (END-SANDWORM-PLAN.md 5.1, 5.5). The other types have no constant to start from yet.
        bool isVariableType(ValueType valueType, std::uint32_t formatVersion) {
            if (valueType == ValueType::object || valueType == ValueType::position || valueType == ValueType::fixed) {
                return formatVersion >= 2;
            }
            return valueType == ValueType::integer || valueType == ValueType::boolean || valueType == ValueType::player;
        }

        // Whether an entry before index of a list holds an item of type Item that matches.
        template<class Item, class Entry, class Matches>
        bool anyBefore(const std::vector<Entry>& entries, std::size_t index, Matches matches) {
            for (std::size_t earlier = 0; earlier < index; ++earlier) {
                const Spanned<Item>* item = std::get_if<Spanned<Item>>(&entries.at(earlier));
                if (item && matches(item->node)) {
                    return true;
                }
            }
            return false;
        }

        const MapNames& everyNameExists() {
            static const MapNames mapNames;
            return mapNames;
        }
    }

    CheckPass::CheckPass(const TriggerMap& triggerMap, const CheckOptions& checkOptions) :
        triggerMap(triggerMap),
        functionTable(checkOptions.functionTable ? *checkOptions.functionTable : builtInFunctionTable()),
        game(checkOptions.game), mapNames(checkOptions.mapNames ? *checkOptions.mapNames : everyNameExists()),
        printer(this->functionTable) {}

    std::vector<Error> CheckPass::run() {
        this->checkCategories();
        this->checkVariables();
        this->checkPredefinedInitialValues();
        for (std::size_t index = 0; index < this->triggerMap.triggers.size(); ++index) {
            const Spanned<Trigger>* trigger = std::get_if<Spanned<Trigger>>(&this->triggerMap.triggers.at(index));
            if (!trigger) {
                continue;
            }
            this->currentTriggerIndex = index;
            this->checkTrigger(*trigger);
            this->currentTriggerIndex.reset();
        }
        return std::move(this->errors);
    }

    void CheckPass::report(ErrorKind errorKind, SourceSpan sourceSpan, std::string message) {
        this->errors.push_back(Error{errorKind, sourceSpan, std::move(message), this->currentTriggerIndex});
    }

    const Variable* CheckPass::findUserVariable(std::string_view name) const {
        for (const std::variant<Spanned<Variable>, Spanned<Comment>>& entry: this->triggerMap.variables) {
            const Spanned<Variable>* variable = std::get_if<Spanned<Variable>>(&entry);
            if (variable && variable->node.name == name) {
                return &variable->node;
            }
        }
        return nullptr;
    }

    bool CheckPass::hasTrigger(std::string_view name) const {
        const auto& triggers = this->triggerMap.triggers;
        return anyBefore<Trigger>(triggers, triggers.size(), [name](const Trigger& trigger) {
            return trigger.name == name;
        });
    }

    bool CheckPass::hasCategory(std::string_view name) const {
        const auto& categories = this->triggerMap.categories;
        return anyBefore<Category>(categories, categories.size(), [name](const Category& category) {
            return category.name == name;
        });
    }

    void CheckPass::checkCategories() {
        const auto& categories = this->triggerMap.categories;
        for (std::size_t index = 0; index < categories.size(); ++index) {
            const Spanned<Category>* spannedCategory = std::get_if<Spanned<Category>>(&categories.at(index));
            if (!spannedCategory) {
                continue;
            }
            const Category* category = &spannedCategory->node;
            const SourceSpan sourceSpan = spannedCategory->sourceSpan;
            const auto sameName = [category](const Category& earlierCategory) {
                return earlierCategory.name == category->name;
            };
            if (category->name.empty()) {
                this->report(ErrorKind::invalidName, sourceSpan, "a category needs a name");
            } else if (anyBefore<Category>(categories, index, sameName)) {
                this->report(ErrorKind::duplicateName,
                             sourceSpan,
                             "category " + quote(category->name) + " is given twice");
            }
        }
    }

    void CheckPass::checkVariables() {
        const auto& variables = this->triggerMap.variables;
        for (std::size_t index = 0; index < variables.size(); ++index) {
            const Spanned<Variable>* spannedVariable = std::get_if<Spanned<Variable>>(&variables.at(index));
            if (!spannedVariable) {
                continue;
            }
            const Variable* variable = &spannedVariable->node;
            const SourceSpan sourceSpan = spannedVariable->sourceSpan;
            const auto sameName = [variable](const Variable& earlierVariable) {
                return earlierVariable.name == variable->name;
            };
            if (!isVariableName(variable->name)) {
                this->report(ErrorKind::invalidName,
                             sourceSpan,
                             quote(variable->name) + " cannot be a variable's name");
            } else if (anyBefore<Variable>(variables, index, sameName)) {
                this->report(ErrorKind::duplicateName,
                             sourceSpan,
                             "variable " + quote(variable->name) + " is given twice");
            } else if (this->functionTable.findPredefinedVariable(variable->name)) {
                this->report(ErrorKind::duplicateName,
                             sourceSpan,
                             quote(variable->name) + " is the name of a predefined variable");
            }
            if (!isVariableType(variable->valueType, this->triggerMap.formatVersion)) {
                this->report(ErrorKind::notAVariableType,
                             sourceSpan,
                             "variables cannot be of type " + typeText(variable->valueType) + " in format version " +
                                 std::to_string(this->triggerMap.formatVersion));
                continue;
            }
            const SourceSpan initialSourceSpan = variable->initialExpression.sourceSpan;
            const ExpressionFacts initialFacts = this->readAs(variable->initialExpression,
                                                              this->checkExpression(variable->initialExpression),
                                                              variable->valueType);
            if (!initialFacts.valueType) {
                continue;
            }
            if (*initialFacts.valueType != variable->valueType) {
                this->report(ErrorKind::typeMismatch,
                             initialSourceSpan,
                             "the initial value of " + quote(variable->name) + " must be " +
                                 typeText(variable->valueType) + ", not " + typeText(*initialFacts.valueType));
            } else if (initialFacts.constness == Constness::none) {
                this->report(ErrorKind::notConstant,
                             initialSourceSpan,
                             "the initial value of " + quote(variable->name) + " must be a constant");
            }
        }
    }

    void CheckPass::checkPredefinedInitialValues() {
        const auto& initialValues = this->triggerMap.predefinedInitialValues;
        for (std::size_t index = 0; index < initialValues.size(); ++index) {
            const auto* spannedInitialValue = std::get_if<Spanned<PredefinedInitialValue>>(&initialValues.at(index));
            if (!spannedInitialValue) {
                continue;
            }
            const PredefinedInitialValue& initialValue = spannedInitialValue->node;
            const SourceSpan sourceSpan = spannedInitialValue->sourceSpan;
            const VariableReference& variableReference = initialValue.variableReference.node;
            if (!this->functionTable.findPredefinedVariable(variableReference.name)) {
                this->report(ErrorKind::unknownVariable,
                             sourceSpan,
                             quote(variableReference.name) + " is not a predefined variable");
                continue;
            }
            // The same variable and keys, wherever they were written.
            const auto sameVariable = [&initialValue](const PredefinedInitialValue& earlierInitialValue) {
                return earlierInitialValue.variableReference.compareNodes(initialValue.variableReference);
            };
            if (anyBefore<PredefinedInitialValue>(initialValues, index, sameVariable)) {
                this->report(ErrorKind::duplicateName,
                             sourceSpan,
                             "the initial value of " + quote(variableReference.name) +
                                 " with these keys is given twice");
            }
            const ExpressionFacts valueFacts =
                this->checkWrite(variableReference, initialValue.expression, sourceSpan, false, true);
            if (valueFacts.valueType && valueFacts.constness == Constness::none) {
                this->report(ErrorKind::notConstant,
                             initialValue.expression.sourceSpan,
                             "an initial value must be a constant");
            }
        }
    }

    void CheckPass::checkTrigger(const Spanned<Trigger>& spannedTrigger) {
        const Trigger& trigger = spannedTrigger.node;
        const SourceSpan sourceSpan = spannedTrigger.sourceSpan;
        const auto& triggers = this->triggerMap.triggers;
        const auto sameName = [&trigger](const Trigger& earlierTrigger) {
            return earlierTrigger.name == trigger.name;
        };
        if (trigger.name.empty()) {
            this->report(ErrorKind::invalidName, sourceSpan, "a trigger needs a name");
        } else if (anyBefore<Trigger>(triggers, *this->currentTriggerIndex, sameName)) {
            this->report(ErrorKind::duplicateName, sourceSpan, "trigger " + quote(trigger.name) + " is given twice");
        }
        if (!trigger.categoryName.empty() && !this->hasCategory(trigger.categoryName)) {
            this->report(ErrorKind::unknownCategory, sourceSpan, "no category " + quote(trigger.categoryName));
        }

        this->providedResponses = this->responsesOfEvents(trigger);
        for (const std::variant<Spanned<Event>, Spanned<Comment>>& entry: trigger.events) {
            if (const Spanned<Event>* event = std::get_if<Spanned<Event>>(&entry)) {
                this->checkStatementCall(event->node.call, event->sourceSpan, FunctionKind::event);
            }
        }
        for (const std::variant<Spanned<Condition>, Spanned<Comment>>& entry: trigger.conditions) {
            const Spanned<Condition>* condition = std::get_if<Spanned<Condition>>(&entry);
            if (!condition) {
                continue;
            }
            const ExpressionFacts conditionFacts =
                this->checkExpression(condition->node.expression, condition->sourceSpan);
            if (conditionFacts.valueType && *conditionFacts.valueType != ValueType::boolean) {
                this->report(ErrorKind::typeMismatch,
                             condition->sourceSpan,
                             "a condition must be boolean, not " + typeText(*conditionFacts.valueType));
            }
        }
        this->checkActions(trigger.actions);
        this->providedResponses = Responses::none;
    }

    Responses CheckPass::responsesOfEvents(const Trigger& trigger) const {
        std::optional<Responses> responses;
        for (const std::variant<Spanned<Event>, Spanned<Comment>>& entry: trigger.events) {
            const Spanned<Event>* event = std::get_if<Spanned<Event>>(&entry);
            if (!event) {
                continue;
            }
            const Responses given = this->functionTable.at(event->node.call.functionId).providedResponses;
            if (responses) {
                responses = *responses & given;
            } else {
                responses = given;
            }
        }
        return responses.value_or(Responses::none);
    }

    void CheckPass::checkActions(const std::vector<Spanned<Action>>& actions) {
        for (const Spanned<Action>& action: actions) {
            const SourceSpan sourceSpan = action.sourceSpan;
            if (const Call* call = std::get_if<Call>(&action.node.node)) {
                this->checkStatementCall(*call, sourceSpan, FunctionKind::action);
            } else if (const SetVariable* setVariable = std::get_if<SetVariable>(&action.node.node)) {
                this->checkWrite(setVariable->variableReference.node, setVariable->expression, sourceSpan, true, false);
            } else if (const IfThenElse* ifThenElse = std::get_if<IfThenElse>(&action.node.node)) {
                const Spanned<Expression>& conditionExpression = ifThenElse->conditionExpression;
                const ExpressionFacts conditionFacts = this->checkExpression(conditionExpression);
                if (conditionFacts.valueType && *conditionFacts.valueType != ValueType::boolean) {
                    this->report(ErrorKind::typeMismatch,
                                 conditionExpression.sourceSpan,
                                 "an if condition must be boolean, not " + typeText(*conditionFacts.valueType));
                }
                this->checkActions(ifThenElse->thenActions);
                this->checkActions(ifThenElse->elseActions);
            }
        }
    }

    ExpressionFacts CheckPass::checkWrite(const VariableReference& variableReference,
                                          const Spanned<Expression>& expression,
                                          SourceSpan statementSourceSpan,
                                          bool userVariableAllowed,
                                          bool constantKeys) {
        std::optional<ValueType> targetType;
        std::optional<Range> range;
        const Variable* userVariable = nullptr;
        if (userVariableAllowed) {
            userVariable = this->findUserVariable(variableReference.name);
        }
        const std::string_view name = variableReference.name;
        if (const PredefinedVariableEntry* predefined = this->functionTable.findPredefinedVariable(name)) {
            this->checkPredefinedKeys(*predefined, variableReference, statementSourceSpan, constantKeys);
            if (!predefined->writable) {
                this->report(ErrorKind::readOnly, statementSourceSpan, quote(name) + " is read-only");
            }
            targetType = predefined->valueType;
            range = predefined->range;
        } else if (userVariable) {
            if (!variableReference.keys.empty()) {
                this->report(ErrorKind::wrongKeys,
                             statementSourceSpan,
                             quote(name) + " has no keys (arrays are not in format version " +
                                 std::to_string(formatVersion) + ")");
            }
            targetType = userVariable->valueType;
        } else {
            this->report(ErrorKind::unknownVariable, statementSourceSpan, "no variable " + quote(name));
        }
        ExpressionFacts valueFacts = this->checkExpression(expression);
        if (!valueFacts.valueType || !targetType) {
            return valueFacts;
        }
        valueFacts = this->readAs(expression, valueFacts, *targetType);
        if (!valueFacts.valueType) {
            return valueFacts;
        }
        if (*valueFacts.valueType != *targetType) {
            this->report(ErrorKind::typeMismatch,
                         expression.sourceSpan,
                         quote(name) + " is " + typeText(*targetType) + "; the value is " +
                             typeText(*valueFacts.valueType));
            return ExpressionFacts{};
        }
        if (range && valueFacts.constness == Constness::folded && !range->contains(valueFacts.value)) {
            this->report(ErrorKind::outOfRange,
                         expression.sourceSpan,
                         quote(name) + " takes " + std::to_string(range->minimum) + ".." +
                             std::to_string(range->maximum) + ", not " + std::to_string(valueFacts.value));
        }
        return valueFacts;
    }

    void CheckPass::checkPredefinedKeys(const PredefinedVariableEntry& predefinedVariableEntry,
                                        const VariableReference& variableReference,
                                        SourceSpan sourceSpan,
                                        bool constantKeys) {
        const std::string_view name = predefinedVariableEntry.name;
        if (!contains(predefinedVariableEntry.gameSet, this->game)) {
            this->report(ErrorKind::notInGame, sourceSpan, quote(name) + " does not exist in this game");
        }
        const auto& keyValueTypes = predefinedVariableEntry.keyValueTypes;
        if (variableReference.keys.size() != keyValueTypes.size()) {
            this->report(ErrorKind::wrongKeys,
                         sourceSpan,
                         quote(name) + " takes " + std::to_string(keyValueTypes.size()) + " key(s), not " +
                             std::to_string(variableReference.keys.size()));
            return;
        }
        std::size_t index = 0;
        for (const ValueType keyValueType: keyValueTypes) {
            const std::size_t keyIndex = index++;
            const Spanned<Expression>& keyExpression = variableReference.keys.at(keyIndex);
            const ExpressionFacts keyFacts = this->checkExpression(keyExpression);
            if (keyFacts.valueType && *keyFacts.valueType != keyValueType) {
                this->report(ErrorKind::wrongKeys,
                             keyExpression.sourceSpan,
                             "key " + std::to_string(keyIndex + 1) + " of " + quote(name) + " must be " +
                                 typeText(keyValueType) + ", not " + typeText(*keyFacts.valueType));
            } else if (keyFacts.valueType && constantKeys && keyFacts.constness == Constness::none) {
                this->report(ErrorKind::notConstant,
                             keyExpression.sourceSpan,
                             "the keys of an initial value must be constants");
            }
        }
    }

    void CheckPass::checkStatementCall(const Call& call, SourceSpan callSourceSpan, FunctionKind functionKind) {
        const FunctionEntry& functionEntry = this->functionTable.at(call.functionId);
        const bool valueAsAction = functionKind == FunctionKind::action &&
                                   functionEntry.functionKind == FunctionKind::call && functionEntry.usableAsAction;
        if (functionEntry.functionKind != functionKind && !valueAsAction) {
            this->report(ErrorKind::wrongKind,
                         callSourceSpan,
                         quote(functionEntry.id) + " is " + std::string(kindName(functionEntry.functionKind)) +
                             ", not " + std::string(kindName(functionKind)));
            return;
        }
        if (functionEntry.builtin == Builtin::waitSeconds && this->triggerMap.formatVersion < 2) {
            this->report(ErrorKind::futureSyntax,
                         callSourceSpan,
                         "waits are not in format version " + std::to_string(this->triggerMap.formatVersion));
            return;
        }
        this->checkArguments(functionEntry, call, callSourceSpan, nullptr);
    }

    Constness CheckPass::checkArguments(const FunctionEntry& functionEntry,
                                        const Call& call,
                                        SourceSpan callSourceSpan,
                                        FoldedArguments* foldedArguments) {
        const std::string functionName = quote(functionEntry.id);
        if (!contains(functionEntry.gameSet, this->game)) {
            this->report(ErrorKind::notInGame, callSourceSpan, functionName + " does not exist in this game");
        }
        const auto& parameters = functionEntry.parameters;
        if (call.arguments.size() != parameters.size()) {
            this->report(ErrorKind::wrongArgumentCount,
                         callSourceSpan,
                         functionName + " takes " + std::to_string(parameters.size()) + " argument(s), not " +
                             std::to_string(call.arguments.size()));
            return Constness::none;
        }
        Constness constness = Constness::folded;
        std::size_t index = 0;
        for (const Parameter& parameter: parameters) {
            const std::size_t argumentIndex = index++;
            const Spanned<Expression>& argumentExpression = call.arguments.at(argumentIndex);
            const SourceSpan argumentSourceSpan = argumentExpression.sourceSpan;
            const ExpressionFacts argumentFacts =
                this->readAs(argumentExpression,
                             this->checkExpression(argumentExpression, parameter.everyType),
                             parameter.valueType);
            if (!argumentFacts.valueType) {
                constness = Constness::none;
                continue;
            }
            constness = weakest(constness, argumentFacts.constness);
            if (foldedArguments && argumentIndex < foldedArguments->size()) {
                foldedArguments->at(argumentIndex) = argumentFacts.value;
            }
            if (*argumentFacts.valueType != parameter.valueType) {
                this->report(ErrorKind::typeMismatch,
                             argumentSourceSpan,
                             argumentName(argumentIndex) + " of " + functionName + " must be " +
                                 typeText(parameter.valueType) + ", not " + typeText(*argumentFacts.valueType));
                constness = Constness::none;
                continue;
            }
            if (parameter.nameKind != NameKind::none) {
                this->checkName(parameter.nameKind, argumentExpression);
            }
            if (parameter.constantOnly && argumentFacts.constness == Constness::none) {
                this->report(ErrorKind::notConstant,
                             argumentSourceSpan,
                             argumentName(argumentIndex) + " of " + functionName + " must be a constant");
            }
            const std::optional<Range>& range = parameter.range;
            if (range && argumentFacts.constness == Constness::folded && !range->contains(argumentFacts.value)) {
                this->report(ErrorKind::outOfRange,
                             argumentSourceSpan,
                             argumentName(argumentIndex) + " of " + functionName + " takes " +
                                 std::to_string(range->minimum) + ".." + std::to_string(range->maximum) + ", not " +
                                 std::to_string(argumentFacts.value));
            }
        }
        return constness;
    }

    void CheckPass::checkName(NameKind nameKind, const Spanned<Expression>& argumentExpression) {
        const SourceSpan argumentSourceSpan = argumentExpression.sourceSpan;
        const TextLiteral* textLiteral = std::get_if<TextLiteral>(&argumentExpression.node.node);
        if (!textLiteral) {
            this->report(ErrorKind::notConstant, argumentSourceSpan, "a name must be written in quotes");
            return;
        }
        const std::string_view name = textLiteral->utf8;
        switch (nameKind) {
            case NameKind::area:
                if (name.empty() || !this->mapNames.hasArea(name)) {
                    this->report(ErrorKind::unknownName, argumentSourceSpan, "no area " + quote(name));
                }
                break;
            case NameKind::objectType:  // "": every type, checked by the parameter it is passed to
                if (!name.empty() && !this->mapNames.hasObjectType(name)) {
                    this->report(ErrorKind::unknownName, argumentSourceSpan, "no object type " + quote(name));
                }
                break;
            case NameKind::label:
                if (name.empty() || !this->mapNames.hasLabel(name)) {
                    this->report(ErrorKind::unknownName, argumentSourceSpan, "no string label " + quote(name));
                }
                break;
            case NameKind::trigger:
                if (!this->hasTrigger(name)) {
                    this->report(ErrorKind::unknownName, argumentSourceSpan, "no trigger " + quote(name));
                }
                break;
            case NameKind::kindOf:
                if (std::find(kindOfNames.begin(), kindOfNames.end(), name) == kindOfNames.end()) {
                    this->report(ErrorKind::unknownName, argumentSourceSpan, "no KindOf " + quote(name));
                }
                break;
            case NameKind::objectStatus:
                if (std::find(objectStatusNames.begin(), objectStatusNames.end(), name) == objectStatusNames.end()) {
                    this->report(ErrorKind::unknownName, argumentSourceSpan, "no ObjectStatus " + quote(name));
                }
                break;
            case NameKind::deathType:
                if (std::find(deathTypeNames.begin(), deathTypeNames.end(), name) == deathTypeNames.end()) {
                    this->report(ErrorKind::unknownName, argumentSourceSpan, "no DeathType " + quote(name));
                }
                break;
            case NameKind::radarEventType:
                if (std::find(radarEventTypeNames.begin(), radarEventTypeNames.end(), name) ==
                    radarEventTypeNames.end()) {
                    this->report(ErrorKind::unknownName, argumentSourceSpan, "no RadarEventType " + quote(name));
                }
                break;
            case NameKind::objectName:
                if (name.empty() || !this->mapNames.hasObjectName(name)) {
                    this->report(ErrorKind::unknownName, argumentSourceSpan, "no object named " + quote(name));
                }
                break;
            case NameKind::waypointName:
                if (name.empty() || !this->mapNames.hasWaypointName(name)) {
                    this->report(ErrorKind::unknownName, argumentSourceSpan, "no waypoint " + quote(name));
                }
                break;
            case NameKind::side:
                if (name.empty() || !this->mapNames.hasSide(name)) {
                    this->report(ErrorKind::unknownName, argumentSourceSpan, "no side " + quote(name));
                }
                break;
            case NameKind::difficulty:
                if (std::find(difficultyNames.begin(), difficultyNames.end(), name) == difficultyNames.end()) {
                    this->report(ErrorKind::unknownName, argumentSourceSpan, "no difficulty " + quote(name));
                }
                break;
            case NameKind::none:
                break;
        }
    }

    bool CheckPass::isEveryType(const FunctionEntry& functionEntry, const Call& call) const {
        std::size_t index = 0;
        for (const Parameter& parameter: functionEntry.parameters) {
            const std::size_t argumentIndex = index++;
            if (argumentIndex >= call.arguments.size()) {
                break;
            }
            if (parameter.nameKind != NameKind::objectType) {
                continue;
            }
            const TextLiteral* textLiteral = std::get_if<TextLiteral>(&call.arguments.at(argumentIndex).node.node);
            if (textLiteral && textLiteral->utf8.empty()) {
                return true;
            }
        }
        return false;
    }

    ExpressionFacts CheckPass::checkExpression(const Spanned<Expression>& expression, bool everyTypeAllowed) {
        return this->checkExpression(expression.node, expression.sourceSpan, everyTypeAllowed);
    }

    ExpressionFacts
    CheckPass::checkExpression(const Expression& expression, SourceSpan sourceSpan, bool everyTypeAllowed) {
        return std::visit(
            [&](const auto& node) {
                return this->checkNode(node, expression, sourceSpan, everyTypeAllowed);
            },
            expression.node);
    }

    ExpressionFacts CheckPass::readAs(const Spanned<Expression>& expression,
                                      const ExpressionFacts& expressionFacts,
                                      ValueType expectedType) {
        const IntegerLiteral* integerLiteral = std::get_if<IntegerLiteral>(&expression.node.node);
        if (expectedType != ValueType::fixed || !integerLiteral || expressionFacts.valueType != ValueType::integer) {
            return expressionFacts;
        }
        if (!fixedIntegerRange.contains(integerLiteral->value)) {
            this->report(ErrorKind::outOfRange,
                         expression.sourceSpan,
                         std::to_string(integerLiteral->value) + " does not fit a fixed number (" +
                             std::to_string(fixedIntegerRange.minimum) + ".." +
                             std::to_string(fixedIntegerRange.maximum) + ")");
            return ExpressionFacts{};
        }
        return ExpressionFacts{ValueType::fixed,
                               Constness::folded,
                               this->arithmetic.fixedOfInteger(integerLiteral->value)};
    }

    ExpressionFacts CheckPass::checkNode(const IntegerLiteral& integerLiteral, const Expression&, SourceSpan, bool) {
        return ExpressionFacts{ValueType::integer, Constness::folded, integerLiteral.value};
    }

    ExpressionFacts
    CheckPass::checkNode(const FixedLiteral& fixedLiteral, const Expression&, SourceSpan sourceSpan, bool) {
        if (this->triggerMap.formatVersion < 2) {
            this->report(ErrorKind::futureSyntax,
                         sourceSpan,
                         "decimal numbers are not in format version " + std::to_string(this->triggerMap.formatVersion));
            return ExpressionFacts{};
        }
        return ExpressionFacts{ValueType::fixed, Constness::folded, fixedLiteral.value};
    }

    ExpressionFacts CheckPass::checkNode(const BooleanLiteral& booleanLiteral, const Expression&, SourceSpan, bool) {
        std::int32_t value = 0;
        if (booleanLiteral.value) {
            value = 1;
        }
        return ExpressionFacts{ValueType::boolean, Constness::folded, value};
    }

    ExpressionFacts CheckPass::checkNode(const TextLiteral&, const Expression&, SourceSpan, bool) {
        return ExpressionFacts{ValueType::text, Constness::constant};
    }

    ExpressionFacts
    CheckPass::checkNode(const VariableReference& variableReference, const Expression&, SourceSpan sourceSpan, bool) {
        const std::string_view name = variableReference.name;
        if (const PredefinedVariableEntry* predefined = this->functionTable.findPredefinedVariable(name)) {
            this->checkPredefinedKeys(*predefined, variableReference, sourceSpan, false);
            return ExpressionFacts{predefined->valueType};
        }
        const Variable* userVariable = this->findUserVariable(name);
        if (!userVariable) {
            this->report(ErrorKind::unknownVariable, sourceSpan, "no variable " + quote(name));
            return ExpressionFacts{};
        }
        if (!variableReference.keys.empty()) {
            this->report(ErrorKind::wrongKeys,
                         sourceSpan,
                         quote(name) + " has no keys (arrays are not in format version " +
                             std::to_string(formatVersion) + ")");
        }
        return ExpressionFacts{userVariable->valueType};
    }

    ExpressionFacts
    CheckPass::checkNode(const Call& call, const Expression& expression, SourceSpan sourceSpan, bool everyTypeAllowed) {
        const FunctionEntry& functionEntry = this->functionTable.at(call.functionId);
        if (functionEntry.functionKind != FunctionKind::call) {
            this->report(ErrorKind::wrongKind,
                         sourceSpan,
                         quote(functionEntry.id) + " is " + std::string(kindName(functionEntry.functionKind)) +
                             ", not a value");
            return ExpressionFacts{};
        }
        const Responses neededResponses = functionEntry.neededResponses;
        if ((this->providedResponses & neededResponses) != neededResponses) {
            this->report(ErrorKind::missingEventResponse,
                         sourceSpan,
                         quote(functionEntry.id) +
                             " needs an event that gives it; not every event of this trigger does");
        }
        FoldedArguments foldedArguments{};
        const Constness argumentsConstness = this->checkArguments(functionEntry, call, sourceSpan, &foldedArguments);
        if (!everyTypeAllowed && this->isEveryType(functionEntry, call)) {
            this->report(ErrorKind::everyTypeNotAllowed,
                         sourceSpan,
                         this->printer.print(expression) +
                             " (every type) is allowed only where a parameter takes every type");
        }
        ExpressionFacts result{functionEntry.returnValueType};
        if (!functionEntry.constant) {
            return result;
        }
        if (!isFoldable(functionEntry.builtin)) {
            result.constness = weakest(argumentsConstness, Constness::constant);
        } else {
            result.constness = argumentsConstness;
        }
        if (result.constness == Constness::folded) {
            result.value = this->fold(functionEntry.builtin, foldedArguments);
        }
        return result;
    }

    std::int32_t CheckPass::fold(Builtin builtin, const FoldedArguments& foldedArguments) const {
        switch (builtin) {
            case Builtin::minimum:
                return this->arithmetic.minimum(foldedArguments.at(0), foldedArguments.at(1));
            case Builtin::maximum:
                return this->arithmetic.maximum(foldedArguments.at(0), foldedArguments.at(1));
            case Builtin::clamp:
                return this->arithmetic.clamp(foldedArguments.at(0), foldedArguments.at(1), foldedArguments.at(2));
            case Builtin::noObject:
                return noObjectValue;
            case Builtin::noPosition:
                return noPositionValue;
            case Builtin::fixedOfInteger:
                return this->arithmetic.fixedOfInteger(foldedArguments.at(0));
            default:
                break;
        }
        return 0;
    }

    ExpressionFacts CheckPass::checkNode(const UnaryOperation& unaryOperation,
                                         const Expression& expression,
                                         SourceSpan sourceSpan,
                                         bool) {
        const ExpressionFacts operandFacts = this->checkExpression(*unaryOperation.expression);
        if (!operandFacts.valueType) {
            return ExpressionFacts{};
        }
        const bool negation = unaryOperation.unaryOperator == UnaryOperator::negate;
        ValueType wanted = ValueType::boolean;
        std::string wantedText = "boolean";
        if (negation) {
            // - negates an integer or a fixed number (the cell, by the same trap rule).
            wanted = ValueType::integer;
            if (*operandFacts.valueType == ValueType::fixed) {
                wanted = ValueType::fixed;
            }
            wantedText = "integer or fixed";
        }
        if (*operandFacts.valueType != wanted) {
            this->report(ErrorKind::typeMismatch,
                         sourceSpan,
                         "'" + std::string(operatorText(unaryOperation.unaryOperator)) + "' needs " + wantedText +
                             ", not " + typeText(*operandFacts.valueType));
            return ExpressionFacts{};
        }
        ExpressionFacts result{wanted, operandFacts.constness};
        if (operandFacts.constness != Constness::folded) {
            return result;
        }
        if (!negation) {
            result.value = operandFacts.value == 0 ? 1 : 0;
            return result;
        }
        const ArithmeticResult negated = this->arithmetic.negate(operandFacts.value);
        if (negated.arithmeticError) {
            this->report(ErrorKind::overflow,
                         sourceSpan,
                         std::string(arithmeticErrorText(*negated.arithmeticError)) + " in " +
                             this->printer.print(expression));
            result.constness = Constness::none;
            return result;
        }
        result.value = negated.value;
        return result;
    }

    ExpressionFacts CheckPass::checkNode(const BinaryOperation& binaryOperation,
                                         const Expression& expression,
                                         SourceSpan sourceSpan,
                                         bool) {
        const Spanned<Expression>& leftExpression = *binaryOperation.leftExpression;
        const Spanned<Expression>& rightExpression = *binaryOperation.rightExpression;
        ExpressionFacts leftFacts = this->checkExpression(leftExpression);
        ExpressionFacts rightFacts = this->checkExpression(rightExpression);
        if (!leftFacts.valueType || !rightFacts.valueType) {
            return ExpressionFacts{};
        }
        // Next to a fixed number an integer literal is read as one: F * 2 is F * 2.0 (END-SANDWORM-PLAN.md 5.5).
        if (*leftFacts.valueType == ValueType::fixed) {
            rightFacts = this->readAs(rightExpression, rightFacts, ValueType::fixed);
        } else if (*rightFacts.valueType == ValueType::fixed) {
            leftFacts = this->readAs(leftExpression, leftFacts, ValueType::fixed);
        }
        if (!leftFacts.valueType || !rightFacts.valueType) {
            return ExpressionFacts{};
        }
        const BinaryOperator binaryOperator = binaryOperation.binaryOperator;
        const bool fixedNumbers = *leftFacts.valueType == ValueType::fixed && *rightFacts.valueType == ValueType::fixed;
        // An integer expression is made fixed only explicitly (5.5).
        constexpr std::string_view numbersText = "two integers or two fixed numbers (fixed(n) makes an integer fixed)";
        const auto mismatch = [&](std::string_view needs) {
            this->report(ErrorKind::typeMismatch,
                         sourceSpan,
                         "'" + std::string(operatorText(binaryOperator)) + "' needs " + std::string(needs) + ", not " +
                             typeText(*leftFacts.valueType) + " and " + typeText(*rightFacts.valueType));
            return ExpressionFacts{};
        };
        const auto failed = [&](ArithmeticError arithmeticError) {
            ErrorKind errorKind = ErrorKind::divisionByZero;
            std::string what(arithmeticErrorText(arithmeticError));
            if (arithmeticError == ArithmeticError::overflow) {
                errorKind = ErrorKind::overflow;
                if (fixedNumbers) {
                    what = "fixed overflow";
                }
            }
            this->report(errorKind, sourceSpan, what + " in " + this->printer.print(expression));
        };
        ExpressionFacts result;
        result.constness = weakest(leftFacts.constness, rightFacts.constness);
        if (isArithmetic(binaryOperator) && fixedNumbers) {
            // + - * / on two fixed numbers (design 9.2); % and the wrapping operators are for integers only.
            const bool fixedOperator =
                binaryOperator == BinaryOperator::add || binaryOperator == BinaryOperator::subtract ||
                binaryOperator == BinaryOperator::multiply || binaryOperator == BinaryOperator::divide;
            if (!fixedOperator) {
                return mismatch("integers");
            }
            result.valueType = ValueType::fixed;
            if (binaryOperator == BinaryOperator::divide && rightFacts.constness == Constness::folded &&
                rightFacts.value == 0) {
                failed(ArithmeticError::divisionByZero);
                result.constness = Constness::none;
                return result;
            }
            if (result.constness == Constness::folded) {
                const ArithmeticResult computed =
                    this->arithmetic.applyFixed(binaryOperator, leftFacts.value, rightFacts.value);
                if (computed.arithmeticError) {
                    failed(*computed.arithmeticError);
                    result.constness = Constness::none;
                    return result;
                }
                result.value = computed.value;
            }
            return result;
        }
        if (isArithmetic(binaryOperator)) {
            if (*leftFacts.valueType != ValueType::integer || *rightFacts.valueType != ValueType::integer) {
                return mismatch(numbersText);
            }
            result.valueType = ValueType::integer;
            const bool divides =
                binaryOperator == BinaryOperator::divide || binaryOperator == BinaryOperator::remainder;
            if (divides && rightFacts.constness == Constness::folded && rightFacts.value == 0) {
                failed(ArithmeticError::divisionByZero);
                result.constness = Constness::none;
                return result;
            }
            if (result.constness == Constness::folded) {
                const ArithmeticResult computed =
                    this->arithmetic.apply(binaryOperator, leftFacts.value, rightFacts.value);
                if (computed.arithmeticError) {
                    failed(*computed.arithmeticError);
                    result.constness = Constness::none;
                    return result;
                }
                result.value = computed.value;
            }
            return result;
        }
        if (isLogical(binaryOperator)) {
            if (*leftFacts.valueType != ValueType::boolean || *rightFacts.valueType != ValueType::boolean) {
                return mismatch("booleans");
            }
            result.valueType = ValueType::boolean;
            if (result.constness == Constness::folded) {
                const bool leftValue = leftFacts.value != 0;
                const bool rightValue = rightFacts.value != 0;
                if (binaryOperator == BinaryOperator::logicalAnd) {
                    result.value = leftValue && rightValue;
                } else {
                    result.value = leftValue || rightValue;
                }
            }
            return result;
        }
        // Comparisons: == and != on two values of one type (text excepted: it is never compared in
        // logic, 9.4), < <= > >= on integers.
        const bool equality = binaryOperator == BinaryOperator::equal || binaryOperator == BinaryOperator::notEqual;
        if (equality) {
            if (*leftFacts.valueType != *rightFacts.valueType || *leftFacts.valueType == ValueType::text) {
                return mismatch("two values of one type (not text)");
            }
        } else if (!fixedNumbers &&
                   (*leftFacts.valueType != ValueType::integer || *rightFacts.valueType != ValueType::integer)) {
            return mismatch(numbersText);
        }
        result.valueType = ValueType::boolean;
        if (result.constness == Constness::folded) {
            const std::int32_t leftValue = leftFacts.value;
            const std::int32_t rightValue = rightFacts.value;
            switch (binaryOperator) {
                case BinaryOperator::equal:
                    result.value = leftValue == rightValue;
                    break;
                case BinaryOperator::notEqual:
                    result.value = leftValue != rightValue;
                    break;
                case BinaryOperator::less:
                    result.value = leftValue < rightValue;
                    break;
                case BinaryOperator::lessOrEqual:
                    result.value = leftValue <= rightValue;
                    break;
                case BinaryOperator::greater:
                    result.value = leftValue > rightValue;
                    break;
                default:
                    result.value = leftValue >= rightValue;
                    break;
            }
        }
        return result;
    }
}
