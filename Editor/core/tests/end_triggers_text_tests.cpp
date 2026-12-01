// The EndTriggers text form: canonical text round trips (text -> tree -> text), trees round trip
// (tree -> text -> tree, on built and on generated random trees), precedence and the negative
// literal rule, and every parse error with its line and column.
#include "end_triggers_fixtures.h"

#include "end_triggers/text_form.h"

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <random>
#include <string>
#include <string_view>

using namespace etg;
using namespace end_triggers_tests;

namespace {
    template<class T>
    T parsedValue(Parsed<T>&& parsed) {
        if (const auto* error = std::get_if<Error>(&parsed)) {
            FAIL(error->describe());
        }
        return std::move(std::get<T>(parsed));
    }

    template<class T>
    Error parsedError(const Parsed<T>& parsed) {
        const auto* error = std::get_if<Error>(&parsed);
        REQUIRE(error);
        return *error;
    }

    FunctionId id(std::string_view name) {
        const auto found = functionTable().find(name);
        REQUIRE(found);
        return *found;
    }

    std::string roundTripExpression(std::string_view text) {
        return toText(parsedValue(parseExpression(text)));
    }

    // Random trees the text form can carry, from a fixed seed (the same trees on every run).
    class Generator {
      public:
        explicit Generator(std::uint32_t seed) : random(seed) {}

        TriggerMap map() {
            TriggerMap result;
            for (int i = this->pick(3); i > 0; --i) {
                result.categories.push_back(Category{this->text()});
            }
            for (int i = this->pick(3); i > 0; --i) {
                result.variables.push_back(
                    Variable{this->name(), static_cast<ValueType>(this->pick(8)), this->expression(2)});
            }
            for (int i = this->pick(3); i > 0; --i) {
                result.predefinedInitials.push_back(PredefinedInitial{this->variableRef(2), this->expression(2)});
            }
            for (int i = this->pick(4); i > 0; --i) {
                result.triggers.push_back(this->trigger());
            }
            return result;
        }

        Trigger trigger() {
            Trigger result;
            result.name = this->text();
            result.category = this->pick(2) ? this->text() : std::string();
            for (int i = this->pick(3); i > 0; --i) {
                if (!result.comment.empty() || this->pick(2)) {
                    result.comment += '\n';
                }
                result.comment += this->text();
            }
            result.enabled = this->pick(4) != 0;
            result.initiallyOn = this->pick(4) != 0;
            for (int i = this->pick(4); i > 0; --i) {
                result.events.push_back(Event{this->call(2), this->pick(4) != 0});
            }
            for (int i = this->pick(4); i > 0; --i) {
                result.conditions.push_back(Condition{this->expression(4), this->pick(4) != 0});
            }
            this->actions(result.actions, 3);
            return result;
        }

        Expression expression(int depth) {
            const int choice = depth <= 0 ? this->pick(5) : this->pick(8);
            switch (choice) {
                case 0:
                    return integer(this->integerValue());
                case 1:
                    return boolean(this->pick(2) != 0);
                case 2:
                    return etg::text(this->text());
                case 3:
                    return Expression{this->variableRef(depth - 1)};
                case 4:
                    return Expression{this->call(depth - 1)};
                case 5:
                    return unary(this->pick(2) ? UnaryOp::neg : UnaryOp::not_, this->expression(depth - 1));
                default:
                    return binary(static_cast<BinaryOp>(this->pick(16)),
                                  this->expression(depth - 1),
                                  this->expression(depth - 1));
            }
        }

      private:
        std::mt19937 random;

        int pick(int count) {
            return static_cast<int>(this->random() % static_cast<std::uint32_t>(count));
        }

        std::int32_t integerValue() {
            switch (this->pick(6)) {
                case 0:
                    return INT32_MIN;
                case 1:
                    return INT32_MAX;
                case 2:
                    return 0;
                case 3:
                    return -1 - this->pick(100);
                default:
                    return static_cast<std::int32_t>(this->random());
            }
        }

        // Any one-line UTF-8 text, quotes, backslashes, '#' and leading spaces included.
        std::string text() {
            static constexpr std::string_view pieces[] =
                {"a", "Z", " ", "\"", "\\", "#", "-", "{", "}", "\t", "é", "油", "MAP:Hormuz", "x y"};
            std::string result;
            for (int i = this->pick(6); i > 0; --i) {
                result += pieces[this->pick(static_cast<int>(std::size(pieces)))];
            }
            return result;
        }

        std::string name() {
            static constexpr std::string_view names[] = {"A", "TensionPoints", "x_1", "min", "_t", "DepositAmount"};
            return std::string(names[this->pick(static_cast<int>(std::size(names)))]);
        }

        VariableRef variableRef(int depth) {
            VariableRef result{this->name(), {}};
            for (int i = depth > 0 ? this->pick(3) : 0; i > 0; --i) {
                result.keys.push_back(this->expression(depth - 1));
            }
            return result;
        }

        Call call(int depth) {
            const auto& functions = functionTable().functions;
            Call result{static_cast<FunctionId>(this->pick(static_cast<int>(functions.size()))), {}};
            for (int i = this->pick(depth > 0 ? 4 : 1); i > 0; --i) {
                result.arguments.push_back(this->expression(depth - 1));
            }
            return result;
        }

        void actions(std::vector<Action>& out, int depth) {
            for (int i = this->pick(5); i > 0; --i) {
                Action action;
                action.enabled = this->pick(4) != 0;
                switch (depth > 0 ? this->pick(4) : this->pick(3)) {
                    case 0:
                        action.node = ActionCall{this->call(2)};
                        break;
                    case 1:
                        action.node = SetVariable{this->variableRef(1), this->expression(3)};
                        break;
                    case 2:
                        action.node = Comment{this->text()};
                        break;
                    default: {
                        IfThenElse branch;
                        branch.condition = this->expression(3);
                        this->actions(branch.then, depth - 1);
                        this->actions(branch.otherwise, depth - 1);
                        action.node = std::move(branch);
                        break;
                    }
                }
                out.push_back(std::move(action));
            }
        }
    };
}

TEST_CASE("end triggers: the design's example round trips", "[end_triggers]") {
    const TriggerMap map = parsedValue(parseFile(designExample));
    CHECK(map.formatVersion == 1);
    REQUIRE(map.categories.size() == 1);
    REQUIRE(map.variables.size() == 2);
    REQUIRE(map.triggers.size() == 2);
    const Trigger& fighting = map.triggers[0];
    CHECK(fighting.name == "Strait fighting");
    CHECK(fighting.category == "Oil");
    CHECK(fighting.comment == "A ship or a unit dies in the strait: tension rises.");
    REQUIRE(fighting.events.size() == 1);
    CHECK(fighting.events[0].call.function == id("unit.dies"));
    CHECK(fighting.conditions.size() == 2);
    REQUIRE(map.triggers[1].actions.size() == 3);
    const auto& branch = std::get<IfThenElse>(map.triggers[1].actions[2].node);
    CHECK(branch.then.size() == 1);
    REQUIRE(branch.otherwise.size() == 1);
    CHECK(std::get<Comment>(branch.otherwise[0].node).text == "nothing");

    CHECK(toText(map) == designExample);
}

TEST_CASE("end triggers: the Hormuz tension set round trips", "[end_triggers]") {
    const TriggerMap map = parsedValue(parseFile(hormuzTension));
    CHECK(map.triggers.size() == 6);
    CHECK(toText(map) == hormuzTension);
    // One trigger alone, as a row of the map file stores it.
    const std::string row = toText(map.triggers[4]);
    const Trigger single = parsedValue(parseTrigger(row));
    CHECK(single == map.triggers[4]);
    CHECK(toText(single) == row);
}

TEST_CASE("end triggers: tree -> text -> tree on random trees", "[end_triggers]") {
    for (std::uint32_t seed = 1; seed <= 400; ++seed) {
        Generator generator(seed);
        const TriggerMap map = generator.map();
        const std::string text = toText(map);
        INFO("seed " << seed << "\n" << text);
        const TriggerMap parsed = parsedValue(parseFile(text));
        REQUIRE(parsed == map);
        REQUIRE(toText(parsed) == text);
    }
    for (std::uint32_t seed = 1; seed <= 2000; ++seed) {
        Generator generator(seed);
        const Expression expression = generator.expression(6);
        const std::string text = toText(expression);
        INFO("seed " << seed << ": " << text);
        REQUIRE(parsedValue(parseExpression(text)) == expression);
    }
}

TEST_CASE("end triggers: precedence and parentheses", "[end_triggers]") {
    // Canonical text prints back as it was.
    for (const std::string_view text: {
             "1 + 2 * 3",
             "(1 + 2) * 3",
             "a - (b - c)",
             "a - b - c",
             "a + (b + c)",
             "a &+ b &* c",
             "(a &- b) &* c",
             "a / b % c",
             "a % (b / c)",
             "-5",
             "-2147483648",
             "2147483647",
             "-(5)",
             "-(-5)",
             "-x",
             "-(-x)",
             "-(a + b)",
             "-min(a, b)",
             "a - -5",
             "a * -x",
             "not a",
             "not not a",
             "not a and b",
             "not (a and b)",
             "not a < b",
             "(not a) == b",
             "a or b and c",
             "(a or b) and c",
             "(a < b) == c",
             "a == (b == c)",
             "(a < b) == (c < d)",
             "-(not a)",
             "DepositAmount[unit_type(\"TechOilDerrick\")] + 1",
             "Keys[1, a + b]",
             "\"say \\\"hi\\\" \\\\ 油\"",
             "true or false",
             "clamp(x, 0, 10)",
         }) {
        CHECK(roundTripExpression(text) == text);
    }
    // Other spellings print canonically.
    CHECK(roundTripExpression("((a))") == "a");
    CHECK(roundTripExpression("1+2*3") == "1 + 2 * 3");
    CHECK(roundTripExpression("- 5") == "-(5)");
    CHECK(roundTripExpression("a-5") == "a - 5");
    CHECK(roundTripExpression("a&-5") == "a &- 5");
    CHECK(roundTripExpression("min( a ,b )") == "min(a, b)");
    CHECK(roundTripExpression("(a + b) + c") == "a + b + c");

    // The tree: "-5" is a literal, "-(5)" a negation; * binds tighter than +.
    CHECK(std::holds_alternative<IntegerLiteral>(parsedValue(parseExpression("-5")).node));
    CHECK(std::holds_alternative<Unary>(parsedValue(parseExpression("-(5)")).node));
    CHECK(parsedValue(parseExpression("1 + 2 * 3")) ==
          binary(BinaryOp::add, integer(1), binary(BinaryOp::mul, integer(2), integer(3))));
    CHECK(parsedValue(parseExpression("not a < b")) ==
          unary(UnaryOp::not_, binary(BinaryOp::lt, variable("a"), variable("b"))));
    // Built trees get the parentheses they need.
    CHECK(toText(binary(BinaryOp::sub, variable("a"), binary(BinaryOp::add, variable("b"), variable("c")))) ==
          "a - (b + c)");
    CHECK(toText(unary(UnaryOp::neg, integer(-5))) == "-(-5)");
    CHECK(toText(binary(BinaryOp::lt, binary(BinaryOp::lt, integer(1), integer(2)), boolean(true))) ==
          "(1 < 2) < true");
}

TEST_CASE("end triggers: lines, flags, comments and blank lines", "[end_triggers]") {
    constexpr std::string_view canonical = R"(etg 1

variable boolean Ready = false

initial DepositAmount[unit_type("TechOilDerrick")] = 150

trigger "Lines" disabled initially_off {
  # first line
  #
  #  indented
  events {
    - unit.dies()
    time.every(5)
  }
  conditions {
    - -x < 0
    -x < 0
  }
  actions {
    - # off
    - set Ready = true
    if Ready {
    } else {
      - if not Ready {
        message.all("a")
      }
    }
  }
}
)";
    const TriggerMap map = parsedValue(parseFile(canonical));
    const Trigger& trigger = map.triggers.at(0);
    CHECK_FALSE(trigger.enabled);
    CHECK_FALSE(trigger.initiallyOn);
    CHECK(trigger.comment == "first line\n\n indented");
    CHECK_FALSE(trigger.events[0].enabled);
    CHECK(trigger.events[1].enabled);
    // "- " disables the line; "-x" is a negation.
    CHECK_FALSE(trigger.conditions[0].enabled);
    CHECK(trigger.conditions[1].enabled);
    CHECK(trigger.conditions[0].test == trigger.conditions[1].test);
    CHECK_FALSE(trigger.actions[0].enabled);
    CHECK(std::get<Comment>(trigger.actions[0].node).text == "off");
    CHECK(toText(map) == canonical);

    // Blank lines, CRLF line ends, tabs and any order of the top-level items read the same.
    constexpr std::string_view loose = "\r\n\r\netg 1\r\n"
                                       "initial  DepositAmount[unit_type(\"TechOilDerrick\")]=150\r\n"
                                       "variable boolean Ready = false\r\n\r\n"
                                       "trigger \"Lines\" initially_off disabled {\r\n"
                                       "# first line\r\n#\r\n#  indented\r\n\r\n"
                                       "events {\r\n- unit.dies()\r\n\ttime.every( 5 )\r\n}\r\n\r\n"
                                       "conditions {\r\n-\t-x<0\r\n-x <0\r\n}\r\n"
                                       "actions {\r\n- # off\r\n- set Ready=true\r\nif Ready {\r\n} else {\r\n"
                                       "- if not Ready {\r\nmessage.all(\"a\")\r\n}\r\n}\r\n}\r\n}\r\n\r\n";
    CHECK(toText(parsedValue(parseFile(loose))) == canonical);
}

TEST_CASE("end triggers: spans", "[end_triggers]") {
    const Expression sum = parsedValue(parseExpression("min(1, x) + 20"));
    CHECK(sum.span.line == 1);
    CHECK(sum.span.column == 1);
    CHECK(sum.span.length == 14);
    const auto& node = std::get<Binary>(sum.node);
    CHECK(node.left->span.length == 9);
    CHECK(node.right->span.column == 13);
    CHECK(node.right->span.length == 2);

    const TriggerMap map = parsedValue(parseFile(designExample));
    const Trigger& trigger = map.triggers[1];
    CHECK(trigger.span.line == 22);
    CHECK(trigger.events[0].span.line == 24);
    CHECK(trigger.events[0].span.column == 5);
    CHECK(trigger.actions[1].span.line == 28);
    const auto& set = std::get<SetVariable>(trigger.actions[1].node);
    CHECK(set.value.span.column == 54);
}

TEST_CASE("end triggers: parse errors", "[end_triggers]") {
    const std::string header = "etg 1\n";
    const auto actions = [](std::string_view body) {
        return "etg 1\ntrigger \"T\" {\n  events {\n  }\n  actions {\n    " + std::string(body) + "\n  }\n}\n";
    };
    const std::string deep = std::string(300, '(') + "1" + std::string(300, ')');

    const auto expectFile = [](const std::string& text, ErrorKind kind, std::uint32_t line, std::uint32_t column) {
        INFO(text);
        const Error error = parsedError(parseFile(text));
        INFO(error.describe());
        CHECK(error.kind == kind);
        CHECK(error.span.line == line);
        CHECK(error.span.column == column);
        CHECK_FALSE(error.message.empty());
    };
    const auto expectExpression = [](const std::string& text, ErrorKind kind, std::uint32_t column) {
        INFO(text);
        const Error error = parsedError(parseExpression(text));
        INFO(error.describe());
        CHECK(error.kind == kind);
        CHECK(error.span.line == 1);
        CHECK(error.span.column == column);
    };

    expectFile(header + "category \"A\" $\n", ErrorKind::unexpectedCharacter, 2, 14);
    expectExpression("a ! b", ErrorKind::unexpectedCharacter, 3);
    expectExpression("a & b", ErrorKind::unexpectedCharacter, 3);
    expectExpression("\"open", ErrorKind::unterminatedText, 1);
    expectFile(header + "category \"A\n\"\n", ErrorKind::unterminatedText, 2, 10);
    expectExpression("\"a\\nb\"", ErrorKind::invalidEscape, 3);
    expectExpression("\"a\xff\"", ErrorKind::invalidUtf8, 3);
    expectExpression("\"\xed\xa0\x80\"", ErrorKind::invalidUtf8, 2);  // a surrogate
    expectExpression("\"\xc0\xaf\"", ErrorKind::invalidUtf8, 2);  // overlong
    expectFile(actions("# bad \xc3"), ErrorKind::invalidUtf8, 6, 11);
    expectExpression("2147483648", ErrorKind::integerTooLarge, 1);
    expectExpression("1 + -2147483649", ErrorKind::integerTooLarge, 5);
    expectExpression("99999999999999999999999", ErrorKind::integerTooLarge, 1);
    expectFile("etg 2\n", ErrorKind::unsupportedVersion, 1, 5);
    expectFile("etg 0\n", ErrorKind::unsupportedVersion, 1, 5);
    expectFile("trigger \"T\" {\n}\n", ErrorKind::unexpectedToken, 1, 1);
    expectFile(header + "variable real X = 0\n", ErrorKind::unknownType, 2, 10);
    expectFile(header + "variable integer X 0\n", ErrorKind::unexpectedToken, 2, 20);
    expectFile(header + "variable integer and = 0\n", ErrorKind::unexpectedToken, 2, 18);
    expectFile(header + "variable integer X = 0 1\n", ErrorKind::unexpectedToken, 2, 24);
    expectFile(header + "# notes\n", ErrorKind::unexpectedToken, 2, 1);
    expectFile(header + "banana\n", ErrorKind::unexpectedToken, 2, 1);
    expectFile(actions("explode(1)"), ErrorKind::unknownFunction, 6, 5);
    expectExpression("1 + nothing.here(2)", ErrorKind::unknownFunction, 5);
    expectExpression("unit.dies", ErrorKind::unexpectedToken, 10);
    expectFile(header + "trigger \"T\" disabled initially_off disabled {\n}\n", ErrorKind::duplicateFlag, 2, 36);
    expectFile(header + "variable integer Kills[8] = 0\n", ErrorKind::futureSyntax, 2, 23);
    expectFile(actions("for each integer A from 1 to 10 {"), ErrorKind::futureSyntax, 6, 5);
    expectFile(actions("wait(2)"), ErrorKind::futureSyntax, 6, 5);
    expectExpression("a < b < c", ErrorKind::chainedComparison, 7);
    expectExpression("a == b != c", ErrorKind::chainedComparison, 8);
    expectExpression(deep, ErrorKind::tooDeep, 201);
    expectExpression(std::string(300, '-') + "x", ErrorKind::tooDeep, 200);

    // Structure: comments only at the trigger's start and among actions, else on its own line,
    // the closing braces, the end of the text.
    expectFile("etg 1\ntrigger \"T\" {\n  events {\n    # no\n  }\n  actions {\n  }\n}\n",
               ErrorKind::unexpectedToken,
               4,
               5);
    expectFile(
        "etg 1\ntrigger \"T\" {\n  events {\n  }\n  actions {\n    if true {\n    }\n    else {\n    }\n  }\n}\n",
        ErrorKind::unexpectedToken,
        8,
        5);
    expectFile("etg 1\ntrigger \"T\" {\n  events {\n  }\n  actions {\n", ErrorKind::unexpectedToken, 6, 1);
    expectFile("etg 1\ntrigger \"T\" {\n  events { unit.dies() }\n  actions {\n  }\n}\n",
               ErrorKind::unexpectedToken,
               3,
               12);
    expectFile(actions("set = 1"), ErrorKind::unexpectedToken, 6, 9);
    expectFile(actions("set X 1"), ErrorKind::unexpectedToken, 6, 11);
    expectFile(actions("X = 1"), ErrorKind::unexpectedToken, 6, 7);
    expectFile(actions("message.all(\"a\" \"b\")"), ErrorKind::unexpectedToken, 6, 21);
    expectExpression("DepositAmount[]", ErrorKind::unexpectedToken, 15);
    expectExpression("(1 + 2", ErrorKind::unexpectedToken, 7);
    expectExpression("1 +", ErrorKind::unexpectedToken, 4);
    expectExpression("1 2", ErrorKind::unexpectedToken, 3);
    CHECK(parsedError(parseTrigger("trigger \"A\" {\n  events {\n  }\n  actions {\n  }\n}\ntrigger")).span.line == 7);
}
