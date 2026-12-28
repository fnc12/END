#pragma once

#include "constant_folder.h"

#include "end_triggers/expression_typer.h"
#include "end_triggers/function_table.h"
#include "end_triggers/printer.h"
#include "end_triggers/program.h"
#include "end_triggers/trigger_map.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace etg {

    // One compilation of one checked trigger set (compiler.h). Registers are used like a stack: an
    // expression compiled into register r uses only r and the registers above it; a statement starts
    // at register 0.
    class CompilePass {
      public:
        CompilePass(const TriggerMap& triggerMap, const FunctionTable& functionTable);

        Program run();

      private:
        const TriggerMap& triggerMap;
        const FunctionTable& functionTable;
        Printer printer;
        ConstantFolder constantFolder;
        ExpressionTyper expressionTyper;
        Program program;
        std::optional<std::uint32_t> currentTriggerIndex;

        void collectNames();

        void compileInitialization();

        void compileTrigger(const Spanned<Trigger>& trigger, std::uint32_t triggerIndex);

        TriggerEvent compileEvent(const Call& call) const;

        void compileActions(const std::vector<Spanned<Action>>& actions, std::string_view parentPath);

        void compileActionNode(const Call& call, SourceSpan sourceSpan, std::string_view linePath);

        void compileActionNode(const SetVariable& setVariable, SourceSpan sourceSpan, std::string_view linePath);

        void compileActionNode(const IfThenElse& ifThenElse, SourceSpan sourceSpan, std::string_view linePath);

        void compileActionNode(const Comment& comment, SourceSpan sourceSpan, std::string_view linePath);

        // A write of a user or predefined variable: the keys into registers 0.., the value after them.
        void compileWrite(const VariableReference& variableReference,
                          const Spanned<Expression>& expression,
                          std::uint32_t sourceIndex);

        void compileExpression(const Expression& expression,
                               SourceSpan sourceSpan,
                               std::string_view linePath,
                               std::uint32_t targetRegister);

        // An expression where a value of expectedType is expected: an integer literal where a fixed number is expected
        // is loaded as one (2 is 2.0, END-SANDWORM-PLAN.md 5.5); anything else as compileExpression.
        void compileExpressionAs(const Spanned<Expression>& expression,
                                 ValueType expectedType,
                                 std::string_view linePath,
                                 std::uint32_t targetRegister);

        void compileExpressionNode(const IntegerLiteral& integerLiteral,
                                   std::string_view linePath,
                                   std::uint32_t sourceIndex,
                                   std::uint32_t targetRegister);

        void compileExpressionNode(const FixedLiteral& fixedLiteral,
                                   std::string_view linePath,
                                   std::uint32_t sourceIndex,
                                   std::uint32_t targetRegister);

        void compileExpressionNode(const BooleanLiteral& booleanLiteral,
                                   std::string_view linePath,
                                   std::uint32_t sourceIndex,
                                   std::uint32_t targetRegister);

        void compileExpressionNode(const TextLiteral& textLiteral,
                                   std::string_view linePath,
                                   std::uint32_t sourceIndex,
                                   std::uint32_t targetRegister);

        void compileExpressionNode(const VariableReference& variableReference,
                                   std::string_view linePath,
                                   std::uint32_t sourceIndex,
                                   std::uint32_t targetRegister);

        void compileExpressionNode(const Call& call,
                                   std::string_view linePath,
                                   std::uint32_t sourceIndex,
                                   std::uint32_t targetRegister);

        void compileExpressionNode(const UnaryOperation& unaryOperation,
                                   std::string_view linePath,
                                   std::uint32_t sourceIndex,
                                   std::uint32_t targetRegister);

        void compileExpressionNode(const BinaryOperation& binaryOperation,
                                   std::string_view linePath,
                                   std::uint32_t sourceIndex,
                                   std::uint32_t targetRegister);

        // The arguments into registers target.., then the call; its result in target.
        void compileCall(const Call& call,
                         std::string_view linePath,
                         std::uint32_t sourceIndex,
                         std::uint32_t targetRegister);

        // Whether a call of the function is resolved once at link time when its arguments are
        // constants: an engine value that is constant (start_player, object_type) or a lookup whose
        // parameters are all constants (area).
        bool isLinked(const FunctionEntry& functionEntry) const;

        // The link request of a call whose arguments are all constants; none otherwise.
        std::optional<LinkRequest> linkRequest(const Call& call) const;

        // The text of a name argument (a text literal, the checker made sure).
        const std::string& textArgument(const Call& call, std::size_t argumentIndex) const;

        std::uint32_t emit(Operation operation, std::uint32_t sourceIndex);

        std::uint32_t addSource(std::string_view linePath, SourceSpan sourceSpan, std::string text);

        // The jump at instructionIndex now goes to targetInstruction.
        void patchJump(std::uint32_t instructionIndex, std::uint32_t targetInstruction);

        void useRegisters(std::uint32_t registerCount);

        std::uint32_t textIndex(TextKind textKind, std::string_view utf8);

        std::uint32_t linkIndex(LinkRequest linkRequest);

        std::uint32_t variableIndex(std::string_view name) const;

        std::uint32_t triggerIndex(std::string_view name) const;

        // The index of a predefined variable in the function table; none for a user variable.
        std::optional<std::uint32_t> predefinedVariableIndex(std::string_view name) const;

        std::uint32_t nextInstruction() const;
    };
}
