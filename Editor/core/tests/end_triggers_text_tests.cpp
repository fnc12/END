// The EndTriggers text form: canonical text round trips (text -> tree -> text), trees round trip
// (tree -> text -> tree, on built and on generated random trees), comments kept where they were,
// ';' between statements, precedence and the negative literal rule, the positions beside the tree
// (Spanned), and every parse error with its line and column.
#include "end_triggers_fixtures.h"

#include "end_triggers/expression_helpers.h"
#include "end_triggers/parser.h"
#include "end_triggers/printer.h"

#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>
#include <random>
#include <string>
#include <string_view>

using namespace etg;
using namespace end_triggers_tests;

namespace {
    const Parser parser;
    const Printer printer;

    template<class T>
    Spanned<T> parsedValue(ParseResult<T>&& parseResult) {
        if (const auto* error = std::get_if<Error>(&parseResult)) {
            FAIL(error->describe());
        }
        return std::move(std::get<Spanned<T>>(parseResult));
    }

    template<class T>
    Error parsedError(const ParseResult<T>& parseResult) {
        const auto* error = std::get_if<Error>(&parseResult);
        REQUIRE(error);
        return *error;
    }

    FunctionId functionId(std::string_view id) {
        const auto found = builtInFunctionTable().findFunction(id);
        REQUIRE(found);
        return *found;
    }

    std::string roundTripExpression(std::string_view text) {
        return printer.print(parsedValue(parser.parseExpression(text)).node);
    }

    // Random trees the text form can carry, from a fixed seed (the same trees on every run).
    class Generator {
      public:
        explicit Generator(std::uint32_t seed) : random(seed) {}

        TriggerMap triggerMap() {
            TriggerMap result;
            // A top-level comment belongs to the item after it, so in the first three groups
            // comments come before an item; the triggers may also end with comments.
            for (int count = this->pick(3); count > 0; --count) {
                this->comments(result.categories);
                result.categories.emplace_back(Category{this->text()});
            }
            for (int count = this->pick(3); count > 0; --count) {
                this->comments(result.variables);
                result.variables.emplace_back(
                    Variable{this->name(), static_cast<ValueType>(this->pick(8)), this->expression(2)});
            }
            for (int count = this->pick(3); count > 0; --count) {
                this->comments(result.predefinedInitialValues);
                result.predefinedInitialValues.emplace_back(
                    PredefinedInitialValue{this->variableReference(2), this->expression(2)});
            }
            for (int count = this->pick(4); count > 0; --count) {
                this->comments(result.triggers);
                result.triggers.emplace_back(this->trigger());
            }
            this->comments(result.triggers);
            return result;
        }

        Trigger trigger() {
            Trigger result;
            result.name = this->text();
            if (this->pick(2)) {
                result.categoryName = this->text();
            }
            for (int count = this->pick(3); count > 0; --count) {
                result.comments.push_back(Comment{this->text()});
            }
            result.enabled = this->pick(4) != 0;
            result.initiallyOn = this->pick(4) != 0;
            for (int count = this->pick(4); count > 0; --count) {
                if (this->pick(4) == 0) {
                    result.events.emplace_back(Comment{this->text()});
                } else {
                    result.events.emplace_back(Event{this->call(2)});
                }
            }
            for (int count = this->pick(4); count > 0; --count) {
                if (this->pick(4) == 0) {
                    result.conditions.emplace_back(Comment{this->text()});
                } else {
                    result.conditions.emplace_back(Condition{this->expression(4)});
                }
            }
            this->actions(result.actions, 3);
            return result;
        }

        Expression expression(int depth) {
            int choice = this->pick(8);
            if (depth <= 0) {
                choice = this->pick(5);
            }
            switch (choice) {
                case 0:
                    return integerLiteral(this->integerValue());
                case 1:
                    return booleanLiteral(this->pick(2) != 0);
                case 2:
                    return textLiteral(this->text());
                case 3:
                    return Expression{this->variableReference(depth - 1)};
                case 4:
                    return Expression{this->call(depth - 1)};
                case 5:
                    if (this->pick(2)) {
                        return unaryOperation(UnaryOperator::negate, this->expression(depth - 1));
                    }
                    return unaryOperation(UnaryOperator::logicalNot, this->expression(depth - 1));
                default:
                    return binaryOperation(static_cast<BinaryOperator>(this->pick(16)),
                                           this->expression(depth - 1),
                                           this->expression(depth - 1));
            }
        }

      private:
        std::mt19937 random;

        int pick(int count) {
            return static_cast<int>(this->random() % static_cast<std::uint32_t>(count));
        }

        template<class Entry>
        void comments(std::vector<Entry>& entries) {
            if (this->pick(3) != 0) {
                return;
            }
            for (int count = 1 + this->pick(2); count > 0; --count) {
                entries.emplace_back(Comment{this->text()});
            }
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

        // Any one-line UTF-8 text: quotes, backslashes, slashes, ';' and leading spaces included.
        std::string text() {
            static constexpr std::array<std::string_view, 16>
                pieces{"a", "Z", " ", "\"", "\\", "/", "//", ";", "-", "{", "}", "\t", "é", "油", "MAP:Hormuz", "x y"};
            std::string result;
            for (int count = this->pick(6); count > 0; --count) {
                result += pieces.at(static_cast<std::size_t>(this->pick(static_cast<int>(pieces.size()))));
            }
            return result;
        }

        std::string name() {
            static constexpr std::array<std::string_view, 6> names{"A",
                                                                   "TensionPoints",
                                                                   "x_1",
                                                                   "min",
                                                                   "_t",
                                                                   "DepositAmount"};
            return std::string(names.at(static_cast<std::size_t>(this->pick(static_cast<int>(names.size())))));
        }

        VariableReference variableReference(int depth) {
            VariableReference result{this->name(), {}};
            int count = 0;
            if (depth > 0) {
                count = this->pick(3);
            }
            for (; count > 0; --count) {
                result.keys.push_back(this->expression(depth - 1));
            }
            return result;
        }

        Call call(int depth) {
            const auto functions = builtInFunctionTable().functions();
            Call result{static_cast<FunctionId>(this->pick(static_cast<int>(functions.size()))), {}};
            int count = 0;
            if (depth > 0) {
                count = this->pick(4);
            }
            for (; count > 0; --count) {
                result.arguments.push_back(this->expression(depth - 1));
            }
            return result;
        }

        void actions(std::vector<Action>& out, int depth) {
            for (int count = this->pick(5); count > 0; --count) {
                int choice = this->pick(3);
                if (depth > 0) {
                    choice = this->pick(4);
                }
                switch (choice) {
                    case 0:
                        out.push_back(Action{this->call(2)});
                        break;
                    case 1:
                        out.push_back(Action{SetVariable{this->variableReference(1), this->expression(3)}});
                        break;
                    case 2:
                        out.push_back(Action{Comment{this->text()}});
                        break;
                    default: {
                        IfThenElse ifThenElse;
                        ifThenElse.conditionExpression = this->expression(3);
                        this->actions(ifThenElse.thenActions, depth - 1);
                        this->actions(ifThenElse.elseActions, depth - 1);
                        out.push_back(Action{std::move(ifThenElse)});
                        break;
                    }
                }
            }
        }
    };
}

TEST_CASE("end triggers: the design's example round trips", "[end_triggers]") {
    const Spanned<TriggerMap> spannedTriggerMap = parsedValue(parser.parseTriggerMap(designExample));
    const TriggerMap& triggerMap = spannedTriggerMap.node;
    CHECK(triggerMap.formatVersion == 1);
    REQUIRE(triggerMap.categories.size() == 1);
    REQUIRE(triggerMap.variables.size() == 2);
    REQUIRE(triggerMap.triggers.size() == 2);
    const Trigger& fighting = std::get<Trigger>(triggerMap.triggers.at(0));
    CHECK(fighting.name == "Strait fighting");
    CHECK(fighting.categoryName == "Oil");
    REQUIRE(fighting.comments.size() == 1);
    CHECK(fighting.comments.at(0).text == "A ship or a unit dies in the strait: tension rises.");
    REQUIRE(fighting.events.size() == 1);
    CHECK(std::get<Event>(fighting.events.at(0)).call.functionId == functionId("unit.dies"));
    CHECK(fighting.conditions.size() == 2);
    const Trigger& income = std::get<Trigger>(triggerMap.triggers.at(1));
    REQUIRE(income.actions.size() == 3);
    const auto& ifThenElse = std::get<IfThenElse>(income.actions.at(2).node);
    CHECK(ifThenElse.thenActions.size() == 1);
    REQUIRE(ifThenElse.elseActions.size() == 1);
    CHECK(std::get<Comment>(ifThenElse.elseActions.at(0).node).text == "nothing");

    CHECK(printer.print(triggerMap) == designExample);
}

TEST_CASE("end triggers: the Hormuz tension set round trips", "[end_triggers]") {
    const Spanned<TriggerMap> spannedTriggerMap = parsedValue(parser.parseTriggerMap(hormuzTension));
    const TriggerMap& triggerMap = spannedTriggerMap.node;
    CHECK(triggerMap.triggers.size() == 6);
    // The comment at the top belongs to the categories after it.
    REQUIRE(triggerMap.categories.size() == 3);
    CHECK(std::holds_alternative<Comment>(triggerMap.categories.at(0)));
    CHECK(printer.print(triggerMap) == hormuzTension);
    // One trigger alone, as a row of the map file stores it.
    const Trigger& oilPrice = std::get<Trigger>(triggerMap.triggers.at(4));
    const std::string row = printer.print(oilPrice);
    const Spanned<Trigger> single = parsedValue(parser.parseTrigger(row));
    CHECK(single.node == oilPrice);
    CHECK(printer.print(single.node) == row);
}

TEST_CASE("end triggers: tree -> text -> tree on random trees", "[end_triggers]") {
    for (std::uint32_t seed = 1; seed <= 400; ++seed) {
        Generator generator(seed);
        const TriggerMap triggerMap = generator.triggerMap();
        const std::string text = printer.print(triggerMap);
        INFO("seed " << seed << "\n" << text);
        const Spanned<TriggerMap> parsed = parsedValue(parser.parseTriggerMap(text));
        REQUIRE(parsed.node == triggerMap);
        REQUIRE(printer.print(parsed.node) == text);
    }
    for (std::uint32_t seed = 1; seed <= 2000; ++seed) {
        Generator generator(seed);
        const Expression expression = generator.expression(6);
        const std::string text = printer.print(expression);
        INFO("seed " << seed << ": " << text);
        REQUIRE(parsedValue(parser.parseExpression(text)).node == expression);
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
             "\"say \\\"hi\\\" \\\\ // ; 油\"",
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
    CHECK(roundTripExpression("a/b") == "a / b");
    CHECK(roundTripExpression("min( a ,b )") == "min(a, b)");
    CHECK(roundTripExpression("(a + b) + c") == "a + b + c");

    // The tree: "-5" is a literal, "-(5)" a negation; * binds tighter than +.
    CHECK(std::holds_alternative<IntegerLiteral>(parsedValue(parser.parseExpression("-5")).node.node));
    CHECK(std::holds_alternative<UnaryOperation>(parsedValue(parser.parseExpression("-(5)")).node.node));
    CHECK(parsedValue(parser.parseExpression("1 + 2 * 3")).node ==
          binaryOperation(BinaryOperator::add,
                          integerLiteral(1),
                          binaryOperation(BinaryOperator::multiply, integerLiteral(2), integerLiteral(3))));
    CHECK(parsedValue(parser.parseExpression("not a < b")).node ==
          unaryOperation(UnaryOperator::logicalNot,
                         binaryOperation(BinaryOperator::less, variableReference("a"), variableReference("b"))));
    // Built trees get the parentheses they need.
    CHECK(printer.print(binaryOperation(
              BinaryOperator::subtract,
              variableReference("a"),
              binaryOperation(BinaryOperator::add, variableReference("b"), variableReference("c")))) == "a - (b + c)");
    CHECK(printer.print(unaryOperation(UnaryOperator::negate, integerLiteral(-5))) == "-(-5)");
    CHECK(printer.print(binaryOperation(BinaryOperator::less,
                                        binaryOperation(BinaryOperator::less, integerLiteral(1), integerLiteral(2)),
                                        booleanLiteral(true))) == "(1 < 2) < true");
}

TEST_CASE("end triggers: comments, flags and blank lines", "[end_triggers]") {
    constexpr std::string_view canonical = R"(etg 1

// the flags
variable boolean Ready = false

initial DepositAmount[unit_type("TechOilDerrick")] = 150

// before the trigger
trigger "Lines" disabled initially_off {
  // first line
  //
  //  indented
  events {
    // unit.dies()
    time.every(5)
  }
  conditions {
    // -x < 0
    -x < 0
  }
  actions {
    // off
    // set Ready = true
    if Ready {
    } else {
      // if not Ready {
      message.all("a")
      // }
    }
  }
}

// the end
)";
    const Spanned<TriggerMap> spannedTriggerMap = parsedValue(parser.parseTriggerMap(canonical));
    const TriggerMap& triggerMap = spannedTriggerMap.node;
    REQUIRE(triggerMap.variables.size() == 2);
    CHECK(std::get<Comment>(triggerMap.variables.at(0)).text == "the flags");
    REQUIRE(triggerMap.triggers.size() == 3);
    CHECK(std::get<Comment>(triggerMap.triggers.at(0)).text == "before the trigger");
    CHECK(std::get<Comment>(triggerMap.triggers.at(2)).text == "the end");
    const Trigger& trigger = std::get<Trigger>(triggerMap.triggers.at(1));
    CHECK_FALSE(trigger.enabled);
    CHECK_FALSE(trigger.initiallyOn);
    REQUIRE(trigger.comments.size() == 3);
    CHECK(trigger.comments.at(0).text == "first line");
    CHECK(trigger.comments.at(1).text.empty());
    CHECK(trigger.comments.at(2).text == " indented");
    // A line turned off is a comment: it says nothing to the game.
    REQUIRE(trigger.events.size() == 2);
    CHECK(std::get<Comment>(trigger.events.at(0)).text == "unit.dies()");
    CHECK(std::holds_alternative<Event>(trigger.events.at(1)));
    REQUIRE(trigger.conditions.size() == 2);
    CHECK(std::get<Comment>(trigger.conditions.at(0)).text == "-x < 0");
    REQUIRE(trigger.actions.size() == 3);
    CHECK(std::get<Comment>(trigger.actions.at(1).node).text == "set Ready = true");
    const auto& ifThenElse = std::get<IfThenElse>(trigger.actions.at(2).node);
    CHECK(ifThenElse.thenActions.empty());
    REQUIRE(ifThenElse.elseActions.size() == 3);
    CHECK(std::get<Comment>(ifThenElse.elseActions.at(2).node).text == "}");
    CHECK(printer.print(triggerMap) == canonical);

    // Blank lines, CRLF line ends, tabs and any order of the top-level items read the same; a
    // top-level comment moves with the item after it.
    constexpr std::string_view loose = "\r\n\r\netg 1\r\n"
                                       "initial  DepositAmount[unit_type(\"TechOilDerrick\")]=150\r\n\r\n"
                                       "// the flags\r\nvariable boolean Ready = false\r\n\r\n"
                                       "// before the trigger\r\n\r\n"
                                       "trigger \"Lines\" initially_off disabled {\r\n"
                                       "// first line\r\n//\r\n//  indented\r\n\r\n"
                                       "events {\r\n// unit.dies()\r\n\ttime.every( 5 )\r\n}\r\n\r\n"
                                       "conditions {\r\n// -x < 0\r\n-x <0\r\n}\r\n"
                                       "actions {\r\n// off\r\n// set Ready = true\r\nif Ready {\r\n} else {\r\n"
                                       "// if not Ready {\r\nmessage.all(\"a\")\r\n// }\r\n}\r\n}\r\n}\r\n\r\n"
                                       "// the end\r\n";
    CHECK(printer.print(parsedValue(parser.parseTriggerMap(loose)).node) == canonical);

    // A text with only comments: they are at the end, in the triggers.
    const Spanned<TriggerMap> onlyComments = parsedValue(parser.parseTriggerMap("etg 1\n// a\n// b\n"));
    CHECK(onlyComments.node.triggers.size() == 2);
    CHECK(printer.print(onlyComments.node) == "etg 1\n\n// a\n// b\n");
}

TEST_CASE("end triggers: ';' between statements on one line", "[end_triggers]") {
    constexpr std::string_view canonical = R"(etg 1

category "A"
category "B"

variable integer X = 0
variable integer Y = 1

trigger "T" {
  events {
    map.init()
    unit.dies()
  }
  conditions {
    X < 1
    Y > 0
  }
  actions {
    set X = 1
    set Y = 2
    if X == 1 {
      set X = 2
      message.all("a; b")
    }
    set Y = 3
  }
}

trigger "U" {
  events {
  }
  actions {
  }
}
)";
    constexpr std::string_view compact = "etg 1\n"
                                         "category \"A\"; category \"B\";\n"
                                         "variable integer X = 0; variable integer Y = 1\n"
                                         "trigger \"T\" {\n"
                                         "  events {\n"
                                         "    map.init(); unit.dies()\n"
                                         "  }\n"
                                         "  conditions {\n"
                                         "    X < 1; Y > 0;\n"
                                         "  }\n"
                                         "  actions {\n"
                                         "    set X = 1; set Y = 2\n"
                                         "    if X == 1 {\n"
                                         "      set X = 2; message.all(\"a; b\")\n"
                                         "    }; set Y = 3\n"
                                         "  }\n"
                                         "}; trigger \"U\" {\n"
                                         "  events {\n"
                                         "  }\n"
                                         "  actions {\n"
                                         "  }\n"
                                         "}\n";
    const Spanned<TriggerMap> parsedCanonical = parsedValue(parser.parseTriggerMap(canonical));
    CHECK(printer.print(parsedCanonical.node) == canonical);
    // The printer writes one statement per line: the compact text prints as the canonical one.
    const Spanned<TriggerMap> parsedCompact = parsedValue(parser.parseTriggerMap(compact));
    CHECK(parsedCompact.node == parsedCanonical.node);
    CHECK(printer.print(parsedCompact.node) == canonical);
    // Same meaning, other positions.
    CHECK_FALSE(parsedCompact == parsedCanonical);
    const SourceSpanTree& actionsTree = parsedCompact.sourceSpanTree.part(3).part(0).part(3);
    CHECK(actionsTree.part(0).sourceSpan == SourceSpan{12, 5, 9});
    CHECK(actionsTree.part(1).sourceSpan == SourceSpan{12, 16, 9});
    CHECK(actionsTree.part(3).sourceSpan == SourceSpan{15, 8, 9});
}

TEST_CASE("end triggers: positions are beside the tree", "[end_triggers]") {
    const Spanned<Expression> sum = parsedValue(parser.parseExpression("min(1, x) + 20"));
    CHECK(sum.sourceSpanTree.sourceSpan == SourceSpan{1, 1, 14});
    REQUIRE(sum.sourceSpanTree.parts.size() == 2);
    const SourceSpanTree& minimumTree = sum.sourceSpanTree.part(0);
    CHECK(minimumTree.sourceSpan.length == 9);
    CHECK(minimumTree.part(1).sourceSpan == SourceSpan{1, 8, 1});
    CHECK(sum.sourceSpanTree.part(1).sourceSpan == SourceSpan{1, 13, 2});

    // Equal nodes written in other places: the nodes compare equal, the spanned values do not.
    const Spanned<Expression> spaced = parsedValue(parser.parseExpression("min( 1 , x )+20"));
    CHECK(spaced.node == sum.node);
    CHECK_FALSE(spaced == sum);
    CHECK(parsedValue(parser.parseExpression("min(1, x) + 20")) == sum);

    const Spanned<TriggerMap> spannedTriggerMap = parsedValue(parser.parseTriggerMap(designExample));
    const SourceSpanTree& incomeTree = spannedTriggerMap.sourceSpanTree.part(3).part(1);
    CHECK(incomeTree.sourceSpan == SourceSpan{22, 1, 7});
    CHECK(incomeTree.part(1).part(0).sourceSpan == SourceSpan{24, 5, 13});
    const SourceSpanTree& setTree = incomeTree.part(3).part(1);
    CHECK(setTree.sourceSpan.line == 28);
    CHECK(setTree.part(1).sourceSpan.column == 54);
    const SourceSpanTree& ifTree = incomeTree.part(3).part(2);
    CHECK(ifTree.part(2).part(0).sourceSpan == SourceSpan{32, 7, 10});  // "// nothing"
}

TEST_CASE("end triggers: parse errors", "[end_triggers]") {
    const std::string header = "etg 1\n";
    const auto actions = [](std::string_view body) {
        return "etg 1\ntrigger \"T\" {\n  events {\n  }\n  actions {\n    " + std::string(body) + "\n  }\n}\n";
    };
    const std::string deep = std::string(300, '(') + "1" + std::string(300, ')');

    const auto expectFile = [](std::string_view text, ErrorKind errorKind, std::uint32_t line, std::uint32_t column) {
        INFO(text);
        const Error error = parsedError(parser.parseTriggerMap(text));
        INFO(error.describe());
        CHECK(error.errorKind == errorKind);
        CHECK(error.sourceSpan.line == line);
        CHECK(error.sourceSpan.column == column);
        CHECK_FALSE(error.message.empty());
    };
    const auto expectExpression = [](std::string_view text, ErrorKind errorKind, std::uint32_t column) {
        INFO(text);
        const Error error = parsedError(parser.parseExpression(text));
        INFO(error.describe());
        CHECK(error.errorKind == errorKind);
        CHECK(error.sourceSpan.line == 1);
        CHECK(error.sourceSpan.column == column);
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
    expectFile(actions("// bad \xc3"), ErrorKind::invalidUtf8, 6, 12);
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
    // '#' is no comment.
    expectFile(header + "# notes\n", ErrorKind::unexpectedCharacter, 2, 1);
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

    // Comments: on a line of their own, not between the blocks of a trigger.
    expectFile(actions("message.all(\"a\") // why"), ErrorKind::unexpectedToken, 6, 22);
    expectFile(header + "category \"A\" // why\n", ErrorKind::unexpectedToken, 2, 14);
    expectFile("etg 1\ntrigger \"T\" {\n  events {\n  }\n  // no\n  actions {\n  }\n}\n",
               ErrorKind::unexpectedToken,
               5,
               3);
    expectFile("etg 1\ntrigger \"T\" {\n  events {\n  }\n  actions {\n  }\n  // no\n}\n",
               ErrorKind::unexpectedToken,
               7,
               3);
    expectExpression("1 // one", ErrorKind::unexpectedToken, 3);

    // ';' separates statements; it is not an empty statement and does not end a block.
    expectFile(actions("set X = 1;; set Y = 2"), ErrorKind::unexpectedToken, 6, 15);
    expectFile(actions("; set X = 1"), ErrorKind::unexpectedToken, 6, 5);
    expectFile(actions("set X = 1; }"), ErrorKind::unexpectedToken, 6, 16);
    expectFile(actions("set X = 1; // why"), ErrorKind::unexpectedToken, 6, 16);
    expectFile("etg 1\ntrigger \"T\" {\n  events {;\n  }\n  actions {\n  }\n}\n", ErrorKind::unexpectedToken, 3, 11);
    expectExpression("1; 2", ErrorKind::unexpectedToken, 2);

    // Structure: an if's else on the line of its '}', the closing braces, the end of the text.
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
    CHECK(parsedError(parser.parseTrigger("trigger \"A\" {\n  events {\n  }\n  actions {\n  }\n}\ntrigger"))
              .sourceSpan.line == 7);
}
