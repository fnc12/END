#pragma once

#include "end_triggers/arithmetic.h"
#include "end_triggers/expression.h"
#include "end_triggers/function_table.h"

#include <cstdint>
#include <optional>

namespace etg {

    // The value of a constant integer or boolean expression (literals, operators, min/max/clamp of
    // constants), computed by the trap rules; none when the expression is not one or would fail. The
    // compiler uses it for the arguments the checker requires to be constant (time.every(5),
    // start_player(1)). Fixed numbers are not folded here (none): those arguments are integers, and nothing makes a
    // fixed number an integer.
    class ConstantFolder {
      public:
        explicit ConstantFolder(const FunctionTable& functionTable);

        std::optional<std::int32_t> fold(const Expression& expression) const;

      private:
        const FunctionTable& functionTable;
        Arithmetic arithmetic;

        std::optional<std::int32_t> foldNode(const IntegerLiteral& integerLiteral) const;

        std::optional<std::int32_t> foldNode(const FixedLiteral& fixedLiteral) const;

        std::optional<std::int32_t> foldNode(const BooleanLiteral& booleanLiteral) const;

        std::optional<std::int32_t> foldNode(const TextLiteral& textLiteral) const;

        std::optional<std::int32_t> foldNode(const VariableReference& variableReference) const;

        std::optional<std::int32_t> foldNode(const Call& call) const;

        std::optional<std::int32_t> foldNode(const UnaryOperation& unaryOperation) const;

        std::optional<std::int32_t> foldNode(const BinaryOperation& binaryOperation) const;
    };
}
