// The EndTriggers checker: the Hormuz set compiles, and every compile error kind (names, types,
// kinds of lines, constants and ranges, event responses, games, constant overflow and division by
// zero) with where it points; the trap and wrap arithmetic itself; the function table.
#include "end_triggers_fixtures.h"

#include "end_triggers/arithmetic.h"
#include "end_triggers/checker.h"
#include "end_triggers/text_form.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <string_view>

using namespace etg;
using namespace end_triggers_tests;

namespace {
    TriggerMap parsed(std::string_view text, const FunctionTable& table = functionTable()) {
        auto result = parseFile(text, table);
        if (const auto* error = std::get_if<Error>(&result)) {
            FAIL(error->describe());
        }
        return std::move(std::get<TriggerMap>(result));
    }

    std::string describe(const std::vector<Error>& errors) {
        std::string out;
        for (const Error& error: errors) {
            out += error.describe() + "\n";
        }
        return out;
    }

    // The names of the Hormuz test map.
    class HormuzNames : public MapNames {
      public:
        bool hasArea(std::string_view name) const override {
            return name == "Strait" || name == "Kharg";
        }
        bool hasUnitType(std::string_view name) const override {
            return name == "TechOilDerrick";
        }
        bool hasLabel(std::string_view label) const override {
            return label == "MAP:HormuzOilIncome" || label == "MAP:HormuzCrisis";
        }
    };
    const HormuzNames hormuzNames;

    // A set with one trigger: the variables, then the trigger's events, conditions and actions.
    std::string
    set(std::string_view variables, std::string_view events, std::string_view conditions, std::string_view actions) {
        std::string text = "etg 1\n\n";
        text += variables;
        text += "trigger \"T\" {\n  events {\n";
        text += events;
        text += "  }\n";
        if (!conditions.empty()) {
            text += "  conditions {\n";
            text += conditions;
            text += "  }\n";
        }
        text += "  actions {\n";
        text += actions;
        text += "  }\n}\n";
        return text;
    }

    std::vector<Error> errorsOf(const std::string& text, const CheckOptions& options = {}) {
        return check(parsed(text, options.table ? *options.table : functionTable()), options);
    }

    // Exactly one error, of this kind, at this line and column.
    void expectOne(const std::string& text,
                   ErrorKind kind,
                   std::uint32_t line,
                   std::uint32_t column,
                   const CheckOptions& options = {}) {
        INFO(text);
        const std::vector<Error> errors = errorsOf(text, options);
        INFO(describe(errors));
        REQUIRE(errors.size() == 1);
        CHECK(errors[0].kind == kind);
        CHECK(errors[0].span.line == line);
        CHECK(errors[0].span.column == column);
        CHECK_FALSE(errors[0].message.empty());
    }
    void expectKind(const std::string& text, ErrorKind kind, const CheckOptions& options = {}) {
        INFO(text);
        const std::vector<Error> errors = errorsOf(text, options);
        INFO(describe(errors));
        CHECK(std::any_of(errors.begin(), errors.end(), [kind](const Error& e) {
            return e.kind == kind;
        }));
    }
    void expectClean(const std::string& text, const CheckOptions& options = {}) {
        INFO(text);
        const std::vector<Error> errors = errorsOf(text, options);
        INFO(describe(errors));
        CHECK(errors.empty());
    }

    // set("", events, "", "    <action>\n"): the action is on line 7, its text from column 5.
    std::string action(std::string_view line, std::string_view variables = "variable integer X = 0\n\n") {
        return set(variables, "    time.every(5)\n", "", "    " + std::string(line) + "\n");
    }
    constexpr std::uint32_t actionLine = 10;  // with the variables line and the blank after it
}

TEST_CASE("end triggers: the Hormuz tension set checks clean", "[end_triggers]") {
    const TriggerMap map = parsed(hormuzTension);
    const CheckOptions options{Game::zeroHour, &hormuzNames};
    const std::vector<Error> errors = check(map, options);
    INFO(describe(errors));
    CHECK(errors.empty());
    // The same set for the base game: every function of the set exists in both games.
    CHECK(check(map, CheckOptions{Game::generals, &hormuzNames}).empty());
    // The design's example too (with every name accepted).
    CHECK(check(parsed(designExample)).empty());

    // A map without the strait: the areas are unknown names, pointed at in their triggers.
    class NoStrait : public HormuzNames {
      public:
        bool hasArea(std::string_view name) const override {
            return name == "Kharg";
        }
    };
    const NoStrait noStrait;
    const std::vector<Error> missing = check(map, CheckOptions{Game::zeroHour, &noStrait});
    INFO(describe(missing));
    REQUIRE(missing.size() == 2);
    for (const Error& error: missing) {
        CHECK(error.kind == ErrorKind::unknownName);
        CHECK(error.message == "no area 'Strait'");
    }
    CHECK(missing[0].trigger == std::size_t(1));
    CHECK(missing[0].span.line == 25);
    CHECK(missing[0].span.column == 24);
    CHECK(missing[1].trigger == std::size_t(2));
}

TEST_CASE("end triggers: names", "[end_triggers]") {
    expectOne("etg 1\ncategory \"A\"\ncategory \"A\"\n", ErrorKind::duplicateName, 3, 1);
    expectOne("etg 1\ncategory \"\"\n", ErrorKind::invalidName, 2, 1);
    expectOne("etg 1\nvariable integer A = 0\nvariable integer A = 1\n", ErrorKind::duplicateName, 3, 1);
    expectOne("etg 1\nvariable integer DepositAmount = 0\n", ErrorKind::duplicateName, 2, 1);
    expectOne("etg 1\ntrigger \"T\" {\n  events {\n  }\n  actions {\n  }\n}\n"
              "trigger \"T\" {\n  events {\n  }\n  actions {\n  }\n}\n",
              ErrorKind::duplicateName,
              8,
              1);
    expectOne("etg 1\ntrigger \"\" {\n  events {\n  }\n  actions {\n  }\n}\n", ErrorKind::invalidName, 2, 1);
    expectOne("etg 1\ntrigger \"T\" category \"Nope\" {\n  events {\n  }\n  actions {\n  }\n}\n",
              ErrorKind::unknownCategory,
              2,
              1);
    expectOne(action("set Y = 1"), ErrorKind::unknownVariable, actionLine, 5);
    expectOne(action("set X = Y"), ErrorKind::unknownVariable, actionLine, 13);
    expectOne(action("message.all(label(\"\"))"), ErrorKind::unknownName, actionLine, 23);
    expectOne(action("trigger.enable(trigger(\"Other\"), true)"), ErrorKind::unknownName, actionLine, 28);
    expectClean(action("trigger.enable(trigger(\"T\"), true)"));
    // Names must be written as names: a text in quotes.
    expectOne(action("oil.hide_income(unit_type(label(\"MAP:X\")))"), ErrorKind::notConstant, actionLine, 31);

    const CheckOptions hormuz{Game::zeroHour, &hormuzNames};
    expectOne(action("message.all(label(\"MAP:Nope\"))"), ErrorKind::unknownName, actionLine, 23, hormuz);
    expectOne(action("oil.hide_income(unit_type(\"Tank\"))"), ErrorKind::unknownName, actionLine, 31, hormuz);

    // Trees built in code can hold names the text form cannot carry.
    TriggerMap built;
    built.variables.push_back(Variable{"two words", ValueType::integer, integer(0)});
    built.variables.push_back(Variable{"if", ValueType::integer, integer(0)});
    const std::vector<Error> errors = check(built);
    REQUIRE(errors.size() == 2);
    CHECK(errors[0].kind == ErrorKind::invalidName);
    CHECK(errors[1].kind == ErrorKind::invalidName);
}

TEST_CASE("end triggers: types", "[end_triggers]") {
    expectOne(set("variable integer X = 0\n", "    time.every(5)\n", "    X + 1\n", ""), ErrorKind::typeMismatch, 9, 5);
    expectOne(action("if X {\n    }"), ErrorKind::typeMismatch, actionLine, 8);
    expectOne(action("set X = true"), ErrorKind::typeMismatch, actionLine, 13);
    expectOne(action("set X = 1 + true"), ErrorKind::typeMismatch, actionLine, 13);
    expectOne(action("set X = -true"), ErrorKind::typeMismatch, actionLine, 13);
    expectOne(action("if not X {\n    }"), ErrorKind::typeMismatch, actionLine, 8);
    expectOne(action("if X and true {\n    }"), ErrorKind::typeMismatch, actionLine, 8);
    expectOne(action("if X < true {\n    }"), ErrorKind::typeMismatch, actionLine, 8);
    expectOne(action("if \"a\" == \"a\" {\n    }"), ErrorKind::typeMismatch, actionLine, 8);
    expectOne(action("if start_player(1) < player(2) {\n    }"), ErrorKind::typeMismatch, actionLine, 8);
    expectClean(action("if start_player(1) == player(2) {\n    }"));
    expectOne(action("message.all(5)"), ErrorKind::typeMismatch, actionLine, 17);
    expectOne(action("oil.set_income(unit_type(\"A\"), \"100\")"), ErrorKind::typeMismatch, actionLine, 36);
    expectOne(action("set X = min(1)"), ErrorKind::wrongArgumentCount, actionLine, 13);
    expectOne(action("oil.hide_income()"), ErrorKind::wrongArgumentCount, actionLine, 5);
    // An error below is reported once, not again by every node above it.
    expectOne(action("set X = 1 + (2 * (true - 3))"), ErrorKind::typeMismatch, actionLine, 23);

    // Variables of format version 1: integer, boolean, player.
    expectClean("etg 1\nvariable integer A = -5\nvariable boolean B = not true\nvariable player P = start_player(1)\n");
    expectOne("etg 1\nvariable unit U = event.unit()\n", ErrorKind::notAVariableType, 2, 1);
    expectOne("etg 1\nvariable area R = area(\"A\")\n", ErrorKind::notAVariableType, 2, 1);
    expectOne("etg 1\nvariable boolean B = 1\n", ErrorKind::typeMismatch, 2, 22);
}

TEST_CASE("end triggers: kinds of lines", "[end_triggers]") {
    expectOne(set("", "    message.all(\"a\")\n", "", ""), ErrorKind::wrongKind, 5, 5);
    expectOne(set("", "    min(1, 2)\n", "", ""), ErrorKind::wrongKind, 5, 5);
    expectOne(action("unit.dies()"), ErrorKind::wrongKind, actionLine, 5);
    expectOne(action("area(\"A\")"), ErrorKind::wrongKind, actionLine, 5);
    expectOne(action("set X = time.every(5)"), ErrorKind::wrongKind, actionLine, 13);
    expectOne(action("if oil.hide_income(unit_type(\"\")) {\n    }"), ErrorKind::wrongKind, actionLine, 8);
}

TEST_CASE("end triggers: constants and ranges", "[end_triggers]") {
    // Event arguments are constants within range (a period becomes frames at compile time).
    expectOne(set("variable integer X = 5\n\n", "    time.every(X)\n", "", ""), ErrorKind::notConstant, 7, 16);
    expectOne(set("", "    time.every(0)\n", "", ""), ErrorKind::outOfRange, 5, 16);
    expectOne(set("", "    time.every(71582789)\n", "", ""), ErrorKind::outOfRange, 5, 16);
    expectClean(set("", "    time.every(71582788)\n", "", ""));
    expectClean(set("", "    time.every(2 * 5)\n", "", ""));
    // Variable initial values are constants: literals, folded expressions, constant functions.
    expectClean("etg 1\nvariable integer A = min(3, 2) * clamp(50, 0, 10)\n");
    expectOne("etg 1\nvariable integer A = 0\nvariable integer B = A\n", ErrorKind::notConstant, 3, 22);
    expectOne("etg 1\nvariable player P = player(9)\n", ErrorKind::outOfRange, 2, 28);
    // DepositAmount and the income action take 0..100000; a constant outside is an error, also
    // when it is folded.
    expectOne(action("set DepositAmount[unit_type(\"TechOilDerrick\")] = 100001"),
              ErrorKind::outOfRange,
              actionLine,
              54);
    expectOne(action("set DepositAmount[unit_type(\"A\")] = min(200000, 100001)"),
              ErrorKind::outOfRange,
              actionLine,
              41);
    expectOne(action("oil.set_income(unit_type(\"\"), -1)"), ErrorKind::outOfRange, actionLine, 35);
    expectClean(action("set DepositAmount[unit_type(\"A\")] = X * 1000"));
    expectClean(action("oil.set_income(unit_type(\"\"), 100000)"));
    // A predefined variable's initial value: a constant, in range, once per key.
    expectClean(
        "etg 1\ninitial DepositAmount[unit_type(\"A\")] = 150\ninitial DepositAmount[unit_type(\"B\")] = 150\n");
    expectOne("etg 1\ninitial DepositAmount[unit_type(\"A\")] = -1\n", ErrorKind::outOfRange, 2, 41);
    expectOne("etg 1\nvariable integer V = 1\ninitial DepositAmount[unit_type(\"A\")] = V\n",
              ErrorKind::notConstant,
              3,
              41);
    expectOne("etg 1\ninitial DepositAmount[unit_type(\"A\")] = 1\ninitial DepositAmount[unit_type(\"A\")] = 2\n",
              ErrorKind::duplicateName,
              3,
              1);
    expectOne("etg 1\nvariable integer V = 0\ninitial V = 1\n", ErrorKind::unknownVariable, 3, 1);
}

TEST_CASE("end triggers: keys and every type", "[end_triggers]") {
    expectOne(action("set DepositAmount = 5"), ErrorKind::wrongKeys, actionLine, 5);
    expectOne(action("set X = DepositAmount[unit_type(\"A\"), 1]"), ErrorKind::wrongKeys, actionLine, 13);
    expectOne(action("set X = DepositAmount[1]"), ErrorKind::wrongKeys, actionLine, 27);
    expectOne(action("set X[1] = 5"), ErrorKind::wrongKeys, actionLine, 5);
    expectOne(action("set X = X[1]"), ErrorKind::wrongKeys, actionLine, 13);
    // unit_type("") means every type only where a parameter says so; it is never a key.
    expectOne(action("set DepositAmount[unit_type(\"\")] = 5"), ErrorKind::everyTypeNotAllowed, actionLine, 23);
    expectOne("etg 1\ninitial DepositAmount[unit_type(\"\")] = 5\n", ErrorKind::everyTypeNotAllowed, 2, 23);
    expectClean(action("oil.set_income(unit_type(\"\"), 5)"));
    expectClean(action("oil.show_income(unit_type(\"\"), label(\"MAP:A\"))"));
    expectOne(action("if unit_type(\"\") == unit_type(\"A\") {\n    }"), ErrorKind::everyTypeNotAllowed, actionLine, 8);
}

TEST_CASE("end triggers: event responses", "[end_triggers]") {
    const std::string uses = "    if unit.is_structure(event.unit()) {\n    }\n";
    expectClean(set("", "    unit.dies()\n", "", uses));
    expectOne(set("", "    time.every(5)\n", "", uses), ErrorKind::missingEventResponse, 8, 26);
    // Every enabled event must give it.
    expectOne(set("", "    unit.dies()\n    map.init()\n", "", uses), ErrorKind::missingEventResponse, 9, 26);
    expectClean(set("", "    unit.dies()\n    - map.init()\n", "", uses));
    // All disabled: the trigger never runs; its events decide.
    expectClean(set("", "    - unit.dies()\n", "", uses));
    expectOne(set("", "", "", uses), ErrorKind::missingEventResponse, 7, 26);
    const std::vector<Error> two = errorsOf(set("", "    map.init()\n", "    event.killer() == event.unit()\n", ""));
    REQUIRE(two.size() == 2);
    CHECK(two[0].kind == ErrorKind::missingEventResponse);
    CHECK(two[0].span.line == 8);
    CHECK(two[0].span.column == 5);
    CHECK(two[1].span.column == 23);
    // Not in a variable's initial value either (and not a constant).
    expectKind("etg 1\nvariable boolean B = unit.is_structure(event.unit())\n", ErrorKind::missingEventResponse);
}

TEST_CASE("end triggers: constant overflow and division by zero", "[end_triggers]") {
    expectOne(action("set X = 2147483647 + 1"), ErrorKind::overflow, actionLine, 13);
    expectOne(action("set X = 1000000 * 1000000"), ErrorKind::overflow, actionLine, 13);
    expectOne(action("set X = -2147483648 - 1"), ErrorKind::overflow, actionLine, 13);
    expectOne(action("set X = -(-2147483648)"), ErrorKind::overflow, actionLine, 13);
    expectOne(action("set X = -2147483648 / -1"), ErrorKind::overflow, actionLine, 13);
    expectOne(action("set X = -2147483648 % -1"), ErrorKind::overflow, actionLine, 13);
    expectOne(action("set X = X / 0"), ErrorKind::divisionByZero, actionLine, 13);
    expectOne(action("set X = X % (2 - 2)"), ErrorKind::divisionByZero, actionLine, 13);
    expectOne(action("set X = min(1, 0) / max(-5, 0)"), ErrorKind::divisionByZero, actionLine, 13);
    // Inside a larger expression the error points at the operation that fails.
    expectOne(action("set X = X + (65536 * 65536)"), ErrorKind::overflow, actionLine, 18);
    // The message is the runtime's.
    const std::vector<Error> errors = errorsOf(action("set X = 1000000 * 1000000"));
    REQUIRE(errors.size() == 1);
    CHECK(errors[0].message == "integer overflow in 1000000 * 1000000");
    CHECK(errors[0].trigger == std::size_t(0));
    // A failing constant is an error even where a short circuit would skip it.
    expectOne(action("if false and 1 / 0 == 0 {\n    }"), ErrorKind::divisionByZero, actionLine, 18);
    // Wrapping operators wrap; values that are not constant are left to the runtime.
    expectClean(action("set X = 2147483647 &+ 1"));
    expectClean(action("set X = -2147483648 &- 1"));
    expectClean(action("set X = 1000000 &* 1000000"));
    expectClean(action("set X = X * 1000000"));
    expectClean(action("set X = X / -1"));
    // A folded wrap is the value the range check sees: 2147483647 &+ 2 is -2147483647.
    expectOne(action("oil.set_income(unit_type(\"\"), 2147483647 &+ 2)"), ErrorKind::outOfRange, actionLine, 35);
}

TEST_CASE("end triggers: read-only variables and games", "[end_triggers]") {
    // A table of its own: an event only Zero Hour has, a read-only predefined variable.
    static constexpr std::array<FunctionInfo, 3> functions{
        FunctionInfo{.id = "tick",
                     .kind = FunctionKind::event,
                     .category = "Time",
                     .name = "Tick",
                     .phrase = "Tick",
                     .games = GameSet::zeroHour},
        FunctionInfo{.id = "start",
                     .kind = FunctionKind::event,
                     .category = "Time",
                     .name = "Start",
                     .phrase = "Start"},
        FunctionInfo{.id = "noop",
                     .kind = FunctionKind::action,
                     .category = "Misc",
                     .name = "Nothing",
                     .phrase = "Nothing"},
    };
    static constexpr std::array<PredefinedVariableInfo, 1> variables{
        PredefinedVariableInfo{.name = "Frame",
                               .type = ValueType::integer,
                               .writable = false,
                               .games = GameSet::generals},
    };
    static constexpr FunctionTable table{functions, variables};
    const auto text = [](std::string_view event, std::string_view action) {
        return "etg 1\ntrigger \"T\" {\n  events {\n    " + std::string(event) + "\n  }\n  actions {\n    " +
               std::string(action) + "\n  }\n}\n";
    };
    expectClean(text("tick()", "noop()"), CheckOptions{Game::zeroHour, nullptr, &table});
    expectOne(text("tick()", "noop()"), ErrorKind::notInGame, 4, 5, CheckOptions{Game::generals, nullptr, &table});
    expectOne(text("start()", "set Frame = 1"),
              ErrorKind::readOnly,
              7,
              5,
              CheckOptions{Game::generals, nullptr, &table});
    const std::vector<Error> both =
        errorsOf(text("tick()", "set Frame = 1"), CheckOptions{Game::zeroHour, nullptr, &table});
    INFO(describe(both));
    CHECK(both.size() == 2);
    // The other table's names are not this one's.
    CHECK(std::holds_alternative<Error>(parseFile(text("unit.dies()", "noop()"), table)));
}

TEST_CASE("end triggers: arithmetic", "[end_triggers]") {
    constexpr std::int32_t max = INT32_MAX, min = INT32_MIN;
    struct Case {
        BinaryOp op;
        std::int32_t a, b, value;
        std::optional<ArithmeticError> error;
    };
    constexpr auto overflow = ArithmeticError::overflow;
    constexpr auto zero = ArithmeticError::divisionByZero;
    const Case cases[] = {
        {BinaryOp::add, 2, 3, 5, std::nullopt},
        {BinaryOp::add, max, 1, 0, overflow},
        {BinaryOp::add, min, -1, 0, overflow},
        {BinaryOp::sub, min, 1, 0, overflow},
        {BinaryOp::sub, 0, min, 0, overflow},
        {BinaryOp::sub, -1, max, min, std::nullopt},
        {BinaryOp::mul, 46341, 46341, 0, overflow},
        {BinaryOp::mul, 46340, 46340, 2147395600, std::nullopt},
        {BinaryOp::mul, min, -1, 0, overflow},
        {BinaryOp::mul, -65536, 32768, min, std::nullopt},
        {BinaryOp::wrappingAdd, max, 1, min, std::nullopt},
        {BinaryOp::wrappingSub, min, 1, max, std::nullopt},
        {BinaryOp::wrappingMul, 65536, 65536, 0, std::nullopt},
        {BinaryOp::wrappingMul, max, 2, -2, std::nullopt},
        {BinaryOp::wrappingMul, min, -1, min, std::nullopt},
        {BinaryOp::div, 7, 2, 3, std::nullopt},
        {BinaryOp::div, -7, 2, -3, std::nullopt},
        {BinaryOp::div, 7, -2, -3, std::nullopt},
        {BinaryOp::div, 1, 0, 0, zero},
        {BinaryOp::div, min, -1, 0, overflow},
        {BinaryOp::div, min, 1, min, std::nullopt},
        {BinaryOp::mod, 7, 3, 1, std::nullopt},
        {BinaryOp::mod, -7, 3, -1, std::nullopt},
        {BinaryOp::mod, 7, -3, 1, std::nullopt},
        {BinaryOp::mod, 5, 0, 0, zero},
        {BinaryOp::mod, min, -1, 0, overflow},
        {BinaryOp::mod, 5, -1, 0, std::nullopt},
    };
    for (const Case& c: cases) {
        INFO(operatorText(c.op) << " " << c.a << " " << c.b);
        const ArithmeticResult result = arithmetic(c.op, c.a, c.b);
        CHECK(result.error == c.error);
        if (!c.error) {
            CHECK(result.value == c.value);
        }
    }
    CHECK(negate(min).error == overflow);
    CHECK(negate(max).value == -max);
    static_assert(arithmetic(BinaryOp::wrappingAdd, INT32_MAX, 1).value == INT32_MIN);
}

TEST_CASE("end triggers: the function table", "[end_triggers]") {
    const FunctionTable& table = functionTable();
    // The Hormuz set (13) and nothing else: no Kharg functions, no per-player income.
    std::set<std::string_view> ids;
    for (const FunctionInfo& function: table.functions) {
        CHECK(ids.insert(function.id).second);
        CHECK_FALSE(function.category.empty());
        CHECK_FALSE(function.name.empty());
        CHECK_FALSE(function.phrase.empty());
        CHECK_FALSE(function.hint.empty());
        // Every parameter has a slot in the phrase, and a default that parses.
        for (std::size_t i = 0; i < function.parameters.size(); ++i) {
            CHECK(function.phrase.find("{" + std::to_string(i) + "}") != std::string_view::npos);
            CHECK(std::holds_alternative<Expression>(parseExpression(function.parameters[i].defaultText)));
        }
    }
    CHECK(ids == std::set<std::string_view>{"map.init",
                                            "time.every",
                                            "unit.dies",
                                            "area",
                                            "area.contains",
                                            "unit.is_structure",
                                            "event.unit",
                                            "event.killer",
                                            "start_player",
                                            "player",
                                            "unit_type",
                                            "min",
                                            "max",
                                            "clamp",
                                            "label",
                                            "trigger",
                                            "oil.set_income",
                                            "oil.show_income",
                                            "oil.hide_income",
                                            "message.all",
                                            "trigger.enable"});
    const PredefinedVariableInfo* deposit = table.findVariable("DepositAmount");
    REQUIRE(deposit);
    CHECK(deposit->type == ValueType::integer);
    REQUIRE(deposit->keys.size() == 1);
    CHECK(deposit->keys[0] == ValueType::unitType);
    REQUIRE(deposit->range);
    CHECK(deposit->range->min == 0);
    CHECK(deposit->range->max == 100000);
    CHECK(deposit->writable);
    CHECK(table.variables.size() == 1);
    CHECK(table[*table.find("unit.dies")].provides == (Responses::unit | Responses::killer));
    CHECK(table[*table.find("start_player")].constant);
    CHECK_FALSE(table[*table.find("event.unit")].constant);
    for (const char* name: {"integer", "boolean", "player", "unit", "unit_type", "area", "text", "trigger"}) {
        const auto type = typeFromName(name);
        REQUIRE(type);
        CHECK(std::string_view(typeName(*type)) == name);
    }
}
