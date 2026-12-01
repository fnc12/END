#include "check_pass.h"

#include "end_triggers/format_version.h"
#include "end_triggers/keywords.h"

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

        // The variable types of format version 1: what the first map needs, and player for
        // start_player(N) (5.4). The other types have no constant to start from yet.
        bool isVariableType(ValueType valueType) {
            return valueType == ValueType::integer || valueType == ValueType::boolean || valueType == ValueType::player;
        }

        // Whether an entry before index of a list holds an item of type Item that matches.
        template<class Item, class Entry, class Matches>
        bool anyBefore(const std::vector<Entry>& entries, std::size_t index, Matches matches) {
            for (std::size_t earlier = 0; earlier < index; ++earlier) {
                const Item* item = std::get_if<Item>(&entries.at(earlier));
                if (item && matches(*item)) {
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

    CheckPass::CheckPass(const TriggerMap& triggerMap,
                         const SourceSpanTree& sourceSpanTree,
                         const CheckOptions& checkOptions) :
        triggerMap(triggerMap), sourceSpanTree(sourceSpanTree),
        functionTable(checkOptions.functionTable ? *checkOptions.functionTable : builtInFunctionTable()),
        game(checkOptions.game), mapNames(checkOptions.mapNames ? *checkOptions.mapNames : everyNameExists()),
        printer(this->functionTable) {}

    std::vector<Error> CheckPass::run() {
        this->checkCategories();
        this->checkVariables();
        this->checkPredefinedInitialValues();
        const SourceSpanTree& triggersTree = this->sourceSpanTree.part(3);
        for (std::size_t index = 0; index < this->triggerMap.triggers.size(); ++index) {
            const Trigger* trigger = std::get_if<Trigger>(&this->triggerMap.triggers.at(index));
            if (!trigger) {
                continue;
            }
            this->currentTriggerIndex = index;
            this->checkTrigger(*trigger, triggersTree.part(index));
            this->currentTriggerIndex.reset();
        }
        return std::move(this->errors);
    }

    void CheckPass::report(ErrorKind errorKind, SourceSpan sourceSpan, std::string message) {
        this->errors.push_back(Error{errorKind, sourceSpan, std::move(message), this->currentTriggerIndex});
    }

    const Variable* CheckPass::findUserVariable(std::string_view name) const {
        for (const std::variant<Variable, Comment>& entry: this->triggerMap.variables) {
            const Variable* variable = std::get_if<Variable>(&entry);
            if (variable && variable->name == name) {
                return variable;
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
        const SourceSpanTree& categoriesTree = this->sourceSpanTree.part(0);
        for (std::size_t index = 0; index < categories.size(); ++index) {
            const Category* category = std::get_if<Category>(&categories.at(index));
            if (!category) {
                continue;
            }
            const SourceSpan sourceSpan = categoriesTree.part(index).sourceSpan;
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
        const SourceSpanTree& variablesTree = this->sourceSpanTree.part(1);
        for (std::size_t index = 0; index < variables.size(); ++index) {
            const Variable* variable = std::get_if<Variable>(&variables.at(index));
            if (!variable) {
                continue;
            }
            const SourceSpanTree& variableTree = variablesTree.part(index);
            const SourceSpan sourceSpan = variableTree.sourceSpan;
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
            if (!isVariableType(variable->valueType)) {
                this->report(ErrorKind::notAVariableType,
                             sourceSpan,
                             "variables cannot be of type " + typeText(variable->valueType) + " in format version " +
                                 std::to_string(formatVersion));
                continue;
            }
            const SourceSpanTree& initialTree = variableTree.part(0);
            const ExpressionFacts initialFacts = this->checkExpression(variable->initialExpression, initialTree);
            if (!initialFacts.valueType) {
                continue;
            }
            if (*initialFacts.valueType != variable->valueType) {
                this->report(ErrorKind::typeMismatch,
                             initialTree.sourceSpan,
                             "the initial value of " + quote(variable->name) + " must be " +
                                 typeText(variable->valueType) + ", not " + typeText(*initialFacts.valueType));
            } else if (initialFacts.constness == Constness::none) {
                this->report(ErrorKind::notConstant,
                             initialTree.sourceSpan,
                             "the initial value of " + quote(variable->name) + " must be a constant");
            }
        }
    }

    void CheckPass::checkPredefinedInitialValues() {
        const auto& initialValues = this->triggerMap.predefinedInitialValues;
        const SourceSpanTree& initialValuesTree = this->sourceSpanTree.part(2);
        for (std::size_t index = 0; index < initialValues.size(); ++index) {
            const PredefinedInitialValue* initialValue = std::get_if<PredefinedInitialValue>(&initialValues.at(index));
            if (!initialValue) {
                continue;
            }
            const SourceSpanTree& initialValueTree = initialValuesTree.part(index);
            const SourceSpan sourceSpan = initialValueTree.sourceSpan;
            const VariableReference& variableReference = initialValue->variableReference;
            if (!this->functionTable.findPredefinedVariable(variableReference.name)) {
                this->report(ErrorKind::unknownVariable,
                             sourceSpan,
                             quote(variableReference.name) + " is not a predefined variable");
                continue;
            }
            const auto sameVariable = [&variableReference](const PredefinedInitialValue& earlierInitialValue) {
                return earlierInitialValue.variableReference == variableReference;
            };
            if (anyBefore<PredefinedInitialValue>(initialValues, index, sameVariable)) {
                this->report(ErrorKind::duplicateName,
                             sourceSpan,
                             "the initial value of " + quote(variableReference.name) +
                                 " with these keys is given twice");
            }
            const SourceSpanTree& expressionTree = initialValueTree.part(1);
            const ExpressionFacts valueFacts = this->checkWrite(variableReference,
                                                                initialValueTree.part(0),
                                                                initialValue->expression,
                                                                expressionTree,
                                                                sourceSpan,
                                                                false,
                                                                true);
            if (valueFacts.valueType && valueFacts.constness == Constness::none) {
                this->report(ErrorKind::notConstant, expressionTree.sourceSpan, "an initial value must be a constant");
            }
        }
    }

    void CheckPass::checkTrigger(const Trigger& trigger, const SourceSpanTree& triggerTree) {
        const SourceSpan sourceSpan = triggerTree.sourceSpan;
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
        const SourceSpanTree& eventsTree = triggerTree.part(1);
        for (std::size_t index = 0; index < trigger.events.size(); ++index) {
            if (const Event* event = std::get_if<Event>(&trigger.events.at(index))) {
                this->checkStatementCall(event->call, eventsTree.part(index), FunctionKind::event);
            }
        }
        const SourceSpanTree& conditionsTree = triggerTree.part(2);
        for (std::size_t index = 0; index < trigger.conditions.size(); ++index) {
            const Condition* condition = std::get_if<Condition>(&trigger.conditions.at(index));
            if (!condition) {
                continue;
            }
            const SourceSpanTree& conditionTree = conditionsTree.part(index);
            const ExpressionFacts conditionFacts = this->checkExpression(condition->expression, conditionTree);
            if (conditionFacts.valueType && *conditionFacts.valueType != ValueType::boolean) {
                this->report(ErrorKind::typeMismatch,
                             conditionTree.sourceSpan,
                             "a condition must be boolean, not " + typeText(*conditionFacts.valueType));
            }
        }
        this->checkActions(trigger.actions, triggerTree.part(3));
        this->providedResponses = Responses::none;
    }

    Responses CheckPass::responsesOfEvents(const Trigger& trigger) const {
        std::optional<Responses> responses;
        for (const std::variant<Event, Comment>& entry: trigger.events) {
            const Event* event = std::get_if<Event>(&entry);
            if (!event) {
                continue;
            }
            const Responses given = this->functionTable.at(event->call.functionId).providedResponses;
            if (responses) {
                responses = *responses & given;
            } else {
                responses = given;
            }
        }
        return responses.value_or(Responses::none);
    }

    void CheckPass::checkActions(const std::vector<Action>& actions, const SourceSpanTree& blockTree) {
        for (std::size_t index = 0; index < actions.size(); ++index) {
            const Action& action = actions.at(index);
            const SourceSpanTree& actionTree = blockTree.part(index);
            if (const Call* call = std::get_if<Call>(&action.node)) {
                this->checkStatementCall(*call, actionTree, FunctionKind::action);
            } else if (const SetVariable* setVariable = std::get_if<SetVariable>(&action.node)) {
                this->checkWrite(setVariable->variableReference,
                                 actionTree.part(0),
                                 setVariable->expression,
                                 actionTree.part(1),
                                 actionTree.sourceSpan,
                                 true,
                                 false);
            } else if (const IfThenElse* ifThenElse = std::get_if<IfThenElse>(&action.node)) {
                const SourceSpanTree& conditionTree = actionTree.part(0);
                const ExpressionFacts conditionFacts =
                    this->checkExpression(ifThenElse->conditionExpression, conditionTree);
                if (conditionFacts.valueType && *conditionFacts.valueType != ValueType::boolean) {
                    this->report(ErrorKind::typeMismatch,
                                 conditionTree.sourceSpan,
                                 "an if condition must be boolean, not " + typeText(*conditionFacts.valueType));
                }
                this->checkActions(ifThenElse->thenActions, actionTree.part(1));
                this->checkActions(ifThenElse->elseActions, actionTree.part(2));
            }
        }
    }

    ExpressionFacts CheckPass::checkWrite(const VariableReference& variableReference,
                                          const SourceSpanTree& referenceTree,
                                          const Expression& expression,
                                          const SourceSpanTree& expressionTree,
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
            this->checkPredefinedKeys(*predefined, variableReference, referenceTree, statementSourceSpan, constantKeys);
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
        const ExpressionFacts valueFacts = this->checkExpression(expression, expressionTree);
        if (!valueFacts.valueType || !targetType) {
            return valueFacts;
        }
        if (*valueFacts.valueType != *targetType) {
            this->report(ErrorKind::typeMismatch,
                         expressionTree.sourceSpan,
                         quote(name) + " is " + typeText(*targetType) + "; the value is " +
                             typeText(*valueFacts.valueType));
            return ExpressionFacts{};
        }
        if (range && valueFacts.constness == Constness::folded && !range->contains(valueFacts.value)) {
            this->report(ErrorKind::outOfRange,
                         expressionTree.sourceSpan,
                         quote(name) + " takes " + std::to_string(range->minimum) + ".." +
                             std::to_string(range->maximum) + ", not " + std::to_string(valueFacts.value));
        }
        return valueFacts;
    }

    void CheckPass::checkPredefinedKeys(const PredefinedVariableEntry& predefinedVariableEntry,
                                        const VariableReference& variableReference,
                                        const SourceSpanTree& referenceTree,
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
            const SourceSpanTree& keyTree = referenceTree.part(keyIndex);
            const ExpressionFacts keyFacts = this->checkExpression(variableReference.keys.at(keyIndex), keyTree);
            if (keyFacts.valueType && *keyFacts.valueType != keyValueType) {
                this->report(ErrorKind::wrongKeys,
                             keyTree.sourceSpan,
                             "key " + std::to_string(keyIndex + 1) + " of " + quote(name) + " must be " +
                                 typeText(keyValueType) + ", not " + typeText(*keyFacts.valueType));
            } else if (keyFacts.valueType && constantKeys && keyFacts.constness == Constness::none) {
                this->report(ErrorKind::notConstant,
                             keyTree.sourceSpan,
                             "the keys of an initial value must be constants");
            }
        }
    }

    void CheckPass::checkStatementCall(const Call& call, const SourceSpanTree& callTree, FunctionKind functionKind) {
        const FunctionEntry& functionEntry = this->functionTable.at(call.functionId);
        if (functionEntry.functionKind != functionKind) {
            this->report(ErrorKind::wrongKind,
                         callTree.sourceSpan,
                         quote(functionEntry.id) + " is " + std::string(kindName(functionEntry.functionKind)) +
                             ", not " + std::string(kindName(functionKind)));
            return;
        }
        this->checkArguments(functionEntry, call, callTree, nullptr);
    }

    Constness CheckPass::checkArguments(const FunctionEntry& functionEntry,
                                        const Call& call,
                                        const SourceSpanTree& callTree,
                                        FoldedArguments* foldedArguments) {
        const std::string functionName = quote(functionEntry.id);
        if (!contains(functionEntry.gameSet, this->game)) {
            this->report(ErrorKind::notInGame, callTree.sourceSpan, functionName + " does not exist in this game");
        }
        const auto& parameters = functionEntry.parameters;
        if (call.arguments.size() != parameters.size()) {
            this->report(ErrorKind::wrongArgumentCount,
                         callTree.sourceSpan,
                         functionName + " takes " + std::to_string(parameters.size()) + " argumentExpression(s), not " +
                             std::to_string(call.arguments.size()));
            return Constness::none;
        }
        Constness constness = Constness::folded;
        std::size_t index = 0;
        for (const Parameter& parameter: parameters) {
            const std::size_t argumentIndex = index++;
            const Expression& argumentExpression = call.arguments.at(argumentIndex);
            const SourceSpanTree& argumentTree = callTree.part(argumentIndex);
            const SourceSpan argumentSourceSpan = argumentTree.sourceSpan;
            const ExpressionFacts argumentFacts =
                this->checkExpression(argumentExpression, argumentTree, parameter.everyType);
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
                this->checkName(parameter.nameKind, argumentExpression, argumentSourceSpan);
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

    void CheckPass::checkName(NameKind nameKind, const Expression& argumentExpression, SourceSpan argumentSourceSpan) {
        const TextLiteral* textLiteral = std::get_if<TextLiteral>(&argumentExpression.node);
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
            case NameKind::unitType:  // "": every type, checked by the parameter it is passed to
                if (!name.empty() && !this->mapNames.hasUnitType(name)) {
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
            if (parameter.nameKind != NameKind::unitType) {
                continue;
            }
            const TextLiteral* textLiteral = std::get_if<TextLiteral>(&call.arguments.at(argumentIndex).node);
            if (textLiteral && textLiteral->utf8.empty()) {
                return true;
            }
        }
        return false;
    }

    ExpressionFacts CheckPass::checkExpression(const Expression& expression,
                                               const SourceSpanTree& expressionTree,
                                               bool everyTypeAllowed) {
        return std::visit(
            [&](const auto& node) {
                return this->checkNode(node, expression, expressionTree, everyTypeAllowed);
            },
            expression.node);
    }

    ExpressionFacts
    CheckPass::checkNode(const IntegerLiteral& integerLiteral, const Expression&, const SourceSpanTree&, bool) {
        return ExpressionFacts{ValueType::integer, Constness::folded, integerLiteral.value};
    }

    ExpressionFacts
    CheckPass::checkNode(const BooleanLiteral& booleanLiteral, const Expression&, const SourceSpanTree&, bool) {
        std::int32_t value = 0;
        if (booleanLiteral.value) {
            value = 1;
        }
        return ExpressionFacts{ValueType::boolean, Constness::folded, value};
    }

    ExpressionFacts CheckPass::checkNode(const TextLiteral&, const Expression&, const SourceSpanTree&, bool) {
        return ExpressionFacts{ValueType::text, Constness::constant};
    }

    ExpressionFacts CheckPass::checkNode(const VariableReference& variableReference,
                                         const Expression&,
                                         const SourceSpanTree& expressionTree,
                                         bool) {
        const std::string_view name = variableReference.name;
        if (const PredefinedVariableEntry* predefined = this->functionTable.findPredefinedVariable(name)) {
            this->checkPredefinedKeys(*predefined, variableReference, expressionTree, expressionTree.sourceSpan, false);
            return ExpressionFacts{predefined->valueType};
        }
        const Variable* userVariable = this->findUserVariable(name);
        if (!userVariable) {
            this->report(ErrorKind::unknownVariable, expressionTree.sourceSpan, "no variable " + quote(name));
            return ExpressionFacts{};
        }
        if (!variableReference.keys.empty()) {
            this->report(ErrorKind::wrongKeys,
                         expressionTree.sourceSpan,
                         quote(name) + " has no keys (arrays are not in format version " +
                             std::to_string(formatVersion) + ")");
        }
        return ExpressionFacts{userVariable->valueType};
    }

    ExpressionFacts CheckPass::checkNode(const Call& call,
                                         const Expression& expression,
                                         const SourceSpanTree& expressionTree,
                                         bool everyTypeAllowed) {
        const FunctionEntry& functionEntry = this->functionTable.at(call.functionId);
        const SourceSpan sourceSpan = expressionTree.sourceSpan;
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
        const Constness argumentsConstness =
            this->checkArguments(functionEntry, call, expressionTree, &foldedArguments);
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
        if (functionEntry.builtin == Builtin::none) {
            result.constness = weakest(argumentsConstness, Constness::constant);
        } else {
            result.constness = argumentsConstness;
        }
        if (result.constness == Constness::folded) {
            result.value = fold(functionEntry.builtin, foldedArguments);
        }
        return result;
    }

    std::int32_t CheckPass::fold(Builtin builtin, const FoldedArguments& foldedArguments) {
        switch (builtin) {
            case Builtin::minimum:
                return std::min(foldedArguments.at(0), foldedArguments.at(1));
            case Builtin::maximum:
                return std::max(foldedArguments.at(0), foldedArguments.at(1));
            case Builtin::clamp:
                return std::min(std::max(foldedArguments.at(0), foldedArguments.at(1)), foldedArguments.at(2));
            case Builtin::none:
                break;
        }
        return 0;
    }

    ExpressionFacts CheckPass::checkNode(const UnaryOperation& unaryOperation,
                                         const Expression& expression,
                                         const SourceSpanTree& expressionTree,
                                         bool) {
        const ExpressionFacts operandFacts = this->checkExpression(*unaryOperation.expression, expressionTree.part(0));
        if (!operandFacts.valueType) {
            return ExpressionFacts{};
        }
        const bool negation = unaryOperation.unaryOperator == UnaryOperator::negate;
        ValueType wanted = ValueType::boolean;
        if (negation) {
            wanted = ValueType::integer;
        }
        if (*operandFacts.valueType != wanted) {
            this->report(ErrorKind::typeMismatch,
                         expressionTree.sourceSpan,
                         "'" + std::string(operatorText(unaryOperation.unaryOperator)) + "' needs " + typeText(wanted) +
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
                         expressionTree.sourceSpan,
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
                                         const SourceSpanTree& expressionTree,
                                         bool) {
        const ExpressionFacts leftFacts =
            this->checkExpression(*binaryOperation.leftExpression, expressionTree.part(0));
        const ExpressionFacts rightFacts =
            this->checkExpression(*binaryOperation.rightExpression, expressionTree.part(1));
        if (!leftFacts.valueType || !rightFacts.valueType) {
            return ExpressionFacts{};
        }
        const BinaryOperator binaryOperator = binaryOperation.binaryOperator;
        const SourceSpan sourceSpan = expressionTree.sourceSpan;
        const auto mismatch = [&](std::string_view needs) {
            this->report(ErrorKind::typeMismatch,
                         sourceSpan,
                         "'" + std::string(operatorText(binaryOperator)) + "' needs " + std::string(needs) + ", not " +
                             typeText(*leftFacts.valueType) + " and " + typeText(*rightFacts.valueType));
            return ExpressionFacts{};
        };
        const auto failed = [&](ArithmeticError arithmeticError) {
            ErrorKind errorKind = ErrorKind::divisionByZero;
            if (arithmeticError == ArithmeticError::overflow) {
                errorKind = ErrorKind::overflow;
            }
            this->report(errorKind,
                         sourceSpan,
                         std::string(arithmeticErrorText(arithmeticError)) + " in " + this->printer.print(expression));
        };
        ExpressionFacts result;
        result.constness = weakest(leftFacts.constness, rightFacts.constness);
        if (isArithmetic(binaryOperator)) {
            if (*leftFacts.valueType != ValueType::integer || *rightFacts.valueType != ValueType::integer) {
                return mismatch("integers");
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
        } else if (*leftFacts.valueType != ValueType::integer || *rightFacts.valueType != ValueType::integer) {
            return mismatch("integers");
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
