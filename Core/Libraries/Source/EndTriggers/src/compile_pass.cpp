#include "compile_pass.h"

#include "end_triggers/arithmetic.h"
#include "end_triggers/logic_frames.h"
#include "end_triggers/position.h"

#include <algorithm>
#include <stdexcept>

namespace etg {

    CompilePass::CompilePass(const TriggerMap& triggerMap, const FunctionTable& functionTable) :
        triggerMap(triggerMap), functionTable(functionTable), printer(functionTable), constantFolder(functionTable),
        expressionTyper(triggerMap, functionTable) {}

    Program CompilePass::run() {
        this->collectNames();
        this->compileInitialization();
        std::uint32_t triggerIndex = 0;
        for (const auto& entry: this->triggerMap.triggers) {
            if (const auto* trigger = std::get_if<Spanned<Trigger>>(&entry)) {
                this->compileTrigger(*trigger, triggerIndex);
                ++triggerIndex;
            }
        }
        return std::move(this->program);
    }

    void CompilePass::collectNames() {
        for (const auto& entry: this->triggerMap.variables) {
            if (const auto* variable = std::get_if<Spanned<Variable>>(&entry)) {
                this->program.programVariables.push_back(
                    ProgramVariable{variable->node.name, variable->node.valueType});
            }
        }
        for (const auto& entry: this->triggerMap.triggers) {
            if (const auto* trigger = std::get_if<Spanned<Trigger>>(&entry)) {
                ProgramTrigger programTrigger;
                programTrigger.name = trigger->node.name;
                programTrigger.enabled = trigger->node.enabled;
                programTrigger.initiallyOn = trigger->node.initiallyOn;
                this->program.programTriggers.push_back(std::move(programTrigger));
            }
        }
    }

    void CompilePass::compileInitialization() {
        this->currentTriggerIndex = std::nullopt;
        this->program.initializationEntry = this->nextInstruction();
        std::uint32_t variableNumber = 0;
        for (const auto& entry: this->triggerMap.variables) {
            const auto* variable = std::get_if<Spanned<Variable>>(&entry);
            if (!variable) {
                continue;
            }
            const std::string linePath = "variables/" + std::to_string(variableNumber);
            const Spanned<Expression>& initialExpression = variable->node.initialExpression;
            const std::uint32_t sourceIndex =
                this->addSource(linePath, variable->sourceSpan, this->printer.print(initialExpression.node));
            this->compileExpressionAs(initialExpression, variable->node.valueType, linePath, 0);
            this->emit(StoreVariable{variableNumber, 0}, sourceIndex);
            ++variableNumber;
        }
        std::uint32_t initialNumber = 0;
        for (const auto& entry: this->triggerMap.predefinedInitialValues) {
            const auto* predefinedInitialValue = std::get_if<Spanned<PredefinedInitialValue>>(&entry);
            if (!predefinedInitialValue) {
                continue;
            }
            const std::string linePath = "initials/" + std::to_string(initialNumber);
            const VariableReference& variableReference = predefinedInitialValue->node.variableReference.node;
            const std::uint32_t sourceIndex =
                this->addSource(linePath,
                                predefinedInitialValue->sourceSpan,
                                this->printer.print(variableReference) + " = " +
                                    this->printer.print(predefinedInitialValue->node.expression.node));
            this->compileWrite(variableReference, predefinedInitialValue->node.expression, sourceIndex);
            ++initialNumber;
        }
        this->emit(Halt{}, this->addSource("", SourceSpan{}, ""));
    }

    void CompilePass::compileTrigger(const Spanned<Trigger>& trigger, std::uint32_t triggerIndex) {
        this->currentTriggerIndex = triggerIndex;
        ProgramTrigger& programTrigger = this->program.programTriggers.at(triggerIndex);
        const std::uint32_t triggerSourceIndex = this->addSource("", trigger.sourceSpan, "trigger");
        if (!trigger.node.enabled) {
            // No code and no events: it never runs (program_trigger.h).
            programTrigger.conditionsEntry = this->emit(Halt{}, triggerSourceIndex);
            programTrigger.actionsEntry = programTrigger.conditionsEntry;
            return;
        }
        for (const auto& entry: trigger.node.events) {
            if (const auto* event = std::get_if<Spanned<Event>>(&entry)) {
                TriggerEvent triggerEvent = this->compileEvent(event->node.call);
                this->program.programTriggers.at(triggerIndex).triggerEvents.push_back(std::move(triggerEvent));
            }
        }
        this->program.programTriggers.at(triggerIndex).conditionsEntry = this->nextInstruction();
        std::vector<std::uint32_t> failedConditionJumps;
        std::size_t conditionNumber = 0;
        for (const auto& entry: trigger.node.conditions) {
            if (const auto* condition = std::get_if<Spanned<Condition>>(&entry)) {
                const std::string linePath = "conditions/" + std::to_string(conditionNumber);
                const std::uint32_t sourceIndex =
                    this->addSource(linePath, condition->sourceSpan, this->printer.print(condition->node.expression));
                this->compileExpression(condition->node.expression, condition->sourceSpan, linePath, 0);
                failedConditionJumps.push_back(this->emit(JumpIfFalse{0, 0}, sourceIndex));
            }
            ++conditionNumber;
        }
        this->program.programTriggers.at(triggerIndex).actionsEntry = this->nextInstruction();
        this->compileActions(trigger.node.actions, "actions");
        const std::uint32_t haltIndex = this->emit(Halt{}, triggerSourceIndex);
        for (const std::uint32_t jumpIndex: failedConditionJumps) {
            this->patchJump(jumpIndex, haltIndex);
        }
    }

    TriggerEvent CompilePass::compileEvent(const Call& call) const {
        const FunctionEntry& functionEntry = this->functionTable.at(call.functionId);
        if (functionEntry.builtin == Builtin::mapInitialization) {
            return TriggerEvent{MapInitializationEvent{}};
        }
        if (functionEntry.builtin == Builtin::periodic) {
            const std::optional<std::int32_t> seconds = this->constantFolder.fold(call.arguments.at(0).node);
            if (!seconds || *seconds < 1) {
                throw std::logic_error("time.every needs a positive constant number of seconds");
            }
            return TriggerEvent{PeriodicEvent{static_cast<std::uint32_t>(*seconds * logicFramesPerSecond)}};
        }
        return TriggerEvent{EngineEvent{call.functionId}};
    }

    void CompilePass::compileActions(const std::vector<Spanned<Action>>& actions, std::string_view parentPath) {
        std::size_t actionNumber = 0;
        for (const Spanned<Action>& action: actions) {
            const std::string linePath = std::string(parentPath) + "/" + std::to_string(actionNumber);
            std::visit(
                [this, &action, &linePath](const auto& node) {
                    this->compileActionNode(node, action.sourceSpan, linePath);
                },
                action.node.node);
            ++actionNumber;
        }
    }

    void CompilePass::compileActionNode(const Call& call, SourceSpan sourceSpan, std::string_view linePath) {
        const std::uint32_t sourceIndex = this->addSource(linePath, sourceSpan, this->printer.print(call));
        this->compileCall(call, linePath, sourceIndex, 0);
    }

    void
    CompilePass::compileActionNode(const SetVariable& setVariable, SourceSpan sourceSpan, std::string_view linePath) {
        const std::uint32_t sourceIndex =
            this->addSource(linePath,
                            sourceSpan,
                            "set " + this->printer.print(setVariable.variableReference.node) + " = " +
                                this->printer.print(setVariable.expression.node));
        this->compileWrite(setVariable.variableReference.node, setVariable.expression, sourceIndex);
    }

    void
    CompilePass::compileActionNode(const IfThenElse& ifThenElse, SourceSpan sourceSpan, std::string_view linePath) {
        const Spanned<Expression>& conditionExpression = ifThenElse.conditionExpression;
        const std::uint32_t sourceIndex =
            this->addSource(linePath, sourceSpan, "if " + this->printer.print(conditionExpression.node));
        this->compileExpression(conditionExpression.node, conditionExpression.sourceSpan, linePath, 0);
        const std::uint32_t skipThenJump = this->emit(JumpIfFalse{0, 0}, sourceIndex);
        this->compileActions(ifThenElse.thenActions, std::string(linePath) + "/then");
        if (ifThenElse.elseActions.empty()) {
            this->patchJump(skipThenJump, this->nextInstruction());
            return;
        }
        const std::uint32_t skipElseJump = this->emit(Jump{0}, sourceIndex);
        this->patchJump(skipThenJump, this->nextInstruction());
        this->compileActions(ifThenElse.elseActions, std::string(linePath) + "/else");
        this->patchJump(skipElseJump, this->nextInstruction());
    }

    void CompilePass::compileActionNode(const Comment&, SourceSpan, std::string_view) {}

    void CompilePass::compileWrite(const VariableReference& variableReference,
                                   const Spanned<Expression>& expression,
                                   std::uint32_t sourceIndex) {
        // A copy: compiling the expressions adds sources.
        const std::string linePath = this->program.instructionSources.at(sourceIndex).linePath;
        if (const std::optional<std::uint32_t> predefinedIndex =
                this->predefinedVariableIndex(variableReference.name)) {
            const auto keyCount = static_cast<std::uint32_t>(variableReference.keys.size());
            for (std::uint32_t keyNumber = 0; keyNumber < keyCount; ++keyNumber) {
                const Spanned<Expression>& key = variableReference.keys.at(keyNumber);
                this->compileExpression(key.node, key.sourceSpan, linePath, keyNumber);
            }
            const ValueType valueType = this->functionTable.predefinedVariableAt(*predefinedIndex).valueType;
            this->compileExpressionAs(expression, valueType, linePath, keyCount);
            this->emit(StorePredefinedVariable{*predefinedIndex, 0, keyCount, keyCount}, sourceIndex);
            return;
        }
        const std::uint32_t variableNumber = this->variableIndex(variableReference.name);
        this->compileExpressionAs(expression, this->program.programVariables.at(variableNumber).valueType, linePath, 0);
        this->emit(StoreVariable{variableNumber, 0}, sourceIndex);
    }

    void CompilePass::compileExpression(const Expression& expression,
                                        SourceSpan sourceSpan,
                                        std::string_view linePath,
                                        std::uint32_t targetRegister) {
        this->useRegisters(targetRegister + 1);
        const std::uint32_t sourceIndex = this->addSource(linePath, sourceSpan, this->printer.print(expression));
        std::visit(
            [this, linePath, sourceIndex, targetRegister](const auto& node) {
                this->compileExpressionNode(node, linePath, sourceIndex, targetRegister);
            },
            expression.node);
    }

    void CompilePass::compileExpressionAs(const Spanned<Expression>& expression,
                                          ValueType expectedType,
                                          std::string_view linePath,
                                          std::uint32_t targetRegister) {
        const IntegerLiteral* integerLiteral = std::get_if<IntegerLiteral>(&expression.node.node);
        if (expectedType != ValueType::fixed || !integerLiteral) {
            this->compileExpression(expression.node, expression.sourceSpan, linePath, targetRegister);
            return;
        }
        this->useRegisters(targetRegister + 1);
        const std::uint32_t sourceIndex =
            this->addSource(linePath, expression.sourceSpan, this->printer.print(expression.node));
        this->emit(LoadInteger{Arithmetic().fixedOfInteger(integerLiteral->value), targetRegister}, sourceIndex);
    }

    void CompilePass::compileExpressionNode(const IntegerLiteral& integerLiteral,
                                            std::string_view,
                                            std::uint32_t sourceIndex,
                                            std::uint32_t targetRegister) {
        this->emit(LoadInteger{integerLiteral.value, targetRegister}, sourceIndex);
    }

    void CompilePass::compileExpressionNode(const FixedLiteral& fixedLiteral,
                                            std::string_view,
                                            std::uint32_t sourceIndex,
                                            std::uint32_t targetRegister) {
        this->emit(LoadInteger{fixedLiteral.value, targetRegister}, sourceIndex);
    }

    void CompilePass::compileExpressionNode(const BooleanLiteral& booleanLiteral,
                                            std::string_view,
                                            std::uint32_t sourceIndex,
                                            std::uint32_t targetRegister) {
        std::int32_t value = 0;
        if (booleanLiteral.value) {
            value = 1;
        }
        this->emit(LoadInteger{value, targetRegister}, sourceIndex);
    }

    void CompilePass::compileExpressionNode(const TextLiteral& textLiteral,
                                            std::string_view,
                                            std::uint32_t sourceIndex,
                                            std::uint32_t targetRegister) {
        const auto value = static_cast<std::int32_t>(this->textIndex(TextKind::plain, textLiteral.utf8));
        this->emit(LoadInteger{value, targetRegister}, sourceIndex);
    }

    void CompilePass::compileExpressionNode(const VariableReference& variableReference,
                                            std::string_view linePath,
                                            std::uint32_t sourceIndex,
                                            std::uint32_t targetRegister) {
        if (const std::optional<std::uint32_t> predefinedIndex =
                this->predefinedVariableIndex(variableReference.name)) {
            const auto keyCount = static_cast<std::uint32_t>(variableReference.keys.size());
            for (std::uint32_t keyNumber = 0; keyNumber < keyCount; ++keyNumber) {
                const Spanned<Expression>& key = variableReference.keys.at(keyNumber);
                this->compileExpression(key.node, key.sourceSpan, linePath, targetRegister + keyNumber);
            }
            this->emit(LoadPredefinedVariable{*predefinedIndex, targetRegister, keyCount, targetRegister}, sourceIndex);
            return;
        }
        this->emit(LoadVariable{this->variableIndex(variableReference.name), targetRegister}, sourceIndex);
    }

    void CompilePass::compileExpressionNode(const Call& call,
                                            std::string_view linePath,
                                            std::uint32_t sourceIndex,
                                            std::uint32_t targetRegister) {
        this->compileCall(call, linePath, sourceIndex, targetRegister);
    }

    void CompilePass::compileExpressionNode(const UnaryOperation& unaryOperation,
                                            std::string_view linePath,
                                            std::uint32_t sourceIndex,
                                            std::uint32_t targetRegister) {
        const Spanned<Expression>& operand = *unaryOperation.expression;
        this->compileExpression(operand.node, operand.sourceSpan, linePath, targetRegister);
        this->emit(ApplyUnaryOperator{unaryOperation.unaryOperator, targetRegister, targetRegister}, sourceIndex);
    }

    void CompilePass::compileExpressionNode(const BinaryOperation& binaryOperation,
                                            std::string_view linePath,
                                            std::uint32_t sourceIndex,
                                            std::uint32_t targetRegister) {
        const Spanned<Expression>& leftExpression = *binaryOperation.leftExpression;
        const Spanned<Expression>& rightExpression = *binaryOperation.rightExpression;
        // Arithmetic and comparisons of fixed numbers: either operand is fixed, the other one too or an integer
        // literal read as fixed (the checker made sure).
        ValueType operandType = ValueType::integer;
        if (this->expressionTyper.typeOf(leftExpression.node) == ValueType::fixed ||
            this->expressionTyper.typeOf(rightExpression.node) == ValueType::fixed) {
            operandType = ValueType::fixed;
        }
        this->compileExpressionAs(leftExpression, operandType, linePath, targetRegister);
        if (isLogical(binaryOperation.binaryOperator)) {
            // Short-circuit: the left value decides when it is false (and) or true (or); the right
            // operand is not evaluated then. Booleans are 0/1, so the register holds the result.
            std::uint32_t skipRightJump = 0;
            if (binaryOperation.binaryOperator == BinaryOperator::logicalAnd) {
                skipRightJump = this->emit(JumpIfFalse{targetRegister, 0}, sourceIndex);
            } else {
                skipRightJump = this->emit(JumpIfTrue{targetRegister, 0}, sourceIndex);
            }
            this->compileExpression(rightExpression.node, rightExpression.sourceSpan, linePath, targetRegister);
            this->patchJump(skipRightJump, this->nextInstruction());
            return;
        }
        this->compileExpressionAs(rightExpression, operandType, linePath, targetRegister + 1);
        if (operandType == ValueType::fixed && isArithmetic(binaryOperation.binaryOperator)) {
            this->emit(
                ApplyFixedOperator{binaryOperation.binaryOperator, targetRegister, targetRegister + 1, targetRegister},
                sourceIndex);
            return;
        }
        this->emit(
            ApplyBinaryOperator{binaryOperation.binaryOperator, targetRegister, targetRegister + 1, targetRegister},
            sourceIndex);
    }

    void CompilePass::compileCall(const Call& call,
                                  std::string_view linePath,
                                  std::uint32_t sourceIndex,
                                  std::uint32_t targetRegister) {
        this->useRegisters(targetRegister + 1);
        const FunctionEntry& functionEntry = this->functionTable.at(call.functionId);
        switch (functionEntry.builtin) {
            case Builtin::eventObject:
                this->emit(LoadEventResponse{Responses::object, targetRegister}, sourceIndex);
                return;
            case Builtin::eventKiller:
                this->emit(LoadEventResponse{Responses::killer, targetRegister}, sourceIndex);
                return;
            case Builtin::eventDeathType:
                this->emit(LoadEventResponse{Responses::deathType, targetRegister}, sourceIndex);
                return;
            case Builtin::eventKillScored:
                this->emit(LoadEventResponse{Responses::killScored, targetRegister}, sourceIndex);
                return;
            case Builtin::eventAttacker:
                this->emit(LoadEventResponse{Responses::attacker, targetRegister}, sourceIndex);
                return;
            case Builtin::eventAttackingPlayer:
                this->emit(LoadEventResponse{Responses::attackingPlayer, targetRegister}, sourceIndex);
                return;
            case Builtin::eventPlayer:
                this->emit(LoadEventResponse{Responses::player, targetRegister}, sourceIndex);
                return;
            case Builtin::trigger: {
                const auto index = static_cast<std::int32_t>(this->triggerIndex(this->textArgument(call, 0)));
                this->emit(LoadInteger{index, targetRegister}, sourceIndex);
                return;
            }
            case Builtin::noObject:
                this->emit(LoadInteger{noObjectValue, targetRegister}, sourceIndex);
                return;
            case Builtin::waitSeconds:
                // An action line: the seconds into its register, then the suspend; the next line starts after it.
                this->compileExpressionAs(call.arguments.at(0), ValueType::fixed, linePath, targetRegister);
                this->emit(Suspend{targetRegister}, sourceIndex);
                return;
            case Builtin::noPosition:
                this->emit(LoadInteger{noPositionValue, targetRegister}, sourceIndex);
                return;
            case Builtin::label: {
                const auto index =
                    static_cast<std::int32_t>(this->textIndex(TextKind::label, this->textArgument(call, 0)));
                this->emit(LoadInteger{index, targetRegister}, sourceIndex);
                return;
            }
            default:
                break;
        }
        if (this->isLinked(functionEntry)) {
            if (std::optional<LinkRequest> request = this->linkRequest(call)) {
                this->emit(LoadLink{this->linkIndex(std::move(*request)), targetRegister}, sourceIndex);
                return;
            }
        }
        const auto argumentCount = static_cast<std::uint32_t>(call.arguments.size());
        for (std::uint32_t argumentNumber = 0; argumentNumber < argumentCount; ++argumentNumber) {
            const Spanned<Expression>& argument = call.arguments.at(argumentNumber);
            this->compileExpressionAs(argument,
                                      functionEntry.parameters[argumentNumber].valueType,
                                      linePath,
                                      targetRegister + argumentNumber);
        }
        this->emit(CallFunction{call.functionId, targetRegister, argumentCount, targetRegister}, sourceIndex);
    }

    bool CompilePass::isLinked(const FunctionEntry& functionEntry) const {
        if (functionEntry.builtin != Builtin::none || functionEntry.functionKind != FunctionKind::call ||
            functionEntry.evaluatedAtRunTime) {
            return false;
        }
        if (functionEntry.constant) {
            return true;
        }
        // A lookup by name (area("Strait")): every parameter is a constant.
        return !functionEntry.parameters.empty() && std::all_of(functionEntry.parameters.begin(),
                                                                functionEntry.parameters.end(),
                                                                [](const Parameter& parameter) {
                                                                    return parameter.constantOnly;
                                                                });
    }

    std::optional<LinkRequest> CompilePass::linkRequest(const Call& call) const {
        LinkRequest request;
        request.functionId = call.functionId;
        for (const Spanned<Expression>& argument: call.arguments) {
            if (const auto* textLiteral = std::get_if<TextLiteral>(&argument.node.node)) {
                request.linkArguments.push_back(LinkArgument{textLiteral->utf8});
                continue;
            }
            const std::optional<std::int32_t> value = this->constantFolder.fold(argument.node);
            if (!value) {
                return std::nullopt;
            }
            request.linkArguments.push_back(LinkArgument{*value});
        }
        return request;
    }

    const std::string& CompilePass::textArgument(const Call& call, std::size_t argumentIndex) const {
        const auto* textLiteral = std::get_if<TextLiteral>(&call.arguments.at(argumentIndex).node.node);
        if (!textLiteral) {
            throw std::logic_error("a name argument that is not a text");
        }
        return textLiteral->utf8;
    }

    std::uint32_t CompilePass::emit(Operation operation, std::uint32_t sourceIndex) {
        const std::uint32_t index = this->nextInstruction();
        this->program.instructions.push_back(Instruction{std::move(operation), sourceIndex});
        return index;
    }

    std::uint32_t CompilePass::addSource(std::string_view linePath, SourceSpan sourceSpan, std::string text) {
        const auto index = static_cast<std::uint32_t>(this->program.instructionSources.size());
        this->program.instructionSources.push_back(
            InstructionSource{this->currentTriggerIndex, std::string(linePath), sourceSpan, std::move(text)});
        return index;
    }

    void CompilePass::patchJump(std::uint32_t instructionIndex, std::uint32_t targetInstruction) {
        Operation& operation = this->program.instructions.at(instructionIndex).operation;
        if (auto* jump = std::get_if<Jump>(&operation)) {
            jump->targetInstruction = targetInstruction;
        } else if (auto* jumpIfFalse = std::get_if<JumpIfFalse>(&operation)) {
            jumpIfFalse->targetInstruction = targetInstruction;
        } else if (auto* jumpIfTrue = std::get_if<JumpIfTrue>(&operation)) {
            jumpIfTrue->targetInstruction = targetInstruction;
        } else {
            throw std::logic_error("patching an instruction that is not a jump");
        }
    }

    void CompilePass::useRegisters(std::uint32_t registerCount) {
        this->program.registerCount = std::max(this->program.registerCount, registerCount);
    }

    std::uint32_t CompilePass::textIndex(TextKind textKind, std::string_view utf8) {
        std::vector<TextConstant>& textConstants = this->program.textConstants;
        const auto found = std::find_if(textConstants.begin(),
                                        textConstants.end(),
                                        [textKind, utf8](const TextConstant& textConstant) {
                                            return textConstant.textKind == textKind && textConstant.utf8 == utf8;
                                        });
        if (found != textConstants.end()) {
            return static_cast<std::uint32_t>(found - textConstants.begin());
        }
        textConstants.push_back(TextConstant{textKind, std::string(utf8)});
        return static_cast<std::uint32_t>(textConstants.size() - 1);
    }

    std::uint32_t CompilePass::linkIndex(LinkRequest linkRequest) {
        std::vector<LinkRequest>& linkRequests = this->program.linkRequests;
        const auto found = std::find(linkRequests.begin(), linkRequests.end(), linkRequest);
        if (found != linkRequests.end()) {
            return static_cast<std::uint32_t>(found - linkRequests.begin());
        }
        linkRequests.push_back(std::move(linkRequest));
        return static_cast<std::uint32_t>(linkRequests.size() - 1);
    }

    std::uint32_t CompilePass::variableIndex(std::string_view name) const {
        const std::vector<ProgramVariable>& programVariables = this->program.programVariables;
        const auto found = std::find_if(programVariables.begin(),
                                        programVariables.end(),
                                        [name](const ProgramVariable& programVariable) {
                                            return programVariable.name == name;
                                        });
        if (found == programVariables.end()) {
            throw std::logic_error("no variable " + std::string(name));
        }
        return static_cast<std::uint32_t>(found - programVariables.begin());
    }

    std::uint32_t CompilePass::triggerIndex(std::string_view name) const {
        const std::vector<ProgramTrigger>& programTriggers = this->program.programTriggers;
        const auto found =
            std::find_if(programTriggers.begin(), programTriggers.end(), [name](const ProgramTrigger& programTrigger) {
                return programTrigger.name == name;
            });
        if (found == programTriggers.end()) {
            throw std::logic_error("no trigger " + std::string(name));
        }
        return static_cast<std::uint32_t>(found - programTriggers.begin());
    }

    std::optional<std::uint32_t> CompilePass::predefinedVariableIndex(std::string_view name) const {
        const PredefinedVariableEntry* predefinedVariableEntry = this->functionTable.findPredefinedVariable(name);
        if (!predefinedVariableEntry) {
            return std::nullopt;
        }
        return static_cast<std::uint32_t>(predefinedVariableEntry - this->functionTable.predefinedVariables().data());
    }

    std::uint32_t CompilePass::nextInstruction() const {
        return static_cast<std::uint32_t>(this->program.instructions.size());
    }
}
