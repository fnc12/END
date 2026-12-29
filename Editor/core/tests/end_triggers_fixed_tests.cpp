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

// The trigger language's decimal numbers, type fixed (END-SANDWORM-PLAN.md 5.5, END-TRIGGERS-DESIGN.md 9.2): a
// literal's digits read into Q16.16 and written back without floats, the fixed arithmetic and its trap rules,
// fixed(n), the type of an expression with fixed numbers, the text form's decimal literals and their colour.
#include "end_triggers/arithmetic.h"
#include "end_triggers/expression_helpers.h"
#include "end_triggers/expression_typer.h"
#include "end_triggers/fixed_decimal.h"
#include "end_triggers/fixed_point.h"
#include "end_triggers/highlighter.h"
#include "end_triggers/node_comparator.h"
#include "end_triggers/parser.h"
#include "end_triggers/printer.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

using namespace etg;

namespace {
    constexpr std::int32_t minimumCell = std::numeric_limits<std::int32_t>::min();
    constexpr std::int32_t maximumCell = std::numeric_limits<std::int32_t>::max();

    // The cell of whole + numerator / 65536.
    constexpr std::int32_t cell(std::int32_t whole, std::int32_t numerator = 0) {
        return static_cast<std::int32_t>(static_cast<std::int64_t>(whole) * fixedOne + numerator);
    }

    const Parser parser;
    const Printer printer;
    const NodeComparator nodeComparator;

    Expression parsedExpression(std::string_view text) {
        auto parseResult = parser.parseExpression(text);
        if (const auto* error = std::get_if<Error>(&parseResult)) {
            FAIL(error->describe());
        }
        return std::move(std::get<Spanned<Expression>>(parseResult).node);
    }

    Error parseError(std::string_view text) {
        auto parseResult = parser.parseExpression(text);
        if (const auto* error = std::get_if<Error>(&parseResult)) {
            return *error;
        }
        FAIL("no parse error in " + std::string(text));
        return Error{};
    }
}

TEST_CASE("FixedDecimal", "[decimalCount]") {
    const auto [text, decimals] = GENERATE(table<std::string_view, std::uint32_t>(
        {{"1.5", 1}, {"0.25", 2}, {"12.250", 3}, {"0.0001", 4}, {"1.23456", 5}, {"7", 0}}));
    INFO(text);
    CHECK(FixedDecimal().decimalCount(text) == decimals);
}

TEST_CASE("FixedDecimal", "[read]") {
    const FixedDecimal fixedDecimal;
    SECTION("a literal is its value times 65536, the fraction rounded to the nearest step") {
        const auto [text, value] = GENERATE(table<std::string_view, std::int32_t>({
            {"1.5", cell(1, 32768)},
            {"0.25", cell(0, 16384)},
            {"2.0", cell(2)},
            {"0.0", 0},
            {"0.1", 6554},  // 6553.6
            {"0.0001", 7},  // 6.5536
            {"0.9999", 65529},  // 65529.4
            {"00012.50", cell(12, 32768)},
            {"32767.9999", cell(32767, 65529)},
        }));
        INFO(text);
        CHECK(fixedDecimal.read(text, false) == value);
        CHECK(fixedDecimal.read(text, true) == -value);
    }
    SECTION("the range is -32768.0 to 32767.9999") {
        CHECK(fixedDecimal.read("32768.0", true) == minimumCell);
        CHECK_FALSE(fixedDecimal.read("32768.0", false));
        CHECK_FALSE(fixedDecimal.read("32768.0001", true));
        CHECK_FALSE(fixedDecimal.read("99999999999999999999.5", false));
    }
    SECTION("more than 4 decimals is no literal") {
        CHECK_FALSE(fixedDecimal.read("1.23456", false));
        CHECK_FALSE(fixedDecimal.read("0.00001", false));
        CHECK_FALSE(fixedDecimal.read("1.00000", false));
    }
    SECTION("a text that is not digits, a point and digits is no literal") {
        const std::string_view text = GENERATE(std::string_view("1."),
                                               std::string_view(".5"),
                                               std::string_view("15"),
                                               std::string_view("1.5x"),
                                               std::string_view("1,5"),
                                               std::string_view("1.2.3"));
        INFO(text);
        CHECK_FALSE(fixedDecimal.read(text, false));
    }
}

TEST_CASE("FixedDecimal", "[write]") {
    const FixedDecimal fixedDecimal;
    SECTION("the shortest literal of at least one decimal that reads back to the value") {
        const auto [value, text] = GENERATE(table<std::int32_t, std::string_view>({
            {cell(1, 32768), "1.5"},
            {-cell(1, 32768), "-1.5"},
            {cell(0, 16384), "0.25"},
            {-cell(0, 16384), "-0.25"},
            {0, "0.0"},
            {cell(2), "2.0"},
            {6554, "0.1"},
            {7, "0.0001"},
            {-7, "-0.0001"},
            {cell(32767, 65529), "32767.9999"},
            {minimumCell, "-32768.0"},
        }));
        INFO(text);
        CHECK(fixedDecimal.write(value) == text);
    }
    SECTION("every literal of 4 decimals is its own value and prints back to one that reads the same") {
        std::optional<std::int32_t> previous;
        for (std::int32_t digits = 0; digits < 10000; ++digits) {
            std::string fraction = std::to_string(digits);
            fraction.insert(0, 4 - fraction.size(), '0');
            const std::string text = "3." + fraction;
            const std::optional<std::int32_t> value = fixedDecimal.read(text, false);
            REQUIRE(value);
            if (previous) {
                REQUIRE(*value > *previous);
            }
            previous = value;
            const std::string written = fixedDecimal.write(*value);
            INFO(text + " -> " + written);
            REQUIRE(fixedDecimal.read(written, false) == value);
            REQUIRE(written.size() <= text.size());
        }
    }
    SECTION("a value no literal reads to, made in code, gets the nearest of 4 decimals") {
        CHECK(fixedDecimal.write(1) == "0.0000");
        CHECK(fixedDecimal.write(-1) == "0.0000");
        CHECK(fixedDecimal.write(cell(1, 3)) == "1.0000");
        CHECK(fixedDecimal.write(std::numeric_limits<std::int32_t>::max()) == "32768.0000");
    }
}

TEST_CASE("Arithmetic", "[applyFixed]") {
    const Arithmetic arithmetic;
    const auto [left, binaryOperator, right, value, arithmeticError] =
        GENERATE(table<std::int32_t, BinaryOperator, std::int32_t, std::int32_t, std::optional<ArithmeticError>>({
            {cell(1, 32768), BinaryOperator::add, cell(2, 16384), cell(3, 49152), std::nullopt},
            {cell(32767), BinaryOperator::add, cell(1), 0, ArithmeticError::overflow},
            {minimumCell, BinaryOperator::subtract, 7, 0, ArithmeticError::overflow},
            {cell(1), BinaryOperator::subtract, cell(3, 32768), -cell(2, 32768), std::nullopt},
            {cell(1, 32768), BinaryOperator::multiply, cell(1, 32768), cell(2, 16384), std::nullopt},
            {cell(1, 32768), BinaryOperator::multiply, -cell(2), -cell(3), std::nullopt},
            // The exact product rounded to the nearest cell, halfway to the even one, the same for both signs.
            {7, BinaryOperator::multiply, cell(0, 32768), 4, std::nullopt},  // 0.0001 * 0.5: 3.5 steps
            {-7, BinaryOperator::multiply, cell(0, 32768), -4, std::nullopt},
            {-cell(0, 32768), BinaryOperator::multiply, 7, -4, std::nullopt},  // -0.5 * 0.0001
            {5, BinaryOperator::multiply, cell(0, 32768), 2, std::nullopt},
            {-5, BinaryOperator::multiply, cell(0, 32768), -2, std::nullopt},
            {1, BinaryOperator::multiply, cell(0, 32768), 0, std::nullopt},
            {-1, BinaryOperator::multiply, cell(0, 32768), 0, std::nullopt},  // not one step down
            {3, BinaryOperator::multiply, cell(0, 16384), 1, std::nullopt},  // 0.75 steps
            {-3, BinaryOperator::multiply, cell(0, 16384), -1, std::nullopt},
            {5, BinaryOperator::multiply, cell(0, 16384), 1, std::nullopt},  // 1.25 steps
            {-5, BinaryOperator::multiply, cell(0, 16384), -1, std::nullopt},
            {cell(1, 1), BinaryOperator::multiply, cell(1, 1), cell(1, 2), std::nullopt},
            {cell(181), BinaryOperator::multiply, cell(181), cell(32761), std::nullopt},
            {maximumCell, BinaryOperator::multiply, cell(1), maximumCell, std::nullopt},
            {minimumCell, BinaryOperator::multiply, cell(1), minimumCell, std::nullopt},
            {maximumCell, BinaryOperator::multiply, cell(1, 1), 0, ArithmeticError::overflow},
            // 2147483647.5 steps: the even neighbour is 2^31, one past the largest cell; its negative is the smallest.
            {286331153, BinaryOperator::multiply, 491520, 0, ArithmeticError::overflow},
            {-286331153, BinaryOperator::multiply, 491520, minimumCell, std::nullopt},
            {cell(200), BinaryOperator::multiply, cell(200), 0, ArithmeticError::overflow},
            {minimumCell, BinaryOperator::multiply, -cell(1), 0, ArithmeticError::overflow},
            // The exact quotient rounded to the nearest cell, halfway to the even one, the same for both signs.
            {cell(1), BinaryOperator::divide, cell(3), 21845, std::nullopt},  // 21845.33
            {-cell(1), BinaryOperator::divide, cell(3), -21845, std::nullopt},
            {cell(2), BinaryOperator::divide, cell(3), 43691, std::nullopt},  // 43690.67
            {cell(2), BinaryOperator::divide, -cell(3), -43691, std::nullopt},
            {-cell(2), BinaryOperator::divide, -cell(3), 43691, std::nullopt},
            {cell(7), BinaryOperator::divide, cell(2), cell(3, 32768), std::nullopt},
            {1, BinaryOperator::divide, cell(2), 0, std::nullopt},  // 0.5 steps
            {-1, BinaryOperator::divide, cell(2), 0, std::nullopt},
            {3, BinaryOperator::divide, cell(2), 2, std::nullopt},  // 1.5 steps
            {-3, BinaryOperator::divide, cell(2), -2, std::nullopt},
            {5, BinaryOperator::divide, -cell(2), -2, std::nullopt},  // 2.5 steps
            {7, BinaryOperator::divide, cell(2), 4, std::nullopt},  // 0.0001 / 2.0: 3.5 steps
            {7, BinaryOperator::divide, cell(32767), 0, std::nullopt},
            {maximumCell, BinaryOperator::divide, cell(1), maximumCell, std::nullopt},
            {minimumCell, BinaryOperator::divide, cell(1), minimumCell, std::nullopt},
            {cell(16384) - 1, BinaryOperator::divide, cell(0, 32768), maximumCell - 1, std::nullopt},
            {cell(16384), BinaryOperator::divide, cell(0, 32768), 0, ArithmeticError::overflow},
            {cell(1), BinaryOperator::divide, cell(0, 1), 0, ArithmeticError::overflow},
            {cell(1), BinaryOperator::divide, 0, 0, ArithmeticError::divisionByZero},
            {minimumCell, BinaryOperator::divide, -cell(1), 0, ArithmeticError::overflow},
            // No other operator is a fixed one.
            {cell(7), BinaryOperator::remainder, cell(2), 0, std::nullopt},
            {cell(7), BinaryOperator::wrappingAdd, cell(2), 0, std::nullopt},
        }));
    INFO(std::to_string(left) + " " + std::string(operatorText(binaryOperator)) + " " + std::to_string(right));
    const ArithmeticResult arithmeticResult = arithmetic.applyFixed(binaryOperator, left, right);
    CHECK(arithmeticResult.value == value);
    CHECK(arithmeticResult.arithmeticError == arithmeticError);
}

TEST_CASE("Arithmetic", "[fixedOfInteger]") {
    const auto [integer, value] = GENERATE(table<std::int32_t, std::int32_t>(
        {{3, cell(3)}, {0, 0}, {-1, -cell(1)}, {32767, cell(32767)}, {-32768, minimumCell}}));
    CHECK(Arithmetic().fixedOfInteger(integer) == value);
    CHECK(fixedIntegerRange.contains(integer));
}

TEST_CASE("Arithmetic", "[degreesToRadians]") {
    // degrees * pi / 180 to the nearest cell, pi as 103993 / 33102; every cell's result fits (at most 572 radians).
    const auto [degrees, radians] = GENERATE(table<std::int32_t, std::int32_t>({
        {cell(180), 205887},  // pi: 3.14159 (205887 / 65536 is 3.1415863, pi * 65536 is 205887.4)
        {cell(-180), -205887},  // a negative angle rounds as its positive mirror
        {cell(90), 102944},
        {cell(360), 411775},
        {cell(45), 51472},
        {0, 0},
        {1, 0},  // one step of a degree is less than half a step of a radian
        {maximumCell, 37480660},
        {minimumCell, -37480660},
    }));
    INFO(degrees);
    CHECK(Arithmetic().degreesToRadians(degrees) == radians);
}

TEST_CASE("Arithmetic", "[radiansToDegrees]") {
    const Arithmetic arithmetic;
    SECTION("radians * 180 / pi to the nearest cell") {
        const auto [radians, degrees] = GENERATE(table<std::int32_t, std::int32_t>({
            {205887, 11796456},  // deg_to_rad(180) back: 179.9996, a step of the radians is 0.0009 degrees
            {205888, 11796513},  // 3.1416: 180.0005
            {-205887, -11796456},
            {cell(1), 3754936},  // 57.2958
            {102944, 5898257},
            {0, 0},
            {1, 57},
            {cell(571), 2144068574},  // 32715.89 degrees: still a cell
        }));
        INFO(radians);
        CHECK(arithmetic.radiansToDegrees(radians) == degrees);
    }
    SECTION("a result past the cell is held at its end") {
        const auto [radians, degrees] = GENERATE(table<std::int32_t, std::int32_t>({
            {cell(572), maximumCell},
            {maximumCell, maximumCell},
            {cell(-572), minimumCell},
            {minimumCell, minimumCell},
        }));
        INFO(radians);
        CHECK(arithmetic.radiansToDegrees(radians) == degrees);
    }
}

TEST_CASE("ExpressionTyper", "[typeOf]") {
    auto parseResult = parser.parseTriggerMap("etg 2\n\nvariable fixed Pause = 1.5\nvariable integer Count = 0\n");
    REQUIRE(std::holds_alternative<Spanned<TriggerMap>>(parseResult));
    const TriggerMap& triggerMap = std::get<Spanned<TriggerMap>>(parseResult).node;
    const ExpressionTyper expressionTyper(triggerMap, builtInFunctionTable());
    SECTION("literals, variables and calls have their own types") {
        const auto [text, valueType] = GENERATE(table<std::string_view, std::optional<ValueType>>({
            {"1.5", ValueType::fixed},
            {"2", ValueType::integer},
            {"true", ValueType::boolean},
            {"\"a\"", ValueType::text},
            {"Pause", ValueType::fixed},
            {"Count", ValueType::integer},
            {"Nobody", std::nullopt},
            {"fixed(Count)", ValueType::fixed},
            {"min(1, 2)", ValueType::integer},
        }));
        INFO(text);
        CHECK(expressionTyper.typeOf(parsedExpression(text)) == valueType);
    }
    SECTION("- has its operand's type, not is boolean") {
        CHECK(expressionTyper.typeOf(parsedExpression("-Pause")) == ValueType::fixed);
        CHECK(expressionTyper.typeOf(parsedExpression("-Count")) == ValueType::integer);
        CHECK(expressionTyper.typeOf(parsedExpression("not true")) == ValueType::boolean);
    }
    SECTION("arithmetic is fixed when either side is, comparisons and and/or are boolean") {
        const auto [text, valueType] = GENERATE(table<std::string_view, ValueType>({
            {"Pause * 2", ValueType::fixed},
            {"2 * Pause", ValueType::fixed},
            {"1 + 2.5", ValueType::fixed},
            {"Count + 1", ValueType::integer},
            {"Pause < 2", ValueType::boolean},
            {"Pause == Pause and true", ValueType::boolean},
        }));
        INFO(text);
        CHECK(expressionTyper.typeOf(parsedExpression(text)) == valueType);
    }
}

TEST_CASE("Parser", "[parseExpression]") {
    SECTION("a decimal literal is read into its Q16.16 value, a minus right before it makes it negative") {
        const auto [text, value] = GENERATE(table<std::string_view, std::int32_t>({
            {"1.5", cell(1, 32768)},
            {"-0.25", -cell(0, 16384)},
            {"0.0001", 7},
            {"32767.9999", cell(32767, 65529)},
            {"-32768.0", minimumCell},
        }));
        INFO(text);
        CHECK(nodeComparator.compare(parsedExpression(text), fixedLiteral(value)));
    }
    SECTION("- before parentheses or a name negates") {
        CHECK(nodeComparator.compare(parsedExpression("-(1.5)"),
                                     unaryOperation(UnaryOperator::negate, fixedLiteral(cell(1, 32768)))));
        CHECK(nodeComparator.compare(
            parsedExpression("2.0 - -1.5"),
            binaryOperation(BinaryOperator::subtract, fixedLiteral(cell(2)), fixedLiteral(-cell(1, 32768)))));
    }
    SECTION("more than 4 decimals is a parse error where the number starts") {
        const auto [text, column] =
            GENERATE(table<std::string_view, std::uint32_t>({{"1.23456", 1}, {"1 + -1.00000", 5}, {"(0.00001)", 2}}));
        INFO(text);
        const Error error = parseError(text);
        CHECK(error.errorKind == ErrorKind::tooManyDecimals);
        CHECK(error.sourceSpan.column == column);
        CHECK(error.message.find("more than 4 decimals") != std::string::npos);
    }
    SECTION("a decimal outside -32768.0 .. 32767.9999 is a parse error") {
        const auto [text, column] =
            GENERATE(table<std::string_view, std::uint32_t>({{"32768.0", 1}, {"1 + -32768.0001", 5}}));
        INFO(text);
        const Error error = parseError(text);
        CHECK(error.errorKind == ErrorKind::fixedTooLarge);
        CHECK(error.sourceSpan.column == column);
    }
    SECTION("a point without digits after it is no decimal") {
        CHECK(parseError("1.").errorKind == ErrorKind::unexpectedCharacter);
        CHECK(parseError(".5").errorKind == ErrorKind::unexpectedCharacter);
    }
}

TEST_CASE("Printer", "[print]") {
    SECTION("decimal literals print as their shortest decimals and read back to the same tree") {
        const auto [text, canonical] = GENERATE(table<std::string_view, std::string_view>({
            {"1.50", "1.5"},
            {"Pause * 2 + -0.25", "Pause * 2 + -0.25"},
            {"-(1.5)", "-(1.5)"},
            {"-Pause / 3.0 >= 0.0001", "-Pause / 3.0 >= 0.0001"},
            {"fixed(3) - 007.0", "fixed(3) - 7.0"},
        }));
        INFO(text);
        const Expression expression = parsedExpression(text);
        CHECK(printer.print(expression) == canonical);
        CHECK(nodeComparator.compare(parsedExpression(printer.print(expression)), expression));
    }
    SECTION("the negation of a decimal literal built in code keeps its parentheses") {
        CHECK(printer.print(unaryOperation(UnaryOperator::negate, fixedLiteral(-cell(1, 32768)))) == "-(-1.5)");
    }
}

TEST_CASE("Highlighter", "[highlight]") {
    std::vector<std::string> described;
    const std::string_view text = "Pause * 1.25";
    for (const HighlightToken& highlightToken: Highlighter().highlight(text)) {
        described.push_back(std::string(text.substr(highlightToken.byteStart, highlightToken.byteLength)) + ":" +
                            std::string(highlightKindName(highlightToken.highlightKind)));
    }
    CHECK(described == std::vector<std::string>{"Pause:variable", "*:operator", "1.25:number"});
}

TEST_CASE("Arithmetic", "[waitFrames]") {
    const Arithmetic arithmetic;
    SECTION("seconds above 0 are their logic frames, seconds times 30 rounded up, from the exact Q16.16 value") {
        const auto [seconds, frames] = GENERATE(table<std::int32_t, std::uint32_t>({
            {1, 1},  // 1/65536 s
            {65536, 30},  // 1.0
            {98304, 45},  // 1.5
            {2184, 1},  // 30 * 2184 = 65520, just below one frame
            {2185, 2},  // 30 * 2185 = 65550, just above
            {4369, 2},  // 30 * 4369 = 131070, just below two frames
            {std::numeric_limits<std::int32_t>::max(), 983040},  // 32767.99998 s
        }));
        INFO(seconds);
        CHECK(arithmetic.waitFrames(seconds) == frames);
    }
    SECTION("no time or less has no frames") {
        const std::int32_t seconds = GENERATE(0, -1, -98304, std::numeric_limits<std::int32_t>::min());
        CHECK_FALSE(arithmetic.waitFrames(seconds));
    }
}
