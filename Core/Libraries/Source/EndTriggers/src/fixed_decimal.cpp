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

#include "end_triggers/fixed_decimal.h"

#include "characters.h"

#include "end_triggers/fixed_point.h"

#include <limits>

namespace etg {

    std::uint32_t FixedDecimal::decimalCount(std::string_view digitsText) const {
        const std::size_t point = digitsText.find('.');
        if (point == std::string_view::npos) {
            return 0;
        }
        return static_cast<std::uint32_t>(digitsText.size() - point - 1);
    }

    std::optional<std::int32_t> FixedDecimal::read(std::string_view digitsText, bool negative) const {
        const std::size_t point = digitsText.find('.');
        if (point == std::string_view::npos || point == 0 || point + 1 == digitsText.size() ||
            this->decimalCount(digitsText) > fixedMaximumDecimals) {
            return std::nullopt;
        }
        // Past 32768 no fixed number is left, so the whole part stops growing there.
        constexpr std::int64_t wholeLimit = -static_cast<std::int64_t>(fixedIntegerRange.minimum);
        std::int64_t wholePart = 0;
        for (const char character: digitsText.substr(0, point)) {
            if (!isDigit(character)) {
                return std::nullopt;
            }
            wholePart = wholePart * 10 + (character - '0');
            if (wholePart > wholeLimit) {
                return std::nullopt;
            }
        }
        std::int64_t digits = 0;
        std::int64_t scale = 1;
        for (const char character: digitsText.substr(point + 1)) {
            if (!isDigit(character)) {
                return std::nullopt;
            }
            digits = digits * 10 + (character - '0');
            scale *= 10;
        }
        const std::int64_t magnitude = wholePart * fixedOne + this->fractionOf(digits, scale);
        std::int64_t value = magnitude;
        if (negative) {
            value = -magnitude;
        }
        if (value < std::numeric_limits<std::int32_t>::min() || value > std::numeric_limits<std::int32_t>::max()) {
            return std::nullopt;
        }
        return static_cast<std::int32_t>(value);
    }

    std::string FixedDecimal::write(std::int32_t value) const {
        std::int64_t magnitude = value;
        if (value < 0) {
            magnitude = -magnitude;
        }
        std::int64_t wholePart = magnitude / fixedOne;
        const std::int64_t fraction = magnitude % fixedOne;
        std::uint32_t decimals = 1;
        std::int64_t scale = 10;
        std::int64_t digits = this->nearestDigits(fraction, scale);
        while (decimals < fixedMaximumDecimals && this->fractionOf(digits, scale) != fraction) {
            ++decimals;
            scale *= 10;
            digits = this->nearestDigits(fraction, scale);
        }
        // Only the nearest of 4 decimals of a cell no literal reads to can round up to the next whole number.
        if (digits == scale) {
            ++wholePart;
            digits = 0;
        }
        std::string text;
        if (value < 0 && (wholePart != 0 || digits != 0)) {
            text += '-';
        }
        text += std::to_string(wholePart);
        text += '.';
        const std::string digitsText = std::to_string(digits);
        text.append(decimals - digitsText.size(), '0');
        text += digitsText;
        return text;
    }

    std::int64_t FixedDecimal::nearestDigits(std::int64_t fraction, std::int64_t scale) const {
        return (fraction * scale * 2 + fixedOne) / (fixedOne * 2);
    }

    std::int64_t FixedDecimal::fractionOf(std::int64_t digits, std::int64_t scale) const {
        return (digits * fixedOne * 2 + scale) / (scale * 2);
    }
}
