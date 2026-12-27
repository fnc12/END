/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#pragma once

#include "expression.h"
#include "function_table.h"
#include "trigger_map.h"
#include "value_type.h"

#include <optional>

namespace etg {

    // The type an expression has, from the variables of its set and the function table, for the compiler (which
    // + is a fixed one, where an integer literal is read as fixed) and the editor's argument dialog (what a slot next
    // to it must be); none when it cannot be told (an unknown name). The checker is what says it is wrong.
    class ExpressionTyper {
      public:
        ExpressionTyper(const TriggerMap& triggerMap, const FunctionTable& functionTable);

        std::optional<ValueType> typeOf(const Expression& expression) const;

        std::optional<ValueType> typeOf(const VariableReference& variableReference) const;

      private:
        const TriggerMap& triggerMap;
        const FunctionTable& functionTable;

        std::optional<ValueType> typeOfNode(const IntegerLiteral& integerLiteral) const;

        std::optional<ValueType> typeOfNode(const FixedLiteral& fixedLiteral) const;

        std::optional<ValueType> typeOfNode(const BooleanLiteral& booleanLiteral) const;

        std::optional<ValueType> typeOfNode(const TextLiteral& textLiteral) const;

        std::optional<ValueType> typeOfNode(const VariableReference& variableReference) const;

        std::optional<ValueType> typeOfNode(const Call& call) const;

        std::optional<ValueType> typeOfNode(const UnaryOperation& unaryOperation) const;

        std::optional<ValueType> typeOfNode(const BinaryOperation& binaryOperation) const;
    };
}
