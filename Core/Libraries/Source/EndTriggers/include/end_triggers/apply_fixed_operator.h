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

#include "binary_operator.h"

#include <cstdint>

namespace etg {

    // r[target] = r[left] op r[right] on two fixed numbers (Q16.16 cells): + - * / by the trap rules of
    // Arithmetic::applyFixed. Comparisons of fixed numbers compare the cells (ApplyBinaryOperator), and unary -
    // negates the cell (ApplyUnaryOperator).
    struct ApplyFixedOperator {
        BinaryOperator binaryOperator = BinaryOperator::add;
        std::uint32_t leftRegister = 0;
        std::uint32_t rightRegister = 0;
        std::uint32_t targetRegister = 0;

        bool operator==(const ApplyFixedOperator&) const = default;
    };
}
