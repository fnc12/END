// The EndTriggers checker: the Hormuz set compiles, and every compile error kind (names, types,
// kinds of lines, constants and ranges, event responses, games, constant overflow and division by
// zero) with where it points; commented-out lines are not checked; the trap and wrap arithmetic
// itself; the function table; the object events and the engine's enumerations (KindOf,
// ObjectStatus, DeathType) with their "?" help.
#include "end_triggers_fixtures.h"

#include "end_map/slot_rule_values.h"
#include "end_triggers/arithmetic.h"
#include "end_triggers/checker.h"
#include "end_triggers/death_type_names.h"
#include "end_triggers/difficulty_names.h"
#include "end_triggers/expression_helpers.h"
#include "end_triggers/kind_of_names.h"
#include "end_triggers/object_status_names.h"
#include "end_triggers/radar_event_type_names.h"
#include "end_triggers/parser.h"
#include "end_triggers/value_type_help.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

using namespace etg;
using namespace end_triggers_tests;

namespace {
    const Checker checker;

    Spanned<TriggerMap> parsed(std::string_view text, const FunctionTable& functionTable = builtInFunctionTable()) {
        auto parseResult = Parser(functionTable).parseTriggerMap(text);
        if (const auto* error = std::get_if<Error>(&parseResult)) {
            FAIL(error->describe());
        }
        return std::move(std::get<Spanned<TriggerMap>>(parseResult));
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
            return name == "Center" || name == "Oil NW" || name == "Oil SE" || name == "Supplies SW" ||
                   name == "Supplies NE";
        }

        bool hasObjectType(std::string_view name) const override {
            return name == "TechOilDerrick";
        }

        bool hasLabel(std::string_view label) const override {
            return label == "MAP:HormuzOilIncome" || label == "MAP:HormuzCrisis";
        }
    };

    const HormuzNames hormuzNames;

    // The names of a map with one placed object named "Creature".
    class CreatureNames : public MapNames {
      public:
        bool hasObjectName(std::string_view name) const override {
            return name == "Creature";
        }
    };

    const CreatureNames creatureNames;

    // The names of a map with one placed object named "Creature" and one waypoint named "Home".
    class CreatureHomeNames : public CreatureNames {
      public:
        bool hasWaypointName(std::string_view name) const override {
            return name == "Home";
        }
    };

    const CreatureHomeNames creatureHomeNames;

    // The same text in format version 2 (its first line "etg 1" becomes "etg 2").
    std::string formatTwo(std::string text) {
        REQUIRE(text.rfind("etg 1\n", 0) == 0);
        text.replace(0, 5, "etg 2");
        return text;
    }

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

    std::vector<Error> errorsOf(std::string_view text, const CheckOptions& checkOptions = {}) {
        const FunctionTable* functionTable = checkOptions.functionTable;
        if (!functionTable) {
            functionTable = &builtInFunctionTable();
        }
        return checker.check(parsed(text, *functionTable).node, checkOptions);
    }

    // Exactly one error, of this kind, at this line and column.
    void expectOne(std::string_view text,
                   ErrorKind errorKind,
                   std::uint32_t line,
                   std::uint32_t column,
                   const CheckOptions& checkOptions = {}) {
        INFO(text);
        const std::vector<Error> errors = errorsOf(text, checkOptions);
        INFO(describe(errors));
        REQUIRE(errors.size() == 1);
        CHECK(errors.at(0).errorKind == errorKind);
        CHECK(errors.at(0).sourceSpan.line == line);
        CHECK(errors.at(0).sourceSpan.column == column);
        CHECK_FALSE(errors.at(0).message.empty());
    }

    void expectKind(std::string_view text, ErrorKind errorKind, const CheckOptions& checkOptions = {}) {
        INFO(text);
        const std::vector<Error> errors = errorsOf(text, checkOptions);
        INFO(describe(errors));
        CHECK(std::any_of(errors.begin(), errors.end(), [errorKind](const Error& error) {
            return error.errorKind == errorKind;
        }));
    }

    void expectClean(std::string_view text, const CheckOptions& checkOptions = {}) {
        INFO(text);
        const std::vector<Error> errors = errorsOf(text, checkOptions);
        INFO(describe(errors));
        CHECK(errors.empty());
    }

    // set("variable integer X = 0\n\n", events, "", "    <action>\n"): the action is on line 10,
    // its text from column 5.
    std::string action(std::string_view line, std::string_view variables = "variable integer X = 0\n\n") {
        return set(variables, "    time.every(5)\n", "", "    " + std::string(line) + "\n");
    }

    constexpr std::uint32_t actionLine = 10;  // with the variables line and the blank after it
}

TEST_CASE("end triggers: the Hormuz tension set checks clean", "[end_triggers]") {
    const std::string hormuzText = hormuzTension();
    const Spanned<TriggerMap> spannedTriggerMap = parsed(hormuzText);
    const TriggerMap& triggerMap = spannedTriggerMap.node;
    const CheckOptions checkOptions{Game::zeroHour, &hormuzNames};
    const std::vector<Error> errors = checker.check(triggerMap, checkOptions);
    INFO(describe(errors));
    CHECK(errors.empty());
    // The same set for the base game: every function of the set exists in both games.
    CHECK(checker.check(triggerMap, CheckOptions{Game::generals, &hormuzNames}).empty());
    // The design's example too (with every name accepted).
    CHECK(checker.check(parsed(designExample).node).empty());

    // A map without the middle area: an unknown name, pointed at in its triggers.
    class NoStrait : public HormuzNames {
      public:
        bool hasArea(std::string_view name) const override {
            return name != "Center" && HormuzNames::hasArea(name);
        }
    };

    const NoStrait noStrait;
    const std::vector<Error> missing = checker.check(triggerMap, CheckOptions{Game::zeroHour, &noStrait});
    INFO(describe(missing));
    REQUIRE(missing.size() == 3);
    for (const Error& error: missing) {
        CHECK(error.errorKind == ErrorKind::unknownName);
        CHECK(error.message == "no area 'Center'");
    }
    CHECK(missing.at(0).triggerIndex == std::size_t(1));
    CHECK(missing.at(0).sourceSpan.line == 34);
    CHECK(missing.at(0).sourceSpan.column == 24);
    CHECK(missing.at(1).triggerIndex == std::size_t(2));
    CHECK(missing.at(1).sourceSpan.line == 56);
    CHECK(missing.at(1).sourceSpan.column == 24);
    CHECK(missing.at(2).triggerIndex == std::size_t(3));
    CHECK(missing.at(2).sourceSpan.line == 80);
    CHECK(missing.at(2).sourceSpan.column == 24);

    // A tree built in code has no positions: the same error, at position 0.
    const auto functionId = [](std::string_view id) {
        return *builtInFunctionTable().findFunction(id);
    };
    Trigger trigger;
    trigger.name = "Built";
    trigger.events.emplace_back(Spanned<Event>{{}, Event{Call{functionId("object.did_die"), {}}}});
    std::vector<Expression> areaArguments;
    areaArguments.push_back(textLiteral("Strait"));
    std::vector<Expression> containsArguments;
    containsArguments.push_back(call(functionId("area"), std::move(areaArguments)));
    containsArguments.push_back(call(functionId("event.object")));
    trigger.conditions.emplace_back(
        Spanned<Condition>{{}, Condition{call(functionId("area.contains"), std::move(containsArguments))}});
    TriggerMap built;
    built.triggers.emplace_back(Spanned<Trigger>{{}, std::move(trigger)});
    const std::vector<Error> unplaced = checker.check(built, CheckOptions{Game::zeroHour, &noStrait});
    INFO(describe(unplaced));
    REQUIRE(unplaced.size() == 1);
    CHECK(unplaced.at(0).errorKind == ErrorKind::unknownName);
    CHECK(unplaced.at(0).triggerIndex == std::size_t(0));
    CHECK(unplaced.at(0).sourceSpan == SourceSpan{});
}

TEST_CASE("end triggers: commented-out lines are comments", "[end_triggers]") {
    // Not checked: a comment says nothing to the game.
    expectClean(action("// set Nope = true"));
    expectClean(set("", "    // explode()\n    time.every(5)\n", "    // 1 + true\n", "    // if 5 {\n"));
    // Comments do not move the positions of the lines around them.
    expectOne(set("variable integer X = 0\n", "    // note\n    time.every(5)\n", "    // note\n    X + 1\n", ""),
              ErrorKind::typeMismatch,
              11,
              5);
    expectOne(action("if true {\n      // note\n      set X = true\n    }"),
              ErrorKind::typeMismatch,
              actionLine + 2,
              15);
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
    expectOne(action("oil.hide_income(object_type(label(\"MAP:X\")))"), ErrorKind::notConstant, actionLine, 33);

    const CheckOptions hormuzCheckOptions{Game::zeroHour, &hormuzNames};
    expectOne(action("message.all(label(\"MAP:Nope\"))"), ErrorKind::unknownName, actionLine, 23, hormuzCheckOptions);
    expectOne(action("oil.hide_income(object_type(\"Tank\"))"),
              ErrorKind::unknownName,
              actionLine,
              33,
              hormuzCheckOptions);

    // Trees built in code can hold names the text form cannot carry.
    TriggerMap built;
    built.variables.emplace_back(
        Spanned<Variable>{{}, Variable{"two words", ValueType::integer, Spanned<Expression>{{}, integerLiteral(0)}}});
    built.variables.emplace_back(
        Spanned<Variable>{{}, Variable{"if", ValueType::integer, Spanned<Expression>{{}, integerLiteral(0)}}});
    const std::vector<Error> errors = checker.check(built);
    REQUIRE(errors.size() == 2);
    CHECK(errors.at(0).errorKind == ErrorKind::invalidName);
    CHECK(errors.at(1).errorKind == ErrorKind::invalidName);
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
    expectOne(action("oil.set_income(object_type(\"A\"), \"100\")"), ErrorKind::typeMismatch, actionLine, 38);
    expectOne(action("set X = min(1)"), ErrorKind::wrongArgumentCount, actionLine, 13);
    expectOne(action("oil.hide_income()"), ErrorKind::wrongArgumentCount, actionLine, 5);
    // An error below is reported once, not again by every node above it.
    expectOne(action("set X = 1 + (2 * (true - 3))"), ErrorKind::typeMismatch, actionLine, 23);

    // Variables of format version 1: integer, boolean, player.
    expectClean("etg 1\nvariable integer A = -5\nvariable boolean B = not true\nvariable player P = start_player(1)\n");
    expectOne("etg 1\nvariable object U = event.object()\n", ErrorKind::notAVariableType, 2, 1);
    expectOne("etg 1\nvariable area R = area(\"A\")\n", ErrorKind::notAVariableType, 2, 1);
    expectOne("etg 1\nvariable boolean B = 1\n", ErrorKind::typeMismatch, 2, 22);
}

TEST_CASE("end triggers: kinds of lines", "[end_triggers]") {
    expectOne(set("", "    message.all(\"a\")\n", "", ""), ErrorKind::wrongKind, 5, 5);
    expectOne(set("", "    min(1, 2)\n", "", ""), ErrorKind::wrongKind, 5, 5);
    expectOne(action("object.did_die()"), ErrorKind::wrongKind, actionLine, 5);
    expectOne(action("area(\"A\")"), ErrorKind::wrongKind, actionLine, 5);
    expectOne(action("set X = time.every(5)"), ErrorKind::wrongKind, actionLine, 13);
    expectOne(action("if oil.hide_income(object_type(\"\")) {\n    }"), ErrorKind::wrongKind, actionLine, 8);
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
    expectOne(action("set DepositAmount[object_type(\"TechOilDerrick\")] = 100001"),
              ErrorKind::outOfRange,
              actionLine,
              56);
    expectOne(action("set DepositAmount[object_type(\"A\")] = min(200000, 100001)"),
              ErrorKind::outOfRange,
              actionLine,
              43);
    expectOne(action("oil.set_income(object_type(\"\"), -1)"), ErrorKind::outOfRange, actionLine, 37);
    expectClean(action("set DepositAmount[object_type(\"A\")] = X * 1000"));
    expectClean(action("oil.set_income(object_type(\"\"), 100000)"));
    // A predefined variable's initial value: a constant, in range, once per key.
    expectClean(
        "etg 1\ninitial DepositAmount[object_type(\"A\")] = 150\ninitial DepositAmount[object_type(\"B\")] = 150\n");
    expectOne("etg 1\ninitial DepositAmount[object_type(\"A\")] = -1\n", ErrorKind::outOfRange, 2, 43);
    expectOne("etg 1\nvariable integer V = 1\ninitial DepositAmount[object_type(\"A\")] = V\n",
              ErrorKind::notConstant,
              3,
              43);
    expectOne("etg 1\ninitial DepositAmount[object_type(\"A\")] = 1\ninitial DepositAmount[object_type(\"A\")] = 2\n",
              ErrorKind::duplicateName,
              3,
              1);
    expectOne("etg 1\nvariable integer V = 0\ninitial V = 1\n", ErrorKind::unknownVariable, 3, 1);
}

TEST_CASE("end triggers: keys and every type", "[end_triggers]") {
    expectOne(action("set DepositAmount = 5"), ErrorKind::wrongKeys, actionLine, 5);
    expectOne(action("set X = DepositAmount[object_type(\"A\"), 1]"), ErrorKind::wrongKeys, actionLine, 13);
    expectOne(action("set X = DepositAmount[1]"), ErrorKind::wrongKeys, actionLine, 27);
    expectOne(action("set X[1] = 5"), ErrorKind::wrongKeys, actionLine, 5);
    expectOne(action("set X = X[1]"), ErrorKind::wrongKeys, actionLine, 13);
    // object_type("") means every type only where a parameter says so; it is never a key.
    expectOne(action("set DepositAmount[object_type(\"\")] = 5"), ErrorKind::everyTypeNotAllowed, actionLine, 23);
    expectOne("etg 1\ninitial DepositAmount[object_type(\"\")] = 5\n", ErrorKind::everyTypeNotAllowed, 2, 23);
    expectClean(action("oil.set_income(object_type(\"\"), 5)"));
    expectClean(action("oil.show_income(object_type(\"\"), label(\"MAP:A\"))"));
    expectOne(action("if object_type(\"\") == object_type(\"A\") {\n    }"),
              ErrorKind::everyTypeNotAllowed,
              actionLine,
              8);
}

TEST_CASE("end triggers: event responses", "[end_triggers]") {
    const std::string uses = "    if object.is_structure(event.object()) {\n    }\n";
    expectClean(set("", "    object.did_die()\n", "", uses));
    expectOne(set("", "    time.every(5)\n", "", uses), ErrorKind::missingEventResponse, 8, 28);
    // Every event must give it; a commented-out event is a comment, not an event.
    expectOne(set("", "    object.did_die()\n    map.init()\n", "", uses), ErrorKind::missingEventResponse, 9, 28);
    expectClean(set("", "    object.did_die()\n    // map.init()\n", "", uses));
    // No events: nothing gives it.
    expectOne(set("", "    // object.did_die()\n", "", uses), ErrorKind::missingEventResponse, 8, 28);
    expectOne(set("", "", "", uses), ErrorKind::missingEventResponse, 7, 28);
    const std::vector<Error> two = errorsOf(set("", "    map.init()\n", "    event.killer() == event.object()\n", ""));
    REQUIRE(two.size() == 2);
    CHECK(two.at(0).errorKind == ErrorKind::missingEventResponse);
    CHECK(two.at(0).sourceSpan.line == 8);
    CHECK(two.at(0).sourceSpan.column == 5);
    CHECK(two.at(1).sourceSpan.column == 23);
    // Not in a variable's initial value either (and not a constant).
    expectKind("etg 1\nvariable boolean B = object.is_structure(event.object())\n", ErrorKind::missingEventResponse);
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
    CHECK(errors.at(0).message == "integer overflow in 1000000 * 1000000");
    CHECK(errors.at(0).triggerIndex == std::size_t(0));
    // A failing constant is an error even where a short circuit would skip it.
    expectOne(action("if false and 1 / 0 == 0 {\n    }"), ErrorKind::divisionByZero, actionLine, 18);
    // Wrapping operators wrap; values that are not constant are left to the runtime.
    expectClean(action("set X = 2147483647 &+ 1"));
    expectClean(action("set X = -2147483648 &- 1"));
    expectClean(action("set X = 1000000 &* 1000000"));
    expectClean(action("set X = X * 1000000"));
    expectClean(action("set X = X / -1"));
    // A folded wrap is the value the range check sees: 2147483647 &+ 2 is -2147483647.
    expectOne(action("oil.set_income(object_type(\"\"), 2147483647 &+ 2)"), ErrorKind::outOfRange, actionLine, 37);
}

TEST_CASE("end triggers: read-only variables and games", "[end_triggers]") {
    // A table of its own: an event only Zero Hour has, a read-only predefined variable.
    static constexpr std::array<FunctionEntry, 3> functionEntries{
        FunctionEntry{.id = "tick",
                      .functionKind = FunctionKind::event,
                      .category = "Time",
                      .name = "Tick",
                      .phrase = "Tick",
                      .gameSet = GameSet::zeroHour},
        FunctionEntry{.id = "start",
                      .functionKind = FunctionKind::event,
                      .category = "Time",
                      .name = "Start",
                      .phrase = "Start"},
        FunctionEntry{.id = "noop",
                      .functionKind = FunctionKind::action,
                      .category = "Misc",
                      .name = "Nothing",
                      .phrase = "Nothing"},
    };
    static constexpr std::array<PredefinedVariableEntry, 1> predefinedVariableEntries{
        PredefinedVariableEntry{.name = "Frame",
                                .valueType = ValueType::integer,
                                .writable = false,
                                .gameSet = GameSet::generals},
    };
    static constexpr FunctionTable functionTable{functionEntries, predefinedVariableEntries};
    const auto text = [](std::string_view event, std::string_view action) {
        return "etg 1\ntrigger \"T\" {\n  events {\n    " + std::string(event) + "\n  }\n  actions {\n    " +
               std::string(action) + "\n  }\n}\n";
    };
    expectClean(text("tick()", "noop()"), CheckOptions{Game::zeroHour, nullptr, &functionTable});
    expectOne(text("tick()", "noop()"),
              ErrorKind::notInGame,
              4,
              5,
              CheckOptions{Game::generals, nullptr, &functionTable});
    expectOne(text("start()", "set Frame = 1"),
              ErrorKind::readOnly,
              7,
              5,
              CheckOptions{Game::generals, nullptr, &functionTable});
    const std::vector<Error> both =
        errorsOf(text("tick()", "set Frame = 1"), CheckOptions{Game::zeroHour, nullptr, &functionTable});
    INFO(describe(both));
    CHECK(both.size() == 2);
    // The other table's names are not this one's.
    CHECK(std::holds_alternative<Error>(Parser(functionTable).parseTriggerMap(text("object.did_die()", "noop()"))));
}

TEST_CASE("end triggers: arithmetic", "[end_triggers]") {
    constexpr std::int32_t largest = INT32_MAX;
    constexpr std::int32_t smallest = INT32_MIN;
    struct Case {
        BinaryOperator binaryOperator;
        std::int32_t leftValue;
        std::int32_t rightValue;
        std::int32_t value;
        std::optional<ArithmeticError> arithmeticError;
    };

    constexpr auto overflow = ArithmeticError::overflow;
    constexpr auto byZero = ArithmeticError::divisionByZero;
    const Case cases[] = {
        {BinaryOperator::add, 2, 3, 5, std::nullopt},
        {BinaryOperator::add, largest, 1, 0, overflow},
        {BinaryOperator::add, smallest, -1, 0, overflow},
        {BinaryOperator::subtract, smallest, 1, 0, overflow},
        {BinaryOperator::subtract, 0, smallest, 0, overflow},
        {BinaryOperator::subtract, -1, largest, smallest, std::nullopt},
        {BinaryOperator::multiply, 46341, 46341, 0, overflow},
        {BinaryOperator::multiply, 46340, 46340, 2147395600, std::nullopt},
        {BinaryOperator::multiply, smallest, -1, 0, overflow},
        {BinaryOperator::multiply, -65536, 32768, smallest, std::nullopt},
        {BinaryOperator::wrappingAdd, largest, 1, smallest, std::nullopt},
        {BinaryOperator::wrappingSubtract, smallest, 1, largest, std::nullopt},
        {BinaryOperator::wrappingMultiply, 65536, 65536, 0, std::nullopt},
        {BinaryOperator::wrappingMultiply, largest, 2, -2, std::nullopt},
        {BinaryOperator::wrappingMultiply, smallest, -1, smallest, std::nullopt},
        {BinaryOperator::divide, 7, 2, 3, std::nullopt},
        {BinaryOperator::divide, -7, 2, -3, std::nullopt},
        {BinaryOperator::divide, 7, -2, -3, std::nullopt},
        {BinaryOperator::divide, 1, 0, 0, byZero},
        {BinaryOperator::divide, smallest, -1, 0, overflow},
        {BinaryOperator::divide, smallest, 1, smallest, std::nullopt},
        {BinaryOperator::remainder, 7, 3, 1, std::nullopt},
        {BinaryOperator::remainder, -7, 3, -1, std::nullopt},
        {BinaryOperator::remainder, 7, -3, 1, std::nullopt},
        {BinaryOperator::remainder, 5, 0, 0, byZero},
        {BinaryOperator::remainder, smallest, -1, 0, overflow},
        {BinaryOperator::remainder, 5, -1, 0, std::nullopt},
    };
    const Arithmetic arithmetic;
    for (const Case& testCase: cases) {
        INFO(operatorText(testCase.binaryOperator) << " " << testCase.leftValue << " " << testCase.rightValue);
        const ArithmeticResult result =
            arithmetic.apply(testCase.binaryOperator, testCase.leftValue, testCase.rightValue);
        CHECK(result.arithmeticError == testCase.arithmeticError);
        if (!testCase.arithmeticError) {
            CHECK(result.value == testCase.value);
        }
    }
    CHECK(arithmetic.negate(smallest).arithmeticError == overflow);
    CHECK(arithmetic.negate(largest).value == -largest);
    static_assert(Arithmetic{}.apply(BinaryOperator::wrappingAdd, INT32_MAX, 1).value == INT32_MIN);
}

TEST_CASE("end triggers: the function table", "[end_triggers]") {
    const FunctionTable& functionTable = builtInFunctionTable();
    const Parser parser;
    // The Hormuz set (13) and nothing else: no Kharg functions, no per-player income.
    std::set<std::string_view> ids;
    for (const FunctionEntry& functionEntry: functionTable.functions()) {
        CHECK(ids.insert(functionEntry.id).second);
        CHECK_FALSE(functionEntry.category.empty());
        CHECK_FALSE(functionEntry.name.empty());
        CHECK_FALSE(functionEntry.phrase.empty());
        CHECK_FALSE(functionEntry.hint.empty());
        // Every parameter has a slot in the phrase, and a default that parses.
        std::size_t index = 0;
        for (const Parameter& parameter: functionEntry.parameters) {
            CHECK(functionEntry.phrase.find("{" + std::to_string(index) + "}") != std::string_view::npos);
            CHECK(std::holds_alternative<Spanned<Expression>>(parser.parseExpression(parameter.defaultText)));
            ++index;
        }
    }
    CHECK(ids == std::set<std::string_view>{"map.init",
                                            "time.every",
                                            "object.did_die",
                                            "area",
                                            "area.contains",
                                            "object.is_structure",
                                            "event.object",
                                            "event.killer",
                                            "start_player",
                                            "player",
                                            "object_type",
                                            "min",
                                            "max",
                                            "clamp",
                                            "label",
                                            "trigger",
                                            "oil.set_income",
                                            "oil.show_income",
                                            "oil.hide_income",
                                            "message.all",
                                            "trigger.enable",
                                            "object.will_destroy",
                                            "object.did_destroy",
                                            "object.is_kind_of",
                                            "object.test_status",
                                            "event.death_type",
                                            "event.kill_scored",
                                            "kind_of",
                                            "object_status",
                                            "death_type",
                                            "radar.create_event",
                                            "radar_event_type",
                                            "object.controlling_player",
                                            "player.is_playable_side",
                                            "object.did_take_damage",
                                            "event.attacker",
                                            "event.attacking_player",
                                            "no_object",
                                            "object_named",
                                            "no_position",
                                            "waypoint",
                                            "object.position",
                                            "distance",
                                            "object.create",
                                            "player.defeat",
                                            "object.attack",
                                            "object.stop",
                                            "object.move_to",

                                            "side",
                                            "player.side",
                                            "difficulty",
                                            "player.difficulty",
                                            "player.are_allies",
                                            "object.attack_move_to",
                                            "object.attack_move_path",
                                            "fixed",
                                            "wait",
                                            "object.did_finish_fight",
                                            "object.facing_angle",
                                            "object.current_waypoint",
                                            "math.deg_to_rad",
                                            "math.rad_to_deg",
                                            "sound.play",
                                            "sound.play_for",
                                            "sound.play_at",
                                            "music.play",
                                            "music.restore",
                                            "camera.move_to",
                                            "player.did_gain_level",
                                            "event.player",
                                            "player.level",
                                            "object.set_max_health",
                                            "object.set_damage_bonus",
                                            "player.add_money",
                                            "player.money",
                                            "player.set_cash_bounty",
                                            "object.did_buy_item",
                                            "object.item_charges",
                                            "player.take_inventory",
                                            "player.give_inventory",
                                            "object.select"});
    const PredefinedVariableEntry* deposit = functionTable.findPredefinedVariable("DepositAmount");
    REQUIRE(deposit);
    CHECK(deposit->valueType == ValueType::integer);
    REQUIRE(deposit->keyValueTypes.size() == 1);
    CHECK(deposit->keyValueTypes.front() == ValueType::objectType);
    REQUIRE(deposit->range);
    CHECK(deposit->range->minimum == 0);
    CHECK(deposit->range->maximum == 100000);
    CHECK(deposit->writable);
    CHECK(functionTable.predefinedVariables().size() == 1);
    CHECK(functionTable.at(*functionTable.findFunction("object.did_die")).providedResponses ==
          (Responses::object | Responses::killer | Responses::deathType | Responses::killScored));
    CHECK(functionTable.at(*functionTable.findFunction("object.will_destroy")).providedResponses == Responses::object);
    CHECK(functionTable.at(*functionTable.findFunction("object.did_destroy")).providedResponses == Responses::object);
    CHECK(functionTable.at(*functionTable.findFunction("object.did_finish_fight")).providedResponses ==
          Responses::object);
    CHECK(functionTable.at(*functionTable.findFunction("object.did_take_damage")).providedResponses ==
          (Responses::object | Responses::attacker | Responses::attackingPlayer));
    CHECK(functionTable.at(*functionTable.findFunction("player.did_gain_level")).providedResponses ==
          Responses::player);
    CHECK(functionTable.at(*functionTable.findFunction("event.player")).neededResponses == Responses::player);
    CHECK(functionTable.at(*functionTable.findFunction("event.player")).builtin == Builtin::eventPlayer);
    CHECK(functionTable.at(*functionTable.findFunction("player.level")).returnValueType == ValueType::integer);
    const FunctionEntry& setMaxHealth = functionTable.at(*functionTable.findFunction("object.set_max_health"));
    REQUIRE(setMaxHealth.parameters.size() == 2);
    REQUIRE(setMaxHealth.parameters[1].range);
    CHECK(setMaxHealth.parameters[1].range->minimum == 1);
    CHECK(setMaxHealth.parameters[1].range->maximum == 1000000);
    const FunctionEntry& setDamageBonus = functionTable.at(*functionTable.findFunction("object.set_damage_bonus"));
    REQUIRE(setDamageBonus.parameters.size() == 2);
    REQUIRE(setDamageBonus.parameters[1].range);
    CHECK(setDamageBonus.parameters[1].range->minimum == -100);
    CHECK(setDamageBonus.parameters[1].range->maximum == 10000);
    const FunctionEntry& addMoney = functionTable.at(*functionTable.findFunction("player.add_money"));
    CHECK(addMoney.functionKind == FunctionKind::action);
    REQUIRE(addMoney.parameters.size() == 2);
    CHECK(addMoney.parameters[0].valueType == ValueType::player);
    REQUIRE(addMoney.parameters[1].range);
    CHECK(addMoney.parameters[1].range->minimum == -1000000);
    CHECK(addMoney.parameters[1].range->maximum == 1000000);
    CHECK(functionTable.at(*functionTable.findFunction("player.money")).returnValueType == ValueType::integer);
    const FunctionEntry& setCashBounty = functionTable.at(*functionTable.findFunction("player.set_cash_bounty"));
    CHECK(setCashBounty.functionKind == FunctionKind::action);
    REQUIRE(setCashBounty.parameters.size() == 2);
    REQUIRE(setCashBounty.parameters[1].range);
    CHECK(setCashBounty.parameters[1].range->minimum == 0);
    CHECK(setCashBounty.parameters[1].range->maximum == 1000);
    const FunctionEntry& didBuyItem = functionTable.at(*functionTable.findFunction("object.did_buy_item"));
    CHECK(didBuyItem.functionKind == FunctionKind::event);
    CHECK(didBuyItem.providedResponses == Responses::object);
    const FunctionEntry& itemCharges = functionTable.at(*functionTable.findFunction("object.item_charges"));
    CHECK(itemCharges.functionKind == FunctionKind::call);
    CHECK(itemCharges.returnValueType == ValueType::integer);
    REQUIRE(itemCharges.parameters.size() == 2);
    CHECK(itemCharges.parameters[0].valueType == ValueType::object);
    CHECK(itemCharges.parameters[1].valueType == ValueType::text);
    for (const std::string_view inventoryFunction: {"player.take_inventory", "player.give_inventory"}) {
        INFO(inventoryFunction);
        const FunctionEntry& inventoryEntry = functionTable.at(*functionTable.findFunction(inventoryFunction));
        CHECK(inventoryEntry.functionKind == FunctionKind::action);
        REQUIRE(inventoryEntry.parameters.size() == 2);
        CHECK(inventoryEntry.parameters[0].valueType == ValueType::player);
        CHECK(inventoryEntry.parameters[1].valueType == ValueType::object);
    }
    const FunctionEntry& selectObject = functionTable.at(*functionTable.findFunction("object.select"));
    CHECK(selectObject.functionKind == FunctionKind::action);
    REQUIRE(selectObject.parameters.size() == 1);
    CHECK(selectObject.parameters[0].valueType == ValueType::object);
    // unit.dies was renamed in place: its index, which compiled programs hold, is the same.
    CHECK(functionTable.findFunction("object.did_die") == FunctionId(2));
    CHECK_FALSE(functionTable.findFunction("unit.dies"));
    // The engine has no units, only objects (Thing -> Object): no function or type keeps the old word.
    for (const std::string_view oldName: {"event.unit", "unit.is_structure", "unit_type"}) {
        CHECK_FALSE(functionTable.findFunction(oldName));
    }
    CHECK_FALSE(valueTypeFromName("unit"));
    CHECK_FALSE(valueTypeFromName("unit_type"));
    CHECK(functionTable.at(*functionTable.findFunction("start_player")).constant);
    CHECK_FALSE(functionTable.at(*functionTable.findFunction("event.object")).constant);
    CHECK_THROWS_AS(functionTable.at(FunctionId(functionTable.functions().size())), std::out_of_range);
    for (const std::string_view name: {"integer",
                                       "boolean",
                                       "player",
                                       "object",
                                       "object_type",
                                       "area",
                                       "text",
                                       "trigger",
                                       "kind_of",
                                       "object_status",
                                       "death_type",
                                       "radar_event_type",
                                       "position",
                                       "side",
                                       "difficulty"}) {
        const auto valueType = valueTypeFromName(name);
        REQUIRE(valueType);
        CHECK(valueTypeName(*valueType) == name);
    }
}

TEST_CASE("end triggers: the object events and the engine's enumerations", "[end_triggers]") {
    // The engine's names, typed: kind_of, object_status and death_type take only them.
    expectClean(set("",
                    "    object.did_die()\n",
                    "    object.is_kind_of(event.object(), kind_of(\"STRUCTURE\"))\n"
                    "    not object.test_status(event.object(), object_status(\"DESTROYED\"))\n"
                    "    event.death_type() == death_type(\"EXPLODED\")\n"
                    "    event.kill_scored()\n",
                    ""));
    expectOne(set("", "    object.did_die()\n", "    object.is_kind_of(event.object(), kind_of(\"BUILDING\"))\n", ""),
              ErrorKind::unknownName,
              8,
              47);
    expectOne(
        set("", "    object.did_die()\n", "    object.test_status(event.object(), object_status(\"DEAD\"))\n", ""),
        ErrorKind::unknownName,
        8,
        54);
    expectOne(set("", "    object.did_die()\n", "    event.death_type() == death_type(\"SHOT\")\n", ""),
              ErrorKind::unknownName,
              8,
              38);
    // The names are the engine's, written exactly: no lower case, no KINDOF_ prefix.
    expectKind(set("", "    object.did_die()\n", "    object.is_kind_of(event.object(), kind_of(\"structure\"))\n", ""),
               ErrorKind::unknownName);
    expectKind(
        set("", "    object.did_die()\n", "    object.is_kind_of(event.object(), kind_of(\"KINDOF_STRUCTURE\"))\n", ""),
        ErrorKind::unknownName);
    // A name, not a computed text; and the types do not mix.
    expectKind(set("", "    object.did_die()\n", "    object.is_kind_of(event.object(), kind_of(\"A\" + \"B\"))\n", ""),
               ErrorKind::typeMismatch);
    expectOne(set("", "    object.did_die()\n", "    event.death_type() == kind_of(\"STRUCTURE\")\n", ""),
              ErrorKind::typeMismatch,
              8,
              5);
    expectOne(set("", "    object.did_die()\n", "    object.is_kind_of(event.object(), object_status(\"SOLD\"))\n", ""),
              ErrorKind::typeMismatch,
              8,
              39);
    // Not a variable type of format version 1 (a later format may allow it).
    expectKind(set("variable kind_of Kind = kind_of(\"INFANTRY\")\n", "    object.will_destroy()\n", "", ""),
               ErrorKind::notAVariableType);

    // The death type and the kill are given by object.did_die only; the object by all three.
    for (const std::string_view event: {"object.will_destroy()", "object.did_destroy()"}) {
        const std::string events = "    " + std::string(event) + "\n";
        expectClean(set("", events, "    object.test_status(event.object(), object_status(\"DESTROYED\"))\n", ""));
        expectOne(set("", events, "    event.death_type() == death_type(\"NORMAL\")\n", ""),
                  ErrorKind::missingEventResponse,
                  8,
                  5);
        expectOne(set("", events, "    event.kill_scored()\n", ""), ErrorKind::missingEventResponse, 8, 5);
        expectOne(set("", events, "    event.killer() == event.object()\n", ""), ErrorKind::missingEventResponse, 8, 5);
    }
    expectClean(set("",
                    "    object.did_die()\n    object.will_destroy()\n    object.did_destroy()\n",
                    "    object.is_kind_of(event.object(), kind_of(\"VEHICLE\"))\n",
                    ""));
    expectOne(set("", "    object.did_die()\n    object.did_destroy()\n", "    event.kill_scored()\n", ""),
              ErrorKind::missingEventResponse,
              9,
              5);
    // The attacker and its player are given by object.did_take_damage only; the attacking player is a player.
    expectClean(set("",
                    "    object.did_take_damage()\n",
                    "    event.attacking_player() != object.controlling_player(event.object())\n"
                    "    player.is_playable_side(event.attacking_player())\n"
                    "    object.is_kind_of(event.attacker(), kind_of(\"VEHICLE\"))\n",
                    ""));
    expectOne(set("", "    object.did_die()\n", "    player.is_playable_side(event.attacking_player())\n", ""),
              ErrorKind::missingEventResponse,
              8,
              29);
    expectOne(set("", "    object.did_take_damage()\n", "    event.killer() == event.attacker()\n", ""),
              ErrorKind::missingEventResponse,
              8,
              5);
    expectOne(set("", "    object.did_take_damage()\n", "    event.attacking_player() == event.attacker()\n", ""),
              ErrorKind::typeMismatch,
              8,
              5);
    // The radar event: an action on an object, with one of the engine's RadarEventType names.
    for (const std::string_view event: {"object.did_die()", "object.will_destroy()", "object.did_destroy()"}) {
        expectClean(set("",
                        "    " + std::string(event) + "\n",
                        "",
                        "    radar.create_event(event.object(), radar_event_type(\"INFORMATION\"))\n"));
    }
    expectOne(
        set("", "    object.did_die()\n", "", "    radar.create_event(event.object(), radar_event_type(\"PING\"))\n"),
        ErrorKind::unknownName,
        8,
        57);
    expectKind(set("",
                   "    object.did_die()\n",
                   "",
                   "    radar.create_event(event.object(), radar_event_type(\"RADAR_EVENT_INFORMATION\"))\n"),
               ErrorKind::unknownName);
    expectKind(set("",
                   "    object.did_die()\n",
                   "",
                   "    radar.create_event(event.object(), radar_event_type(\"INVALID\"))\n"),
               ErrorKind::unknownName);
    expectKind(
        set("", "    object.did_die()\n", "", "    radar.create_event(event.object(), kind_of(\"STRUCTURE\"))\n"),
        ErrorKind::typeMismatch);
    expectOne(action("radar.create_event(event.object(), radar_event_type(\"INFORMATION\"))"),
              ErrorKind::missingEventResponse,
              actionLine,
              24);
    expectOne(set("",
                  "    object.did_die()\n",
                  "    radar.create_event(event.object(), radar_event_type(\"INFORMATION\"))\n",
                  ""),
              ErrorKind::wrongKind,
              8,
              5);
    // The object's player and the playable side (13.3): a player of an object, a boolean of a player.
    expectClean(set("",
                    "    object.did_die()\n",
                    "    player.is_playable_side(object.controlling_player(event.object()))\n",
                    ""));
    expectClean(set("", "    object.did_die()\n", "    object.controlling_player(event.object()) == player(1)\n", ""));
    expectKind(set("", "    object.did_die()\n", "    player.is_playable_side(event.object())\n", ""),
               ErrorKind::typeMismatch);
    expectKind(set("", "    object.did_die()\n", "    object.controlling_player(event.object())\n", ""),
               ErrorKind::typeMismatch);
    // The events are events, the conditions calls.
    expectOne(action("object.did_destroy()"), ErrorKind::wrongKind, actionLine, 5);
    expectOne(set("", "    object.is_kind_of(event.object(), kind_of(\"STRUCTURE\"))\n", "", ""),
              ErrorKind::wrongKind,
              5,
              5);
}

TEST_CASE("end triggers: the engine's names and the \"?\" help of the engine terms", "[end_triggers]") {
    // The engine's lists (KindOf.cpp, ObjectStatusTypes.cpp, Damage.h), in the order of their
    // enumerations: the game checks at a map load that its own lists are the same.
    CHECK(kindOfNames.size() == 117);
    CHECK(kindOfNames.front() == "OBSTACLE");
    CHECK(kindOfNames.at(7) == "STRUCTURE");
    CHECK(kindOfNames.back() == "NO_ATTACK_WARNING");
    CHECK(objectStatusNames.size() == 45);
    CHECK(objectStatusNames.at(1) == "DESTROYED");
    CHECK(objectStatusNames.back() == "DEPLOYED");
    CHECK(deathTypeNames.size() == 22);
    CHECK(deathTypeNames.front() == "NORMAL");
    CHECK(deathTypeNames.at(20) == "POISONED_GAMMA");
    CHECK(deathTypeNames.back() == "SWALLOWED");
    CHECK(radarEventTypeNames.size() == 10);  // RadarEventType without RADAR_EVENT_INVALID
    CHECK(radarEventTypeNames.front() == "CONSTRUCTION");
    CHECK(radarEventTypeNames.at(3) == "INFORMATION");
    CHECK(radarEventTypeNames.back() == "FAKE");
    CHECK(difficultyNames.size() == 3);  // GameDifficulty without DIFFICULTY_COUNT
    CHECK(difficultyNames.front() == "easy");
    CHECK(difficultyNames.at(1) == "medium");  // DIFFICULTY_NORMAL
    CHECK(difficultyNames.back() == "hard");
    // The same words as a map's slot rules (difficulty = easy, medium, hard).
    CHECK(difficultyNames == std::array<std::string_view, 3>{end_map::SlotRuleValues::easyDifficulty,
                                                             end_map::SlotRuleValues::mediumDifficulty,
                                                             end_map::SlotRuleValues::hardDifficulty});
    for (const auto& names: {std::span<const std::string_view>(kindOfNames),
                             std::span<const std::string_view>(objectStatusNames),
                             std::span<const std::string_view>(deathTypeNames),
                             std::span<const std::string_view>(radarEventTypeNames),
                             std::span<const std::string_view>(difficultyNames)}) {
        const std::set<std::string_view> unique(names.begin(), names.end());
        CHECK(unique.size() == names.size());
    }

    // Every engine term has its help; the rest has none.
    const FunctionTable& functionTable = builtInFunctionTable();
    const std::set<std::string_view> engineTerms{"object.did_die",
                                                 "object.will_destroy",
                                                 "object.did_destroy",
                                                 "object.is_kind_of",
                                                 "object.test_status",
                                                 "event.death_type",
                                                 "event.kill_scored",
                                                 "kind_of",
                                                 "object_status",
                                                 "death_type",
                                                 // The Hormuz set (END-TRIGGERS-DESIGN.md 13).
                                                 "area",
                                                 "area.contains",
                                                 "object.is_structure",
                                                 "start_player",
                                                 "player",
                                                 "object_type",
                                                 "label",
                                                 "oil.set_income",
                                                 "oil.show_income",
                                                 "oil.hide_income",
                                                 "message.all",
                                                 // The radar event (13.2).
                                                 "radar.create_event",
                                                 "radar_event_type",
                                                 // The object's player and the playable side (13.3).
                                                 "object.controlling_player",
                                                 "player.is_playable_side",
                                                 // The damage event and its responses.
                                                 "object.did_take_damage",
                                                 "event.attacker",
                                                 "event.attacking_player",
                                                 // The object variables (END-SANDWORM-PLAN.md 5.1, 6.2).
                                                 "no_object",
                                                 "object_named",
                                                 // The positions (END-SANDWORM-PLAN.md 5.1, 6.2).
                                                 "no_position",
                                                 "waypoint",
                                                 "object.position",
                                                 "distance",
                                                 // The objects triggers make (END-CORRIDORS, C10).
                                                 "object.create",
                                                 // Victory by the map's triggers (END-CORRIDORS, C6).
                                                 "player.defeat",
                                                 // The orders (END-SANDWORM-PLAN.md 6.3, S18).
                                                 "object.attack",
                                                 "object.stop",
                                                 "object.move_to",

                                                 // The calls about a player (END-CORRIDORS, C9).
                                                 "side",
                                                 "player.side",
                                                 "difficulty",
                                                 "player.difficulty",
                                                 "player.are_allies",
                                                 // The attack-move orders (END-CORRIDORS, C11).
                                                 "object.attack_move_to",
                                                 "object.attack_move_path",
                                                 // The decimal numbers and the wait (END-SANDWORM-PLAN.md 5.5).
                                                 "fixed",
                                                 "wait",
                                                 // The end of a fight on an attack-move, the object's facing and
                                                 // waypoint, the angle conversions (the corridors' playtest).
                                                 "object.did_finish_fight",
                                                 "object.facing_angle",
                                                 "object.current_waypoint",
                                                 "math.deg_to_rad",
                                                 "math.rad_to_deg",
                                                 // What one computer hears and sees: the sounds, the music, the
                                                 // camera.
                                                 "sound.play",
                                                 "sound.play_for",
                                                 "sound.play_at",
                                                 "music.play",
                                                 "music.restore",
                                                 "camera.move_to",
                                                 // The general's levels of a hero map: the event, its player, the
                                                 // level and what the map's triggers change of its hero.
                                                 "player.did_gain_level",
                                                 "event.player",
                                                 "player.level",
                                                 "object.set_max_health",
                                                 "object.set_damage_bonus",
                                                 // A hero map's money: given, read, and the cash bounty of kills.
                                                 "player.add_money",
                                                 "player.money",
                                                 "player.set_cash_bounty",
                                                 // A hero map's shop: an item bought, an item's charges.
                                                 "object.did_buy_item",
                                                 "object.item_charges",
                                                 // A dead hero's items: kept by his player, given to the next hero.
                                                 "player.take_inventory",
                                                 "player.give_inventory",
                                                 // The selection of an object for its player.
                                                 "object.select"};
    for (const FunctionEntry& functionEntry: functionTable.functions()) {
        INFO(functionEntry.id);
        CHECK(functionEntry.help.empty() == !engineTerms.contains(functionEntry.id));
    }
    const auto help = [&](std::string_view id) {
        return functionTable.at(*functionTable.findFunction(id)).help;
    };
    // did_die: already dead, the kill counted, still on the map; debris too, and how to leave it out.
    CHECK(help("object.did_die").find("already counts the object as dead") != std::string_view::npos);
    CHECK(help("object.did_die").find("kill is already counted") != std::string_view::npos);
    CHECK(help("object.did_die").find("still whole and on the map") != std::string_view::npos);
    CHECK(help("object.did_die").find("debris") != std::string_view::npos);
    CHECK(help("object.did_die").find("kind_of(\"STRUCTURE\")") != std::string_view::npos);
    CHECK(help("object.did_die").find("DebrisSkipMask") != std::string_view::npos);
    CHECK(help("object.did_destroy").find("DESTROYED") != std::string_view::npos);
    CHECK(help("kind_of") == help("object.is_kind_of"));
    CHECK(valueTypeHelp(ValueType::kindOf) == help("kind_of"));
    CHECK(valueTypeHelp(ValueType::objectStatus) == help("object_status"));
    CHECK(valueTypeHelp(ValueType::deathType) == help("death_type"));
    CHECK(valueTypeHelp(ValueType::object).empty());
    CHECK(valueTypeHelp(ValueType::integer).empty());
    // The Hormuz set: where each term comes from in the engine and in EA's scripts.
    CHECK(help("area").find("polygon trigger") != std::string_view::npos);
    CHECK(help("area.contains").find("PolygonTrigger::pointInTrigger") != std::string_view::npos);
    CHECK(help("object.is_structure") == help("object.is_kind_of"));
    CHECK(help("oil.set_income").find("DepositTiming") != std::string_view::npos);
    CHECK(help("oil.show_income") == help("oil.hide_income"));
    CHECK(help("oil.show_income").find("OIL_DERRICK_INCOME_DISPLAY") != std::string_view::npos);
    CHECK(help("message.all").find("DISPLAY_TEXT") != std::string_view::npos);
    CHECK(help("radar.create_event").find("OBJECT_CREATE_RADAR_EVENT") != std::string_view::npos);
    CHECK(help("radar.create_event").find("Radar::createEvent") != std::string_view::npos);
    CHECK(help("radar_event_type").find("radarColorLookupTable") != std::string_view::npos);
    CHECK(valueTypeHelp(ValueType::radarEventType) == help("radar_event_type"));
    CHECK(help("label").find("map.str") != std::string_view::npos);
    CHECK(help("start_player").find("Player_N_Start") != std::string_view::npos);
    CHECK(help("player").find("player0") != std::string_view::npos);
    CHECK(help("object.controlling_player").find("Object::getControllingPlayer") != std::string_view::npos);
    CHECK(help("player.is_playable_side").find("Player::isPlayableSide") != std::string_view::npos);
    CHECK(help("player.is_playable_side").find("PlyrCivilian") != std::string_view::npos);
    CHECK(valueTypeHelp(ValueType::area) == help("area"));
    CHECK(valueTypeHelp(ValueType::objectType) == help("object_type"));
    CHECK(help("no_object").find("INVALID_ID") != std::string_view::npos);
    CHECK(help("object_named").find("ScriptEngine::getUnitNamed") != std::string_view::npos);
    CHECK(help("object_named").find("map.init") != std::string_view::npos);
    CHECK(help("no_position").find("-32768") != std::string_view::npos);
    CHECK(help("waypoint").find("TerrainLogic") != std::string_view::npos);
    CHECK(help("object.position").find("Object::getPosition") != std::string_view::npos);
    CHECK(help("object.position").find("no_position()") != std::string_view::npos);
    CHECK(help("distance").find("-1 when either is no_position()") != std::string_view::npos);
    CHECK(valueTypeHelp(ValueType::position).find("-32767 to 32767") != std::string_view::npos);
    CHECK(help("object.create").find("ThingFactory::newObject") != std::string_view::npos);
    CHECK(help("object.create").find("no_object()") != std::string_view::npos);
    CHECK(help("object.create").find("money spent") != std::string_view::npos);
    CHECK(help("player.defeat").find("victory = triggers") != std::string_view::npos);
    CHECK(help("player.defeat").find("Player::killPlayer") != std::string_view::npos);
    CHECK(help("player.defeat").find("one alliance") != std::string_view::npos);
    CHECK(help("object.attack").find("aiAttackObject") != std::string_view::npos);
    CHECK(help("object.attack").find("aiForceAttackObject") == std::string_view::npos);
    CHECK(help("object.attack").find("CMD_FROM_SCRIPT") != std::string_view::npos);
    CHECK(help("object.attack").find("not an enemy") != std::string_view::npos);
    CHECK(help("object.stop").find("aiIdle") != std::string_view::npos);
    CHECK(help("object.move_to").find("aiMoveToPosition") != std::string_view::npos);
    CHECK(help("object.attack_move_to").find("aiAttackMoveToPosition") != std::string_view::npos);
    CHECK(help("object.attack_move_to").find("NO_MAX_SHOTS_LIMIT") != std::string_view::npos);
    CHECK(help("object.attack_move_path").find("aiAttackFollowWaypointPath") != std::string_view::npos);
    CHECK(help("object.attack_move_path").find("linked") != std::string_view::npos);
    CHECK(help("object.attack_move_path").find("then goes back to the path and on") != std::string_view::npos);
    CHECK(help("object.did_finish_fight").find("AIAttackMoveToState") != std::string_view::npos);
    CHECK(help("object.did_finish_fight").find("AIAttackFollowWaypointPathState") != std::string_view::npos);
    CHECK(help("object.did_finish_fight").find("no new target") != std::string_view::npos);
    CHECK(help("object.facing_angle").find("Object::getOrientation") != std::string_view::npos);
    CHECK(help("object.facing_angle").find("radians") != std::string_view::npos);
    CHECK(help("object.facing_angle").find("0 is east") != std::string_view::npos);
    CHECK(help("object.current_waypoint").find("no_position()") != std::string_view::npos);
    CHECK(help("object.current_waypoint").find("waypoint(\"Name\")") != std::string_view::npos);
    CHECK(help("math.deg_to_rad") == help("math.rad_to_deg"));
    CHECK(help("math.deg_to_rad").find("integers only") != std::string_view::npos);
    CHECK(help("sound.play").find("PLAY_SOUND_EFFECT") != std::string_view::npos);
    CHECK(help("sound.play").find("map.audio.add") != std::string_view::npos);
    CHECK(help("sound.play").find("music.play") != std::string_view::npos);
    CHECK(help("sound.play_for").find("only on the computer of that player") != std::string_view::npos);
    CHECK(help("sound.play_at").find("PLAY_SOUND_EFFECT_AT") != std::string_view::npos);
    CHECK(help("sound.play_at").find("object.position(Unit)") != std::string_view::npos);
    CHECK(help("music.play").find("MUSIC_SET_TRACK") != std::string_view::npos);
    CHECK(help("music.play").find("music.restore()") != std::string_view::npos);
    CHECK(help("music.play").find("Saved and loaded") != std::string_view::npos);
    CHECK(help("music.restore").find("EA's scripts chose last") != std::string_view::npos);
    CHECK(help("camera.move_to").find("MOVE_CAMERA_TO") != std::string_view::npos);
    CHECK(help("camera.move_to").find("ease_out is cut") != std::string_view::npos);
    CHECK(help("player.did_gain_level").find("Player::setRankLevel") != std::string_view::npos);
    CHECK(help("player.did_gain_level").find("one level at a time") != std::string_view::npos);
    CHECK(help("player.did_gain_level").find("map's INI") != std::string_view::npos);
    CHECK(help("event.player") == help("player.did_gain_level"));
    CHECK(help("player.level").find("Player::getRankLevel") != std::string_view::npos);
    CHECK(help("player.level").find("kept when the hero dies") != std::string_view::npos);
    CHECK(help("object.set_max_health").find("BodyModule::setMaxHealth") != std::string_view::npos);
    CHECK(help("object.set_max_health").find("veterancy") != std::string_view::npos);
    CHECK(help("object.set_max_health").find("same share") != std::string_view::npos);
    CHECK(help("object.set_damage_bonus").find("WeaponBonus") != std::string_view::npos);
    CHECK(help("object.set_damage_bonus").find("veterancy") != std::string_view::npos);
    CHECK(help("object.set_damage_bonus").find("Saved and loaded") != std::string_view::npos);
    CHECK(help("player.add_money").find("PLAYER_GIVE_MONEY") != std::string_view::npos);
    CHECK(help("player.add_money").find("never below 0") != std::string_view::npos);
    CHECK(help("player.money").find("Money::countMoney") != std::string_view::npos);
    CHECK(help("player.set_cash_bounty").find("Player::doBountyForKill") != std::string_view::npos);
    CHECK(help("player.set_cash_bounty").find("the last hit") != std::string_view::npos);
    CHECK(help("player.set_cash_bounty").find("Saved and loaded") != std::string_view::npos);
    CHECK(help("object.did_buy_item").find("ShopBehavior") != std::string_view::npos);
    CHECK(help("object.did_buy_item").find("Not raised for a refused purchase") != std::string_view::npos);
    CHECK(help("object.item_charges").find("InventoryBehavior") != std::string_view::npos);
    CHECK(help("object.item_charges").find("permanent item") != std::string_view::npos);
    CHECK(help("player.take_inventory").find("InventoryBehavior") != std::string_view::npos);
    CHECK(help("player.take_inventory").find("cooldown goes on running") != std::string_view::npos);
    CHECK(help("player.take_inventory").find("Saved and loaded") != std::string_view::npos);
    CHECK(help("player.give_inventory").find("the slot it was in") != std::string_view::npos);
    CHECK(help("player.give_inventory").find("stay with the player") != std::string_view::npos);
    CHECK(help("object.select").find("OBJECT_FORCE_SELECT") != std::string_view::npos);
    CHECK(help("object.select").find("Only the computer of that player") != std::string_view::npos);
    CHECK(help("object.select").find("object.select(Hero)") != std::string_view::npos);
    for (const std::string_view clientEffect: {"sound.play", "music.play", "camera.move_to"}) {
        INFO(clientEffect);
        CHECK(help(clientEffect).find("the logic CRC and the replays stay as they are") != std::string_view::npos);
    }
    for (const std::string_view order: {"object.attack_move_to", "object.attack_move_path"}) {
        INFO(order);
        CHECK(help(order).find("CMD_FROM_SCRIPT") != std::string_view::npos);
        CHECK(help(order).find("attack-move") != std::string_view::npos);
    }
    for (const std::string_view order:
         {"object.attack", "object.stop", "object.move_to", "object.attack_move_to", "object.attack_move_path"}) {
        INFO(order);
        CHECK(help(order).find("end of the trigger pass") != std::string_view::npos);
        CHECK(help(order).find("inside a transport, a building or a tunnel") != std::string_view::npos);
    }
    CHECK(help("side").find("Player::getSide") != std::string_view::npos);
    CHECK(help("side").find("BaseSide") != std::string_view::npos);
    CHECK(help("player.side") == help("side"));
    CHECK(valueTypeHelp(ValueType::side) == help("side"));
    CHECK(help("difficulty").find("GameDifficulty") != std::string_view::npos);
    CHECK(help("difficulty").find("Player::getPlayerDifficulty") != std::string_view::npos);
    CHECK(help("difficulty").find("controller = map") != std::string_view::npos);
    CHECK(help("player.difficulty") == help("difficulty"));
    CHECK(valueTypeHelp(ValueType::difficulty) == help("difficulty"));
    CHECK(help("player.are_allies").find("Player::getRelationship") != std::string_view::npos);
    CHECK(help("player.are_allies").find("VictoryConditions") != std::string_view::npos);
    CHECK(help("player.are_allies").find("his own ally") != std::string_view::npos);
}

TEST_CASE("end triggers: the calls about a player: side, difficulty, allies", "[end_triggers]") {
    // A game whose playable factions have the sides America, China and GLA.
    class SideNames : public MapNames {
      public:
        bool hasSide(std::string_view name) const override {
            return name == "America" || name == "China" || name == "GLA";
        }
    };

    const SideNames sideNames;
    CheckOptions sideOptions;
    sideOptions.mapNames = &sideNames;
    SECTION("a player's side and difficulty compare with named ones, two players may be allies") {
        expectClean(set("",
                        "    object.did_die()\n",
                        "    player.side(object.controlling_player(event.object())) == side(\"America\")\n"
                        "    player.difficulty(start_player(2)) != difficulty(\"hard\")\n"
                        "    player.are_allies(player(1), object.controlling_player(event.object()))\n"
                        "    player.side(player(1)) != player.side(player(2))\n",
                        "    if player.difficulty(player(3)) == difficulty(\"easy\") {\n"
                        "      message.all(\"easy\")\n"
                        "    }\n"),
                    sideOptions);
    }
    SECTION("side takes a side of the game's factions, written exactly; \"\" is none") {
        expectOne(action("if player.side(player(1)) == side(\"Atlantis\") {\n    }"),
                  ErrorKind::unknownName,
                  actionLine,
                  39,
                  sideOptions);
        expectKind(action("if player.side(player(1)) == side(\"america\") {\n    }"),
                   ErrorKind::unknownName,
                   sideOptions);
        expectKind(action("if player.side(player(1)) == side(\"USA\") {\n    }"), ErrorKind::unknownName, sideOptions);
        expectKind(action("if player.side(player(1)) == side(\"\") {\n    }"), ErrorKind::unknownName);
    }
    SECTION("without the game's factions every side name is accepted") {
        expectClean(action("if player.side(player(1)) == side(\"Atlantis\") {\n    }"));
    }
    SECTION("difficulty takes the names of the slot rules, written exactly in lower case") {
        expectClean(action("if player.difficulty(player(1)) == difficulty(\"medium\") {\n    }"));
        expectOne(action("if player.difficulty(player(1)) == difficulty(\"NORMAL\") {\n    }"),
                  ErrorKind::unknownName,
                  actionLine,
                  51);
        expectKind(action("if player.difficulty(player(1)) == difficulty(\"normal\") {\n    }"),
                   ErrorKind::unknownName);
        expectKind(action("if player.difficulty(player(1)) == difficulty(\"EASY\") {\n    }"), ErrorKind::unknownName);
        expectKind(action("if player.difficulty(player(1)) == difficulty(\"Hard\") {\n    }"), ErrorKind::unknownName);
        expectKind(action("if player.difficulty(player(1)) == difficulty(\"DIFFICULTY_EASY\") {\n    }"),
                   ErrorKind::unknownName);
    }
    SECTION("the names are written in quotes") {
        expectKind(action("if player.side(player(1)) == side(label(\"MAP:Side\")) {\n    }"), ErrorKind::notConstant);
        expectKind(action("if player.difficulty(player(1)) == difficulty(label(\"MAP:Hard\")) {\n    }"),
                   ErrorKind::notConstant);
    }
    SECTION("a side, a difficulty and a player are different types, with no ordering") {
        expectOne(action("if side(\"America\") == difficulty(\"easy\") {\n    }"),
                  ErrorKind::typeMismatch,
                  actionLine,
                  8);
        expectKind(action("if player.side(player(1)) == player(1) {\n    }"), ErrorKind::typeMismatch);
        expectKind(action("if player.difficulty(player(1)) < difficulty(\"hard\") {\n    }"), ErrorKind::typeMismatch);
        expectKind(action("if player.side(player(1)) {\n    }"), ErrorKind::typeMismatch);
        expectKind(action("set X = player.difficulty(player(1))"), ErrorKind::typeMismatch);
    }
    SECTION("the calls take players") {
        expectKind(set("", "    object.did_die()\n", "    player.side(event.object()) == side(\"GLA\")\n", ""),
                   ErrorKind::typeMismatch);
        expectKind(action("if player.are_allies(player(1), 2) {\n    }"), ErrorKind::typeMismatch);
        expectKind(action("if player.are_allies(player(1)) {\n    }"), ErrorKind::wrongArgumentCount);
    }
    SECTION("they are values, not action lines") {
        expectOne(action("player.are_allies(player(1), player(2))"), ErrorKind::wrongKind, actionLine, 5);
    }
    SECTION("side and difficulty are no variable types") {
        expectKind(formatTwo(set("variable side Mine = side(\"America\")\n\n", "    map.init()\n", "", "")),
                   ErrorKind::notAVariableType);
        expectKind(formatTwo(set("variable difficulty Level = difficulty(\"hard\")\n\n", "    map.init()\n", "", "")),
                   ErrorKind::notAVariableType);
    }
}

TEST_CASE("Checker", "[check]") {
    CheckOptions creatureOptions;
    creatureOptions.mapNames = &creatureNames;
    const std::string_view objectVariable = "variable object Creature = no_object()\n\n";
    SECTION("an object variable of format version 2 starts as no_object() and is set from object_named in map.init") {
        expectClean(formatTwo(set(objectVariable,
                                  "    map.init()\n",
                                  "    Creature == no_object()\n",
                                  "    set Creature = object_named(\"Creature\")\n")),
                    creatureOptions);
    }
    SECTION("format version 1 has no object variables") {
        expectOne(set(objectVariable, "    map.init()\n", "", ""), ErrorKind::notAVariableType, 3, 1);
    }
    SECTION("object_named is no constant, so it cannot be an initial value") {
        expectOne(
            formatTwo(set("variable object Creature = object_named(\"Creature\")\n\n", "    map.init()\n", "", "")),
            ErrorKind::notConstant,
            3,
            28,
            creatureOptions);
    }
    SECTION("object_named takes the name of a placed object of the map") {
        expectOne(formatTwo(action("set Creature = object_named(\"Nobody\")", objectVariable)),
                  ErrorKind::unknownName,
                  actionLine,
                  33,
                  creatureOptions);
    }
    SECTION("object_named's name is written in quotes") {
        expectKind(formatTwo(action("set Creature = object_named(label(\"MAP:Creature\"))", objectVariable)),
                   ErrorKind::notConstant,
                   creatureOptions);
    }
    SECTION("without the map's names every object name is accepted") {
        expectClean(formatTwo(action("set Creature = object_named(\"Anyone\")", objectVariable)));
    }
    SECTION("an object variable takes only objects") {
        expectOne(formatTwo(action("set Creature = 1", objectVariable)), ErrorKind::typeMismatch, actionLine, 20);
    }
    CheckOptions homeOptions;
    homeOptions.mapNames = &creatureHomeNames;
    const std::string_view positionVariables = "variable position Home = waypoint(\"Home\")\n"
                                               "variable position Seen = no_position()\n"
                                               "variable integer Far = 0\n"
                                               "variable object Creature = no_object()\n\n";
    SECTION("position variables of format version 2 start from a waypoint or no_position(); the object's position, "
            "== and distance check clean") {
        expectClean(formatTwo(set(positionVariables,
                                  "    time.every(5)\n",
                                  "    Seen != no_position()\n",
                                  "    set Seen = object.position(Creature)\n"
                                  "    set Far = distance(Seen, Home)\n"
                                  "    if Seen == Home {\n      set Far = 0\n    }\n")),
                    homeOptions);
    }
    SECTION("format version 1 has no position variables") {
        expectOne(set("variable position Seen = no_position()\n\n", "    map.init()\n", "", ""),
                  ErrorKind::notAVariableType,
                  3,
                  1);
    }
    SECTION("waypoint takes the name of a waypoint of the map") {
        expectOne(formatTwo(action("set Seen = waypoint(\"Away\")", positionVariables)),
                  ErrorKind::unknownName,
                  actionLine + 3,
                  25,
                  homeOptions);
    }
    SECTION("waypoint's name is written in quotes") {
        expectKind(formatTwo(action("set Seen = waypoint(label(\"MAP:Home\"))", positionVariables)),
                   ErrorKind::notConstant,
                   homeOptions);
    }
    SECTION("without the map's names every waypoint name is accepted") {
        expectClean(formatTwo(action("set Seen = waypoint(\"Anywhere\")", positionVariables)));
    }
    SECTION("object.position is read when it runs, so it cannot be an initial value") {
        expectOne(
            formatTwo(set("variable position Seen = object.position(no_object())\n\n", "    map.init()\n", "", "")),
            ErrorKind::notConstant,
            3,
            26);
    }
    SECTION("a position is no integer: no arithmetic, no ordering, and distance is an integer") {
        expectOne(formatTwo(action("set Seen = 1", positionVariables)), ErrorKind::typeMismatch, actionLine + 3, 16);
        expectKind(formatTwo(action("set Far = Seen + Home", positionVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("set Far = 1\n    if Seen < Home {\n      set Far = 2\n    }", positionVariables)),
                   ErrorKind::typeMismatch);
        expectKind(formatTwo(action("set Seen = distance(Seen, Home)", positionVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("set Far = distance(Seen, Creature)", positionVariables)), ErrorKind::typeMismatch);
    }
    SECTION("object.create stands as an action, and as a value its object goes into an object variable") {
        expectClean(formatTwo(action("object.create(object_type(\"AmericaInfantryRanger\"), player(1), Home)\n"
                                     "    set Creature = object.create(object_type(\"AmericaInfantryRanger\"), "
                                     "start_player(2), waypoint(\"Home\"))\n"
                                     "    object.create(object_type(\"AmericaInfantryRanger\"), "
                                     "object.controlling_player(Creature), object.position(Creature))",
                                     positionVariables)),
                    homeOptions);
    }
    SECTION("a value without usableAsAction still is no action line") {
        expectOne(formatTwo(action("object.position(Creature)", positionVariables)),
                  ErrorKind::wrongKind,
                  actionLine + 3,
                  5);
        CHECK_FALSE(builtInFunctionTable().at(*builtInFunctionTable().findFunction("object.position")).usableAsAction);
        CHECK(builtInFunctionTable().at(*builtInFunctionTable().findFunction("object.create")).usableAsAction);
    }
    SECTION("object.create makes one type, never every type, and takes an object type, a player and a position") {
        expectKind(formatTwo(action("object.create(object_type(\"\"), player(1), Home)", positionVariables)),
                   ErrorKind::everyTypeNotAllowed);
        expectKind(formatTwo(action("object.create(object_type(\"AmericaInfantryRanger\"), player(1), Creature)",
                                    positionVariables)),
                   ErrorKind::typeMismatch);
        expectKind(formatTwo(action("set Far = object.create(object_type(\"AmericaInfantryRanger\"), player(1), Home)",
                                    positionVariables)),
                   ErrorKind::typeMismatch);
    }
    SECTION("player.defeat is an action line that takes a player") {
        expectClean(formatTwo(action("player.defeat(player(2))\n"
                                     "    player.defeat(object.controlling_player(Creature))",
                                     positionVariables)),
                    homeOptions);
        expectKind(formatTwo(action("player.defeat(Creature)", positionVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(set(positionVariables, "    map.init()\n", "    player.defeat(player(1))\n", "")),
                   ErrorKind::wrongKind,
                   homeOptions);
    }
    SECTION("the orders are action lines that take objects and a position") {
        expectClean(formatTwo(action("object.attack(Creature, object_named(\"Creature\"))\n"
                                     "    object.stop(Creature)\n"
                                     "    object.move_to(Creature, Home)\n"
                                     "    object.move_to(Creature, waypoint(\"Home\"))\n"
                                     "    object.move_to(Creature, object.position(Creature))\n"
                                     "    object.attack(no_object(), no_object())\n"
                                     "    object.move_to(no_object(), no_position())",
                                     positionVariables)),
                    homeOptions);
    }
    SECTION("an order takes an object where it wants one and a position where it wants one") {
        expectKind(formatTwo(action("object.attack(Creature, Home)", positionVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("object.attack(Home, Creature)", positionVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("object.stop(Home)", positionVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("object.move_to(Creature, Creature)", positionVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("object.move_to(Home, Home)", positionVariables)), ErrorKind::typeMismatch);
    }
    SECTION("the attack-move orders take an object and a position, or an object and a waypoint's name") {
        expectClean(
            formatTwo(action("object.attack_move_to(Creature, Home)\n"
                             "    object.attack_move_to(Creature, waypoint(\"Home\"))\n"
                             "    object.attack_move_to(Creature, object.position(object_named(\"Creature\")))\n"
                             "    object.attack_move_to(no_object(), no_position())\n"
                             "    object.attack_move_path(Creature, \"Home\")\n"
                             "    object.attack_move_path(no_object(), \"Home\")",
                             positionVariables)),
            homeOptions);
        expectKind(formatTwo(action("object.attack_move_to(Creature, Creature)", positionVariables)),
                   ErrorKind::typeMismatch);
        expectKind(formatTwo(action("object.attack_move_to(Home, Home)", positionVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("object.attack_move_path(Home, \"Home\")", positionVariables)),
                   ErrorKind::typeMismatch,
                   homeOptions);
    }
    SECTION("object.attack_move_path takes the name of a waypoint of the map, written in quotes") {
        expectKind(formatTwo(action("object.attack_move_path(Creature, \"Away\")", positionVariables)),
                   ErrorKind::unknownName,
                   homeOptions);
        expectKind(formatTwo(action("object.attack_move_path(Creature, \"\")", positionVariables)),
                   ErrorKind::unknownName,
                   homeOptions);
        expectKind(formatTwo(action("object.attack_move_path(Creature, label(\"MAP:Home\"))", positionVariables)),
                   ErrorKind::notConstant,
                   homeOptions);
        expectKind(formatTwo(action("object.attack_move_path(Creature, Home)", positionVariables)),
                   ErrorKind::typeMismatch,
                   homeOptions);
    }
    SECTION("an order is no value and no condition") {
        expectKind(formatTwo(action("set Far = object.stop(Creature)", positionVariables)), ErrorKind::wrongKind);
        expectKind(formatTwo(set(positionVariables, "    map.init()\n", "    object.stop(Creature)\n", "")),
                   ErrorKind::wrongKind,
                   homeOptions);
        expectKind(formatTwo(action("set Far = object.attack_move_to(Creature, Home)", positionVariables)),
                   ErrorKind::wrongKind);
        expectKind(
            formatTwo(
                set(positionVariables, "    map.init()\n", "    object.attack_move_path(Creature, \"Home\")\n", "")),
            ErrorKind::wrongKind,
            homeOptions);
        for (const std::string_view order:
             {"object.attack", "object.stop", "object.move_to", "object.attack_move_to", "object.attack_move_path"}) {
            INFO(order);
            const FunctionEntry& functionEntry = builtInFunctionTable().at(*builtInFunctionTable().findFunction(order));
            CHECK(functionEntry.functionKind == FunctionKind::action);
            CHECK_FALSE(functionEntry.usableAsAction);
        }
    }
    SECTION("object.create makes an object each time it runs, so it cannot be an initial value") {
        expectKind(formatTwo(set("variable position Home = waypoint(\"Home\")\n"
                                 "variable object Creature = object.create(object_type(\"AmericaInfantryRanger\"), "
                                 "player(1), Home)\n\n",
                                 "    map.init()\n",
                                 "",
                                 "")),
                   ErrorKind::notConstant,
                   homeOptions);
    }
    const std::string_view fixedVariables = "variable fixed Pause = 1.0\n"
                                            "variable fixed Half = 0.5\n"
                                            "variable integer Count = 3\n\n";
    const std::uint32_t fixedActionLine = actionLine + 2;
    SECTION("fixed variables of format version 2 start from a decimal, an integer literal, fixed(n) or a constant "
            "expression; + - * /, -, the comparisons and fixed(n) check clean") {
        expectClean(formatTwo(set("variable fixed Pause = 1.0\n"
                                  "variable fixed Two = 2\n"
                                  "variable fixed Negative = -3\n"
                                  "variable fixed Three = fixed(3)\n"
                                  "variable fixed Mixed = 1.5 * 2.0 - 0.25 / 0.5 + -1\n"
                                  "variable integer Count = 3\n\n",
                                  "    time.every(5)\n",
                                  "    Pause > 1\n    Pause >= Two\n    2 == Pause\n    Pause != Mixed\n",
                                  "    set Pause = Pause * 2\n"
                                  "    set Pause = -Pause\n"
                                  "    set Pause = fixed(Count) / 3 - Two\n"
                                  "    set Pause = 7\n"
                                  "    if Pause < 0.25 or Three <= -1.5 {\n      set Count = Count + 1\n    }\n")));
    }
    SECTION("format version 1 has no fixed variables and no decimal literals") {
        expectOne(set("variable fixed Pause = 1.0\n\n", "    map.init()\n", "", ""), ErrorKind::notAVariableType, 3, 1);
        expectOne(action("if 1.5 < 2 {\n      set X = 1\n    }"), ErrorKind::futureSyntax, actionLine, 8);
    }
    SECTION("an integer expression is made fixed only by fixed(n), and a fixed number never goes into an integer") {
        expectOne(formatTwo(action("set Pause = Count", fixedVariables)), ErrorKind::typeMismatch, fixedActionLine, 17);
        expectOne(formatTwo(action("set Pause = Pause + Count", fixedVariables)),
                  ErrorKind::typeMismatch,
                  fixedActionLine,
                  17);
        expectKind(formatTwo(action("set Pause = Pause * (1 + 1)", fixedVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("set Count = Pause", fixedVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("set Count = 1.5", fixedVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("set Count = Count + 1.5", fixedVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("set Count = min(Count, 1.5)", fixedVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("set Pause = fixed(Pause)", fixedVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("if Pause == Count {\n      set Count = 1\n    }", fixedVariables)),
                   ErrorKind::typeMismatch);
        expectKind(formatTwo(action("if Pause < Count {\n      set Count = 1\n    }", fixedVariables)),
                   ErrorKind::typeMismatch);
        const std::vector<Error> errors = errorsOf(formatTwo(action("set Pause = Pause + Count", fixedVariables)));
        REQUIRE(errors.size() == 1);
        CHECK(errors.at(0).message.find("fixed(n)") != std::string::npos);
    }
    SECTION("% and the wrapping operators are for integers only; not is for booleans") {
        for (const std::string_view operatorText: {"%", "&+", "&-", "&*"}) {
            INFO(operatorText);
            expectKind(formatTwo(action("set Pause = Pause " + std::string(operatorText) + " Half", fixedVariables)),
                       ErrorKind::typeMismatch);
        }
        expectKind(formatTwo(action("if not Pause {\n      set Count = 1\n    }", fixedVariables)),
                   ErrorKind::typeMismatch);
    }
    SECTION("a constant fixed expression that would fail at run time is a compile error") {
        expectKind(formatTwo(set("variable fixed Big = 30000.0 + 30000.0\n\n", "    map.init()\n", "", "")),
                   ErrorKind::overflow);
        expectKind(formatTwo(set("variable fixed Big = 200.0 * 200.0\n\n", "    map.init()\n", "", "")),
                   ErrorKind::overflow);
        expectKind(formatTwo(set("variable fixed Big = -(-32768.0)\n\n", "    map.init()\n", "", "")),
                   ErrorKind::overflow);
        expectKind(formatTwo(action("set Pause = Pause / 0.0", fixedVariables)), ErrorKind::divisionByZero);
        expectKind(formatTwo(action("set Pause = Pause / 0", fixedVariables)), ErrorKind::divisionByZero);
        const std::vector<Error> errors = errorsOf(formatTwo(action("set Pause = 200.0 * 200.0", fixedVariables)));
        REQUIRE(errors.size() == 1);
        CHECK(errors.at(0).errorKind == ErrorKind::overflow);
        CHECK(errors.at(0).sourceSpan.line == fixedActionLine);
        CHECK(errors.at(0).sourceSpan.column == 17);
        CHECK(errors.at(0).message == "fixed overflow in 200.0 * 200.0");
    }
    SECTION("an integer literal read as fixed and the argument of fixed(n) are whole numbers of -32768 .. 32767") {
        expectOne(formatTwo(action("set Pause = 40000", fixedVariables)), ErrorKind::outOfRange, fixedActionLine, 17);
        expectKind(formatTwo(action("set Pause = Pause * -32769", fixedVariables)), ErrorKind::outOfRange);
        expectKind(formatTwo(set("variable fixed Big = 32768\n\n", "    map.init()\n", "", "")), ErrorKind::outOfRange);
        expectOne(formatTwo(action("set Pause = fixed(40000)", fixedVariables)),
                  ErrorKind::outOfRange,
                  fixedActionLine,
                  23);
        expectClean(formatTwo(action("set Pause = fixed(-32768) + 32767", fixedVariables)));
    }
    SECTION("fixed(n) of a variable is no constant, so it cannot be an initial value") {
        expectOne(
            formatTwo(
                set("variable integer Count = 3\nvariable fixed Pause = fixed(Count)\n\n", "    map.init()\n", "", "")),
            ErrorKind::notConstant,
            4,
            24);
    }
    SECTION("wait takes a fixed number of seconds as an action of format version 2: a decimal, an integer literal, a "
            "fixed variable or expression") {
        expectClean(formatTwo(action("wait(1.5)", fixedVariables)));
        expectClean(formatTwo(action("wait(2)", fixedVariables)));
        expectClean(formatTwo(action("wait(Pause * 2 + Half)", fixedVariables)));
        expectClean(formatTwo(action("wait(fixed(Count))", fixedVariables)));
        expectClean(formatTwo(action("if Count > 1 {\n      wait(Half)\n      set Count = 0\n    }", fixedVariables)));
        expectClean(formatTwo(set("", "    object.did_die()\n", "", "    wait(10)\n    message.all(\"late\")\n")));
    }
    SECTION("format version 1 has no wait") {
        expectOne(action("wait(1)"), ErrorKind::futureSyntax, actionLine, 5);
        const std::vector<Error> errors = errorsOf(action("wait(1)"));
        REQUIRE(errors.size() == 1);
        CHECK(errors.at(0).message == "waits are not in format version 1");
    }
    SECTION("wait's seconds are a fixed number, never an integer expression or another type") {
        expectOne(formatTwo(action("wait(Count)", fixedVariables)), ErrorKind::typeMismatch, fixedActionLine, 10);
        expectKind(formatTwo(action("wait(true)", fixedVariables)), ErrorKind::typeMismatch);
        expectKind(formatTwo(action("wait()", fixedVariables)), ErrorKind::wrongArgumentCount);
        expectKind(formatTwo(action("wait(1.0, 2.0)", fixedVariables)), ErrorKind::wrongArgumentCount);
    }
    SECTION("wait is an action: no value, no condition, no event") {
        expectKind(formatTwo(action("set Pause = wait(1.0)", fixedVariables)), ErrorKind::wrongKind);
        expectKind(formatTwo(set(fixedVariables, "    map.init()\n", "    wait(1.0)\n", "")), ErrorKind::wrongKind);
        expectKind(formatTwo(set(fixedVariables, "    wait(1.0)\n", "", "")), ErrorKind::wrongKind);
    }
}
