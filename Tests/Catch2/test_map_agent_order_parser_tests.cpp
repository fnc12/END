// -testMapAgent's order lines (Common/TestMapAgentOrderParser.h).
#include <catch2/catch_all.hpp>

#include "Common/TestMapAgentOrderParser.h"

namespace {
    TestMapAgentOrder order(TestMapAgentOrder::Kind kind,
                            std::vector<std::uint32_t> objectIds,
                            float x = 0.0f,
                            float y = 0.0f,
                            std::uint32_t targetId = 0) {
        TestMapAgentOrder result;
        result.kind = kind;
        result.objectIds = std::move(objectIds);
        result.x = x;
        result.y = y;
        result.targetId = targetId;
        return result;
    }
}

TEST_CASE("TestMapAgentOrderParser", "[parseLine]") {
    const TestMapAgentOrderParser parser;
    SECTION("several orders separated by ';'") {
        const TestMapAgentOrderList orderList = parser.parseLine("move 3+4 100 250.5; attack 3 17;stop 4");
        const std::vector<TestMapAgentOrder> expected = {order(TestMapAgentOrder::Kind::move, {3, 4}, 100.0f, 250.5f),
                                                         order(TestMapAgentOrder::Kind::attack, {3}, 0.0f, 0.0f, 17),
                                                         order(TestMapAgentOrder::Kind::stop, {4})};
        REQUIRE(orderList.orders == expected);
        REQUIRE(orderList.errors.empty());
        REQUIRE_FALSE(orderList.quit);
    }
    SECTION("an empty line orders nothing") {
        const TestMapAgentOrderList orderList = parser.parseLine("");
        REQUIRE(orderList.orders.empty());
        REQUIRE(orderList.errors.empty());
        REQUIRE_FALSE(orderList.quit);
    }
    SECTION("a bad order is an error, the good ones still count") {
        const TestMapAgentOrderList orderList = parser.parseLine("fly 3 1 2;stop 3");
        REQUIRE(orderList.orders == std::vector<TestMapAgentOrder>{order(TestMapAgentOrder::Kind::stop, {3})});
        REQUIRE(orderList.errors == std::vector<std::string>{"fly 3 1 2: unknown order"});
    }
}

TEST_CASE("TestMapAgentOrderParser", "[parseOrder]") {
    const TestMapAgentOrderParser parser;
    TestMapAgentOrderList orderList;
    SECTION("wait and blanks order nothing") {
        const std::string text = GENERATE("wait", "   ", "\t");
        parser.parseOrder(text, orderList);
        REQUIRE(orderList.orders.empty());
        REQUIRE(orderList.errors.empty());
        REQUIRE_FALSE(orderList.quit);
    }
    SECTION("quit") {
        parser.parseOrder(" quit ", orderList);
        REQUIRE(orderList.orders.empty());
        REQUIRE(orderList.errors.empty());
        REQUIRE(orderList.quit);
    }
    SECTION("move") {
        parser.parseOrder("move 12 -40 3e2", orderList);
        REQUIRE(orderList.orders ==
                std::vector<TestMapAgentOrder>{order(TestMapAgentOrder::Kind::move, {12}, -40.0f, 300.0f)});
        REQUIRE(orderList.errors.empty());
    }
    SECTION("attackmove") {
        parser.parseOrder("attackmove 1+2 5 6", orderList);
        REQUIRE(orderList.orders ==
                std::vector<TestMapAgentOrder>{order(TestMapAgentOrder::Kind::attackMove, {1, 2}, 5.0f, 6.0f)});
    }
    SECTION("move without a point, or with a bad one, is an error") {
        const std::string text = GENERATE("move 12 40", "move 12 x 40", "move 12 40 50 60", "move nobody 1 2", "move");
        parser.parseOrder(text, orderList);
        REQUIRE(orderList.orders.empty());
        REQUIRE(orderList.errors == std::vector<std::string>{text + ": expected move <ids> <x> <y>"});
    }
    SECTION("attack") {
        parser.parseOrder("attack 7 99", orderList);
        REQUIRE(orderList.orders ==
                std::vector<TestMapAgentOrder>{order(TestMapAgentOrder::Kind::attack, {7}, 0.0f, 0.0f, 99)});
    }
    SECTION("attack without a target is an error") {
        const std::string text = GENERATE("attack 7", "attack 7 x", "attack 7 0", "attack x 9");
        parser.parseOrder(text, orderList);
        REQUIRE(orderList.orders.empty());
        REQUIRE(orderList.errors == std::vector<std::string>{text + ": expected attack <ids> <target id>"});
    }
    SECTION("stop") {
        parser.parseOrder("stop 7+8+9", orderList);
        REQUIRE(orderList.orders == std::vector<TestMapAgentOrder>{order(TestMapAgentOrder::Kind::stop, {7, 8, 9})});
    }
    SECTION("stop without objects is an error") {
        const std::string text = GENERATE("stop", "stop 7 8", "stop +");
        parser.parseOrder(text, orderList);
        REQUIRE(orderList.orders.empty());
        REQUIRE(orderList.errors == std::vector<std::string>{text + ": expected stop <ids>"});
    }
    SECTION("an unknown verb is an error") {
        parser.parseOrder("dance 1", orderList);
        REQUIRE(orderList.orders.empty());
        REQUIRE(orderList.errors == std::vector<std::string>{"dance 1: unknown order"});
    }
}

TEST_CASE("TestMapAgentOrderParser", "[parseIds]") {
    const TestMapAgentOrderParser parser;
    SECTION("ids joined by '+'") {
        REQUIRE(parser.parseIds("5") == std::vector<std::uint32_t>{5});
        REQUIRE(parser.parseIds("5+6+70") == std::vector<std::uint32_t>{5, 6, 70});
    }
    SECTION("any part that is no id: nothing") {
        const std::string text = GENERATE("", "+", "5+", "+5", "5+x", "5++6");
        REQUIRE_FALSE(parser.parseIds(text).has_value());
    }
}

TEST_CASE("TestMapAgentOrderParser", "[parseId]") {
    const TestMapAgentOrderParser parser;
    SECTION("a positive whole number") {
        REQUIRE(parser.parseId("42") == 42u);
    }
    SECTION("zero (no object), signs, other characters, nothing: no id") {
        const std::string text = GENERATE("0", "-3", "4x", "x4", "", " 4", "99999999999");
        REQUIRE_FALSE(parser.parseId(text).has_value());
    }
}

TEST_CASE("TestMapAgentOrderParser", "[parseCoordinate]") {
    const TestMapAgentOrderParser parser;
    SECTION("a number") {
        REQUIRE(parser.parseCoordinate("12.5") == 12.5f);
        REQUIRE(parser.parseCoordinate("-7") == -7.0f);
    }
    SECTION("no number, or not a finite one") {
        const std::string text = GENERATE("", "x", "1x", "nan", "inf");
        REQUIRE_FALSE(parser.parseCoordinate(text).has_value());
    }
}

TEST_CASE("TestMapAgentOrderParser", "[words]") {
    const TestMapAgentOrderParser parser;
    SECTION("words between runs of blanks") {
        REQUIRE(parser.words("  move\t1  2 3 ") == std::vector<std::string_view>{"move", "1", "2", "3"});
    }
    SECTION("only blanks: no words") {
        REQUIRE(parser.words(" \t ").empty());
        REQUIRE(parser.words("").empty());
    }
}
