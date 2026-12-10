#include "core/command_text.h"

#include <catch2/catch_test_macros.hpp>

using namespace end_editor::client;

TEST_CASE("a command's arguments are escaped the way the core reads them", "[command]") {
    CHECK(CommandText("map.undo").text() == "map.undo");
    CHECK(CommandText("map.open").argument("maps/alpine assault/alpine assault.map").text() ==
          "map.open\tmaps/alpine assault/alpine assault.map");
    // A tab, a line break and a backslash inside an argument; \r\n is one line break.
    CHECK(CommandText("triggers.comment").argument("T").argument("one\ttwo\r\nthree\nC:\\Maps").text() ==
          "triggers.comment\tT\tone\\ttwo\\nthree\\nC:\\\\Maps");
    CHECK(CommandText("x").argument("a\rb").text() == "x\ta\\nb");
}

TEST_CASE("numbers in a command are in the C locale's form", "[command]") {
    CHECK(CommandText("map.move").integer(785).number(1520.25).number(-3).text() == "map.move\t785\t1520.25\t-3");
    CHECK(CommandText("edit.paste").raw("").raw("").text() == "edit.paste\t\t");
}
