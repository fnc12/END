#include "end_triggers/runtime_error_printer.h"

#include "end_triggers/expression_helpers.h"
#include "end_triggers/fixed_decimal.h"
#include "end_triggers/printer.h"

namespace etg {

    RuntimeErrorPrinter::RuntimeErrorPrinter(const FunctionTable& functionTable) : functionTable(functionTable) {}

    std::string RuntimeErrorPrinter::describe(const Program& program, const RuntimeError& runtimeError) const {
        const InstructionSource& instructionSource = this->sourceOf(program, runtimeError);
        std::string text;
        if (instructionSource.triggerIndex) {
            text = "Trigger " + this->quoted(program.programTriggers.at(*instructionSource.triggerIndex).name) +
                   " failed: ";
        } else {
            text = "The start values failed: ";
        }
        const Operation& operation = program.instructions.at(runtimeError.instructionIndex).operation;
        if (std::holds_alternative<ApplyFixedOperator>(operation) &&
            runtimeError.runtimeErrorKind == RuntimeErrorKind::overflow) {
            text += "fixed overflow";
        } else {
            text += this->what(runtimeError.runtimeErrorKind);
        }
        text += " in " + instructionSource.linePath + " (" + instructionSource.text + ": " +
                this->operands(program, runtimeError) + ")";
        return text;
    }

    std::string RuntimeErrorPrinter::logLine(const Program& program, const RuntimeError& runtimeError) const {
        const InstructionSource& instructionSource = this->sourceOf(program, runtimeError);
        std::string triggerName;
        if (instructionSource.triggerIndex) {
            triggerName = program.programTriggers.at(*instructionSource.triggerIndex).name;
        }
        std::string line = "TRIGGER_ERROR frame=" + std::to_string(runtimeError.frame);
        line += " trigger=" + this->quoted(triggerName);
        line += " path=" + instructionSource.linePath;
        line += " line=" + std::to_string(instructionSource.sourceSpan.line);
        line += " column=" + std::to_string(instructionSource.sourceSpan.column);
        line += " length=" + std::to_string(instructionSource.sourceSpan.length);
        line += " kind=" + std::string(runtimeErrorKindName(runtimeError.runtimeErrorKind));
        line += " message=" + this->quoted(this->describe(program, runtimeError));
        return line;
    }

    std::string RuntimeErrorPrinter::quoted(std::string_view text) const {
        return Printer(this->functionTable).print(textLiteral(std::string(text)));
    }

    const InstructionSource& RuntimeErrorPrinter::sourceOf(const Program& program,
                                                           const RuntimeError& runtimeError) const {
        const Instruction& instruction = program.instructions.at(runtimeError.instructionIndex);
        return program.instructionSources.at(instruction.sourceIndex);
    }

    std::string RuntimeErrorPrinter::what(RuntimeErrorKind runtimeErrorKind) const {
        switch (runtimeErrorKind) {
            case RuntimeErrorKind::overflow:
                return "integer overflow";
            case RuntimeErrorKind::divisionByZero:
                return "division by zero";
            case RuntimeErrorKind::outOfRange:
                return "value out of range";
            case RuntimeErrorKind::noSuchEntry:
                return "no such entry";
            case RuntimeErrorKind::instructionBudget:
                return "instruction budget used up";
            case RuntimeErrorKind::eventDepth:
                return "engine events nested too deep";
            case RuntimeErrorKind::tooManyWaits:
                return "too many waits";
        }
        return "error";
    }

    std::string RuntimeErrorPrinter::rangeText(const std::optional<Range>& range) const {
        if (!range) {
            return "";
        }
        return " (allowed " + std::to_string(range->minimum) + ".." + std::to_string(range->maximum) + ")";
    }

    std::string RuntimeErrorPrinter::operands(const Program& program, const RuntimeError& runtimeError) const {
        const Operation& operation = program.instructions.at(runtimeError.instructionIndex).operation;
        const std::string first = std::to_string(runtimeError.firstOperand);
        const std::string second = std::to_string(runtimeError.secondOperand);
        if (runtimeError.runtimeErrorKind == RuntimeErrorKind::instructionBudget) {
            return "after " + first + " instructions";
        }
        if (runtimeError.runtimeErrorKind == RuntimeErrorKind::eventDepth) {
            const FunctionEntry& eventEntry =
                this->functionTable.at(static_cast<FunctionId>(runtimeError.secondOperand));
            return std::string(eventEntry.id) + " raised inside " + first + " nested runs";
        }
        if (runtimeError.runtimeErrorKind == RuntimeErrorKind::tooManyWaits) {
            return first + " runs wait already";
        }
        if (std::holds_alternative<Suspend>(operation)) {
            return "seconds = " + FixedDecimal().write(runtimeError.firstOperand) + ", allowed above 0";
        }
        if (const auto* applyBinaryOperator = std::get_if<ApplyBinaryOperator>(&operation)) {
            return first + " " + std::string(operatorText(applyBinaryOperator->binaryOperator)) + " " + second;
        }
        if (const auto* applyFixedOperator = std::get_if<ApplyFixedOperator>(&operation)) {
            const FixedDecimal fixedDecimal;
            return fixedDecimal.write(runtimeError.firstOperand) + " " +
                   std::string(operatorText(applyFixedOperator->binaryOperator)) + " " +
                   fixedDecimal.write(runtimeError.secondOperand);
        }
        if (std::holds_alternative<ApplyUnaryOperator>(operation)) {
            return "-(" + first + ")";
        }
        if (const auto* storePredefinedVariable = std::get_if<StorePredefinedVariable>(&operation)) {
            const PredefinedVariableEntry& predefinedVariableEntry =
                this->functionTable.predefinedVariableAt(storePredefinedVariable->predefinedVariableIndex);
            if (runtimeError.runtimeErrorKind == RuntimeErrorKind::outOfRange) {
                return std::string(predefinedVariableEntry.name) + " = " + first +
                       this->rangeText(predefinedVariableEntry.range);
            }
            return std::string(predefinedVariableEntry.name) + " has no value for the key " + first;
        }
        if (const auto* loadPredefinedVariable = std::get_if<LoadPredefinedVariable>(&operation)) {
            const PredefinedVariableEntry& predefinedVariableEntry =
                this->functionTable.predefinedVariableAt(loadPredefinedVariable->predefinedVariableIndex);
            return std::string(predefinedVariableEntry.name) + " has no value for the key " + first;
        }
        if (const auto* callFunction = std::get_if<CallFunction>(&operation)) {
            const FunctionEntry& functionEntry = this->functionTable.at(callFunction->functionId);
            const auto parameterIndex = static_cast<std::size_t>(runtimeError.secondOperand);
            std::optional<Range> range;
            if (parameterIndex < functionEntry.parameters.size()) {
                range = functionEntry.parameters[parameterIndex].range;
            }
            return std::string(functionEntry.id) + " argument " + std::to_string(parameterIndex + 1) + " = " + first +
                   this->rangeText(range);
        }
        return first;
    }
}
