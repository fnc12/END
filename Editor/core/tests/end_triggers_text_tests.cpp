// The EndTriggers text form: canonical text round trips (text -> tree -> text), trees round trip
// (tree -> text -> tree, on built and on generated random trees), comments kept where they were,
// ';' between statements, precedence and the negative literal rule, the positions of every node
// (Spanned) and the two comparisons (== with positions, compareNodes without), and every parse
// error with its line and column.
#include "end_triggers_fixtures.h"

#include "end_triggers/expression_helpers.h"
#include "end_triggers/parser.h"
#include "end_triggers/printer.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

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

    // A node built in code: written nowhere, so its span is empty.
    template<class T>
    Spanned<T> unplaced(T node) {
        return Spanned<T>{{}, std::move(node)};
    }

    std::string roundTripExpression(std::string_view text) {
        return printer.print(parsedValue(parser.parseExpression(text)).node);
    }

    // Random trees the text form can carry, from a fixed seed (the same trees on every run).
    class Generator {
      public:
        explicit Generator(std::uint32_t seed) : random(seed) {}

        Spanned<TriggerMap> triggerMap() {
            Spanned<TriggerMap> spannedResult;
            TriggerMap& result = spannedResult.node;
            // A top-level comment belongs to the item after it, so in the first three groups
            // comments come before an item; the triggers may also end with comments.
            for (int count = this->pick(3); count > 0; --count) {
                this->comments(result.categories);
                result.categories.emplace_back(unplaced(Category{this->text()}));
            }
            for (int count = this->pick(3); count > 0; --count) {
                this->comments(result.variables);
                result.variables.emplace_back(unplaced(
                    Variable{this->name(), static_cast<ValueType>(this->pick(8)), unplaced(this->expression(2))}));
            }
            for (int count = this->pick(3); count > 0; --count) {
                this->comments(result.predefinedInitialValues);
                result.predefinedInitialValues.emplace_back(unplaced(
                    PredefinedInitialValue{unplaced(this->variableReference(2)), unplaced(this->expression(2))}));
            }
            for (int count = this->pick(4); count > 0; --count) {
                this->comments(result.triggers);
                result.triggers.emplace_back(unplaced(this->trigger()));
            }
            this->comments(result.triggers);
            return spannedResult;
        }

        Trigger trigger() {
            Trigger result;
            result.name = this->text();
            if (this->pick(2)) {
                result.categoryName = this->text();
            }
            for (int count = this->pick(3); count > 0; --count) {
                result.comments.push_back(unplaced(Comment{this->text()}));
            }
            result.enabled = this->pick(4) != 0;
            result.initiallyOn = this->pick(4) != 0;
            for (int count = this->pick(4); count > 0; --count) {
                if (this->pick(4) == 0) {
                    result.events.emplace_back(unplaced(Comment{this->text()}));
                } else {
                    result.events.emplace_back(unplaced(Event{this->call(2)}));
                }
            }
            for (int count = this->pick(4); count > 0; --count) {
                if (this->pick(4) == 0) {
                    result.conditions.emplace_back(unplaced(Comment{this->text()}));
                } else {
                    result.conditions.emplace_back(unplaced(Condition{this->expression(4)}));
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
                entries.emplace_back(unplaced(Comment{this->text()}));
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
                result.keys.push_back(unplaced(this->expression(depth - 1)));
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
                result.arguments.push_back(unplaced(this->expression(depth - 1)));
            }
            return result;
        }

        void actions(std::vector<Spanned<Action>>& out, int depth) {
            for (int count = this->pick(5); count > 0; --count) {
                int choice = this->pick(3);
                if (depth > 0) {
                    choice = this->pick(4);
                }
                switch (choice) {
                    case 0:
                        out.push_back(unplaced(Action{this->call(2)}));
                        break;
                    case 1:
                        out.push_back(unplaced(
                            Action{SetVariable{unplaced(this->variableReference(1)), unplaced(this->expression(3))}}));
                        break;
                    case 2:
                        out.push_back(unplaced(Action{Comment{this->text()}}));
                        break;
                    default: {
                        IfThenElse ifThenElse;
                        ifThenElse.conditionExpression = unplaced(this->expression(3));
                        this->actions(ifThenElse.thenActions, depth - 1);
                        this->actions(ifThenElse.elseActions, depth - 1);
                        out.push_back(unplaced(Action{std::move(ifThenElse)}));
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
    const Trigger& fighting = std::get<Spanned<Trigger>>(triggerMap.triggers.at(0)).node;
    CHECK(fighting.name == "Strait fighting");
    CHECK(fighting.categoryName == "Oil");
    REQUIRE(fighting.comments.size() == 1);
    CHECK(fighting.comments.at(0).node.text == "A ship or another object dies in the strait: tension rises.");
    REQUIRE(fighting.events.size() == 1);
    CHECK(std::get<Spanned<Event>>(fighting.events.at(0)).node.call.functionId == functionId("object.did_die"));
    CHECK(fighting.conditions.size() == 2);
    const Trigger& income = std::get<Spanned<Trigger>>(triggerMap.triggers.at(1)).node;
    REQUIRE(income.actions.size() == 3);
    const auto& ifThenElse = std::get<IfThenElse>(income.actions.at(2).node.node);
    CHECK(ifThenElse.thenActions.size() == 1);
    REQUIRE(ifThenElse.elseActions.size() == 1);
    CHECK(std::get<Comment>(ifThenElse.elseActions.at(0).node.node).text == "nothing");

    CHECK(printer.print(triggerMap) == designExample);
}

TEST_CASE("end triggers: the Hormuz tension set round trips", "[end_triggers]") {
    const std::string hormuzText = hormuzTension();
    const Spanned<TriggerMap> spannedTriggerMap = parsedValue(parser.parseTriggerMap(hormuzText));
    const TriggerMap& triggerMap = spannedTriggerMap.node;
    CHECK(triggerMap.triggers.size() == 7);
    // The comment at the top (three lines) belongs to the categories after it.
    REQUIRE(triggerMap.categories.size() == 5);
    CHECK(std::holds_alternative<Spanned<Comment>>(triggerMap.categories.at(0)));
    CHECK(std::holds_alternative<Spanned<Comment>>(triggerMap.categories.at(2)));
    CHECK(std::holds_alternative<Spanned<Category>>(triggerMap.categories.at(3)));
    CHECK(printer.print(triggerMap) == hormuzText);
    // One trigger alone, as a row of the map file stores it: the same nodes on other lines.
    const Spanned<Trigger>& oilPrice = std::get<Spanned<Trigger>>(triggerMap.triggers.at(4));
    const std::string row = printer.print(oilPrice.node);
    const Spanned<Trigger> single = parsedValue(parser.parseTrigger(row));
    CHECK(single.compareNodes(oilPrice));
    CHECK_FALSE(single == oilPrice);
    CHECK(printer.print(single.node) == row);
}

TEST_CASE("end triggers: tree -> text -> tree on random trees", "[end_triggers]") {
    for (std::uint32_t seed = 1; seed <= 400; ++seed) {
        Generator generator(seed);
        const Spanned<TriggerMap> triggerMap = generator.triggerMap();
        const std::string text = printer.print(triggerMap.node);
        INFO("seed " << seed << "\n" << text);
        const Spanned<TriggerMap> parsed = parsedValue(parser.parseTriggerMap(text));
        REQUIRE(parsed.compareNodes(triggerMap));
        REQUIRE(printer.print(parsed.node) == text);
    }
    for (std::uint32_t seed = 1; seed <= 2000; ++seed) {
        Generator generator(seed);
        const Spanned<Expression> expression = unplaced(generator.expression(6));
        const std::string text = printer.print(expression.node);
        INFO("seed " << seed << ": " << text);
        REQUIRE(parsedValue(parser.parseExpression(text)).compareNodes(expression));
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
             "DepositAmount[object_type(\"TechOilDerrick\")] + 1",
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
    CHECK(parsedValue(parser.parseExpression("1 + 2 * 3"))
              .compareNodes(unplaced(
                  binaryOperation(BinaryOperator::add,
                                  integerLiteral(1),
                                  binaryOperation(BinaryOperator::multiply, integerLiteral(2), integerLiteral(3))))));
    CHECK(parsedValue(parser.parseExpression("not a < b"))
              .compareNodes(unplaced(unaryOperation(
                  UnaryOperator::logicalNot,
                  binaryOperation(BinaryOperator::less, variableReference("a"), variableReference("b"))))));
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

initial DepositAmount[object_type("TechOilDerrick")] = 150

// before the trigger
trigger "Lines" disabled initially_off {
  // first line
  //
  //  indented
  events {
    // object.did_die()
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
    CHECK(std::get<Spanned<Comment>>(triggerMap.variables.at(0)).node.text == "the flags");
    REQUIRE(triggerMap.triggers.size() == 3);
    CHECK(std::get<Spanned<Comment>>(triggerMap.triggers.at(0)).node.text == "before the trigger");
    CHECK(std::get<Spanned<Comment>>(triggerMap.triggers.at(2)).node.text == "the end");
    const Trigger& trigger = std::get<Spanned<Trigger>>(triggerMap.triggers.at(1)).node;
    CHECK_FALSE(trigger.enabled);
    CHECK_FALSE(trigger.initiallyOn);
    REQUIRE(trigger.comments.size() == 3);
    CHECK(trigger.comments.at(0).node.text == "first line");
    CHECK(trigger.comments.at(1).node.text.empty());
    CHECK(trigger.comments.at(2).node.text == " indented");
    // A line turned off is a comment: it says nothing to the game.
    REQUIRE(trigger.events.size() == 2);
    CHECK(std::get<Spanned<Comment>>(trigger.events.at(0)).node.text == "object.did_die()");
    CHECK(std::holds_alternative<Spanned<Event>>(trigger.events.at(1)));
    REQUIRE(trigger.conditions.size() == 2);
    CHECK(std::get<Spanned<Comment>>(trigger.conditions.at(0)).node.text == "-x < 0");
    REQUIRE(trigger.actions.size() == 3);
    CHECK(std::get<Comment>(trigger.actions.at(1).node.node).text == "set Ready = true");
    const auto& ifThenElse = std::get<IfThenElse>(trigger.actions.at(2).node.node);
    CHECK(ifThenElse.thenActions.empty());
    REQUIRE(ifThenElse.elseActions.size() == 3);
    CHECK(std::get<Comment>(ifThenElse.elseActions.at(2).node.node).text == "}");
    CHECK(printer.print(triggerMap) == canonical);

    // Blank lines, CRLF line ends, tabs and any order of the top-level items read the same; a
    // top-level comment moves with the item after it.
    constexpr std::string_view loose = "\r\n\r\netg 1\r\n"
                                       "initial  DepositAmount[object_type(\"TechOilDerrick\")]=150\r\n\r\n"
                                       "// the flags\r\nvariable boolean Ready = false\r\n\r\n"
                                       "// before the trigger\r\n\r\n"
                                       "trigger \"Lines\" initially_off disabled {\r\n"
                                       "// first line\r\n//\r\n//  indented\r\n\r\n"
                                       "events {\r\n// object.did_die()\r\n\ttime.every( 5 )\r\n}\r\n\r\n"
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
    object.did_die()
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
                                         "    map.init(); object.did_die()\n"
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
    CHECK(parsedCompact.compareNodes(parsedCanonical));
    CHECK(printer.print(parsedCompact.node) == canonical);
    // Same meaning, other positions.
    CHECK_FALSE(parsedCompact == parsedCanonical);
    const auto& actions = std::get<Spanned<Trigger>>(parsedCompact.node.triggers.at(0)).node.actions;
    REQUIRE(actions.size() == 4);
    CHECK(actions.at(0).sourceSpan == SourceSpan{12, 5, 9});
    CHECK(actions.at(1).sourceSpan == SourceSpan{12, 16, 9});
    CHECK(actions.at(3).sourceSpan == SourceSpan{15, 8, 9});
}

TEST_CASE("end triggers: every node has its position", "[end_triggers]") {
    const Spanned<Expression> sum = parsedValue(parser.parseExpression("min(1, x) + 20"));
    CHECK(sum.sourceSpan == SourceSpan{1, 1, 14});
    const auto& addition = std::get<BinaryOperation>(sum.node.node);
    CHECK(addition.leftExpression->sourceSpan == SourceSpan{1, 1, 9});
    const auto& minimum = std::get<Call>(addition.leftExpression->node.node);
    REQUIRE(minimum.arguments.size() == 2);
    CHECK(minimum.arguments.at(0).sourceSpan == SourceSpan{1, 5, 1});
    CHECK(minimum.arguments.at(1).sourceSpan == SourceSpan{1, 8, 1});
    CHECK(addition.rightExpression->sourceSpan == SourceSpan{1, 13, 2});
    // A parenthesized expression spans what is inside the parentheses.
    const Spanned<Expression> negated = parsedValue(parser.parseExpression("-(a + b)"));
    CHECK(negated.sourceSpan == SourceSpan{1, 1, 8});
    CHECK(std::get<UnaryOperation>(negated.node.node).expression->sourceSpan == SourceSpan{1, 3, 5});

    const Spanned<TriggerMap> spannedTriggerMap = parsedValue(parser.parseTriggerMap(designExample));
    const TriggerMap& triggerMap = spannedTriggerMap.node;
    CHECK(spannedTriggerMap.sourceSpan == SourceSpan{1, 1, 5});
    CHECK(std::get<Spanned<Category>>(triggerMap.categories.at(0)).sourceSpan == SourceSpan{3, 1, 14});
    const auto& tensionPoints = std::get<Spanned<Variable>>(triggerMap.variables.at(0));
    CHECK(tensionPoints.sourceSpan == SourceSpan{5, 1, 34});
    CHECK(tensionPoints.node.initialExpression.sourceSpan == SourceSpan{5, 34, 1});
    const auto& fighting = std::get<Spanned<Trigger>>(triggerMap.triggers.at(0));
    CHECK(fighting.node.comments.at(0).sourceSpan.line == 9);
    CHECK(std::get<Spanned<Condition>>(fighting.node.conditions.at(1)).sourceSpan == SourceSpan{15, 5, 39});
    const auto& income = std::get<Spanned<Trigger>>(triggerMap.triggers.at(1));
    CHECK(income.sourceSpan == SourceSpan{22, 1, 7});
    CHECK(std::get<Spanned<Event>>(income.node.events.at(0)).sourceSpan == SourceSpan{24, 5, 13});
    const Spanned<Action>& set = income.node.actions.at(1);
    CHECK(set.sourceSpan.line == 28);
    const auto& setVariable = std::get<SetVariable>(set.node.node);
    CHECK(setVariable.variableReference.sourceSpan == SourceSpan{28, 9, 44});
    CHECK(setVariable.variableReference.node.keys.at(0).sourceSpan == SourceSpan{28, 23, 29});
    CHECK(setVariable.expression.sourceSpan.column == 56);
    const auto& ifThenElse = std::get<IfThenElse>(income.node.actions.at(2).node.node);
    CHECK(income.node.actions.at(2).sourceSpan == SourceSpan{29, 5, 20});
    CHECK(ifThenElse.conditionExpression.sourceSpan == SourceSpan{29, 8, 17});
    CHECK(ifThenElse.thenActions.at(0).sourceSpan == SourceSpan{30, 7, 38});
    CHECK(ifThenElse.elseActions.at(0).sourceSpan == SourceSpan{32, 7, 10});  // "// nothing"
}

TEST_CASE("end triggers: == compares the positions, compareNodes leaves them out", "[end_triggers]") {
    // Equal nodes written in other places: compareNodes is true, == is not.
    const Spanned<Expression> sum = parsedValue(parser.parseExpression("min(1, x) + 20"));
    const Spanned<Expression> spaced = parsedValue(parser.parseExpression("min( 1 , x )+20"));
    CHECK(spaced.compareNodes(sum));
    CHECK_FALSE(spaced == sum);
    CHECK(parsedValue(parser.parseExpression("min(1, x) + 20")) == sum);

    // Only a nested span differs: == sees it, compareNodes does not.
    Spanned<Expression> moved = parsedValue(parser.parseExpression("min(1, x) + 20"));
    Spanned<Expression>& argument =
        std::get<Call>(std::get<BinaryOperation>(moved.node.node).leftExpression->node.node).arguments.at(1);
    argument.sourceSpan.column += 1;
    CHECK(moved.sourceSpan == sum.sourceSpan);
    CHECK_FALSE(moved == sum);
    CHECK(moved.compareNodes(sum));
    // A nested node differs: neither comparison is true.
    std::get<VariableReference>(argument.node.node).name = "y";
    argument.sourceSpan.column -= 1;
    CHECK_FALSE(moved == sum);
    CHECK_FALSE(moved.compareNodes(sum));

    // The same deep in a whole set: an action in the else block of an if.
    const Spanned<TriggerMap> original = parsedValue(parser.parseTriggerMap(designExample));
    Spanned<TriggerMap> changed = parsedValue(parser.parseTriggerMap(designExample));
    REQUIRE(changed == original);
    auto& income = std::get<Spanned<Trigger>>(changed.node.triggers.at(1)).node;
    Spanned<Action>& nothing = std::get<IfThenElse>(income.actions.at(2).node.node).elseActions.at(0);
    nothing.sourceSpan.line += 1;
    CHECK_FALSE(changed == original);
    CHECK(changed.compareNodes(original));
    std::get<Comment>(nothing.node.node).text = "something";
    CHECK_FALSE(changed.compareNodes(original));
    // A line turned into a comment (another alternative of the block) is another node.
    Spanned<TriggerMap> reordered = parsedValue(parser.parseTriggerMap(designExample));
    auto& fighting = std::get<Spanned<Trigger>>(reordered.node.triggers.at(0)).node;
    fighting.conditions.at(0) = unplaced(Comment{"area.contains(area(\"Strait\"), event.object())"});
    CHECK_FALSE(reordered.compareNodes(original));

    // A tree built in code against the parsed one: the same nodes, no positions.
    std::vector<Expression> minimumArguments;
    minimumArguments.push_back(integerLiteral(1));
    minimumArguments.push_back(variableReference("x"));
    const Spanned<Expression> built = unplaced(
        binaryOperation(BinaryOperator::add, call(functionId("min"), std::move(minimumArguments)), integerLiteral(20)));
    CHECK(built.compareNodes(sum));
    CHECK(sum.compareNodes(built));
    CHECK_FALSE(built == sum);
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
    expectFile("etg 3\n", ErrorKind::unsupportedVersion, 1, 5);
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
    expectExpression("object.did_die", ErrorKind::unexpectedToken, 15);
    expectFile(header + "trigger \"T\" disabled initially_off disabled {\n}\n", ErrorKind::duplicateFlag, 2, 36);
    expectFile(header + "variable integer Kills[8] = 0\n", ErrorKind::futureSyntax, 2, 23);
    expectFile(actions("for each integer A from 1 to 10 {"), ErrorKind::futureSyntax, 6, 5);
    // wait is a function of the table since format version 2: it parses, and the checker refuses it in a format 1 text.
    CHECK(std::holds_alternative<Spanned<TriggerMap>>(parser.parseTriggerMap(actions("wait(2)"))));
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
    expectFile("etg 1\ntrigger \"T\" {\n  events { object.did_die() }\n  actions {\n  }\n}\n",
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

TEST_CASE("Parser", "[parseTriggerMap]") {
    SECTION("a text of format version 1 still reads, keeps its version and prints back byte for byte") {
        const Spanned<TriggerMap> spannedTriggerMap = parsedValue(parser.parseTriggerMap(designExample));
        CHECK(spannedTriggerMap.node.formatVersion == 1);
        CHECK(printer.print(spannedTriggerMap.node) == designExample);
    }
    SECTION("a text of format version 2 with an object variable and the object calls prints back byte for byte") {
        constexpr std::string_view text = R"(etg 2

variable object Creature = no_object()

trigger "Find the creature" {
  events {
    map.init()
  }
  conditions {
    Creature == no_object()
  }
  actions {
    set Creature = object_named("Creature")
  }
}
)";
        const Spanned<TriggerMap> spannedTriggerMap = parsedValue(parser.parseTriggerMap(text));
        const TriggerMap& triggerMap = spannedTriggerMap.node;
        CHECK(triggerMap.formatVersion == 2);
        REQUIRE(triggerMap.variables.size() == 1);
        const Variable& creature = std::get<Spanned<Variable>>(triggerMap.variables.at(0)).node;
        CHECK(creature.valueType == ValueType::object);
        CHECK(std::get<Call>(creature.initialExpression.node.node).functionId == functionId("no_object"));
        CHECK(printer.print(triggerMap) == text);
    }
    SECTION("a text of format version 2 with position variables and the position calls prints back byte for byte") {
        constexpr std::string_view text = R"(etg 2

variable position Home = waypoint("Home")
variable position Seen = no_position()
variable integer Far = 0

trigger "Measure" {
  events {
    time.every(5)
  }
  conditions {
    Seen != Home
  }
  actions {
    set Seen = object.position(event.object())
    set Far = distance(Seen, Home)
  }
}
)";
        const Spanned<TriggerMap> spannedTriggerMap = parsedValue(parser.parseTriggerMap(text));
        const TriggerMap& triggerMap = spannedTriggerMap.node;
        REQUIRE(triggerMap.variables.size() == 3);
        const Variable& home = std::get<Spanned<Variable>>(triggerMap.variables.at(0)).node;
        CHECK(home.valueType == ValueType::position);
        CHECK(std::get<Call>(home.initialExpression.node.node).functionId == functionId("waypoint"));
        const Variable& seen = std::get<Spanned<Variable>>(triggerMap.variables.at(1)).node;
        CHECK(std::get<Call>(seen.initialExpression.node.node).functionId == functionId("no_position"));
        CHECK(printer.print(triggerMap) == text);
    }
    SECTION(
        "a text of format version 2 with fixed variables, decimal literals and fixed(n) prints back byte for byte") {
        constexpr std::string_view text = R"(etg 2

variable fixed Pause = 1.5
variable fixed Two = 2
variable fixed Small = -0.0001
variable integer Count = 3

trigger "Think" {
  events {
    time.every(5)
  }
  conditions {
    Pause * 2 >= Two + 0.25
  }
  actions {
    set Pause = -Pause / fixed(Count) - -0.5
  }
}
)";
        const Spanned<TriggerMap> spannedTriggerMap = parsedValue(parser.parseTriggerMap(text));
        const TriggerMap& triggerMap = spannedTriggerMap.node;
        REQUIRE(triggerMap.variables.size() == 4);
        const Variable& pause = std::get<Spanned<Variable>>(triggerMap.variables.at(0)).node;
        CHECK(pause.valueType == ValueType::fixed);
        CHECK(pause.initialExpression.node == fixedLiteral(98304));
        const Variable& two = std::get<Spanned<Variable>>(triggerMap.variables.at(1)).node;
        CHECK(two.initialExpression.node == integerLiteral(2));
        const Variable& small = std::get<Spanned<Variable>>(triggerMap.variables.at(2)).node;
        CHECK(small.initialExpression.node == fixedLiteral(-7));
        CHECK(small.initialExpression.sourceSpan.column == 24);
        CHECK(small.initialExpression.sourceSpan.length == 7);
        CHECK(printer.print(triggerMap) == text);
    }
    SECTION("a format version this build does not know is refused") {
        const std::string text = GENERATE(std::string("etg 0\n"), std::string("etg 3\n"));
        INFO(text);
        const Error error = parsedError(parser.parseTriggerMap(text));
        CHECK(error.errorKind == ErrorKind::unsupportedVersion);
        CHECK(error.message.find("reads 1 to 2") != std::string::npos);
    }
}
