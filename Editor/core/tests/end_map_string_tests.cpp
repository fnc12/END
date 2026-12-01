// map.str read the engine's way (MapStringFile, the rules of GameText.cpp parseMapStringFile): labels,
// comments, strings over several lines, escapes, the space rules, CRLF, the speech name, the second
// string of an entry, cut off files, Latin-1 bytes, the byte 0xFF, the line length limits; and
// render() read back as the same rows.
#include "end_map/map_string_file.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace end_map;

namespace {
    const MapStringFile mapStringFile;

    using Rows = std::vector<MapStringRow>;
}

TEST_CASE("map.str: entries, comments, spaces and line ends as the engine reads them") {
    CHECK(mapStringFile.parse("// a comment\n\nMAP:Name\n\"Hormuz\"\nEND\n\n  MAP:Two  \n"
                              "\"  two  spaces   here \"\nend\n") ==
          Rows{{0, "MAP:Name", "Hormuz"}, {1, "MAP:Two", "two spaces here"}});
    // A string runs over line ends to its closing quote; the line ends are spaces.
    CHECK(mapStringFile.parse("MAP:Long\n\"first line\n   second line\"\nEND\n") ==
          Rows{{0, "MAP:Long", "first line second line"}});
    CHECK(mapStringFile.parse("MAP:X\r\n\"Win\r\ndows\"\r\n  // inside\r\nEND\r\n") == Rows{{0, "MAP:X", "Win dows"}});
    // Escapes; no spaces around a line end or a tab.
    CHECK(mapStringFile.parse("MAP:E\n\"a\\nb\\tc \\\"q\\\" back\\\\slash \\x \\? \\'\"\nEND\n") ==
          Rows{{0, "MAP:E", "a\nb\tc \"q\" back\\slash x ? '"}});
    CHECK(mapStringFile.parse("MAP:S\n\"a \\n  b \\t c \"\nEND\n") == Rows{{0, "MAP:S", "a\nb\tc"}});
    // The speech name after the string, a second string, no string at all.
    CHECK(mapStringFile.parse("MAP:Speech\n\"Hello\" = SpeechFile01\nEND\nMAP:Twice\n\"first\"\n\"second\"\nEND\n"
                              "MAP:None\nEND\n") ==
          Rows{{0, "MAP:Speech", "Hello"}, {1, "MAP:Twice", "first"}, {2, "MAP:None", ""}});
    // The same label twice: two rows, like the engine's table.
    CHECK(mapStringFile.parse("A\n\"1\"\nEND\nA\n\"2\"\nEND\n") == Rows{{0, "A", "1"}, {1, "A", "2"}});
}

TEST_CASE("map.str: cut off files, Latin-1, 0xFF, zero bytes and long lines") {
    // An entry cut off by the end of the file keeps what was read; a string still open ends there.
    CHECK(mapStringFile.parse("MAP:Done\n\"done\"\nEND\nMAP:Cut\n\"partial") ==
          Rows{{0, "MAP:Done", "done"}, {1, "MAP:Cut", "partial"}});
    CHECK(mapStringFile.parse("MAP:NoEnd\n\"done\"\n") == Rows{{0, "MAP:NoEnd", "done"}});
    CHECK(mapStringFile.parse("MAP:Label only") == Rows{{0, "MAP:Label only", ""}});
    // Each byte is one character (translateCopy), stored as UTF-8; labels too.
    CHECK(mapStringFile.parse("MAP:\xE9\n\"Stra\xDF"
                              "e\"\nEND\n") == Rows{{0,
                                                     "MAP:\xC3\xA9",
                                                     "Stra\xC3\x9F"
                                                     "e"}});
    // 0xFF is EOF to the engine's signed Char: the string ends there, the rest of its line is an
    // ordinary line of the entry.
    CHECK(mapStringFile.parse("MAP:Eof\n\"ab\xFF"
                              "cd\"\nEND\nMAP:Next\n\"n\"\nEND\n") == Rows{{0, "MAP:Eof", "ab"}, {1, "MAP:Next", "n"}});
    // A line ends at a zero byte (the engine's C string).
    CHECK(mapStringFile.parse(std::string("MAP:Ze\0ro\n\"t\"\nEND\n", 18)) == Rows{{0, "MAP:Ze", "t"}});
    // At most 10240 characters of a string, the rest of its line skipped. The line was read 10239
    // bytes at a time, so the string's first part ends at a line end of its own (a space).
    const auto rows = mapStringFile.parse("MAP:Big\n\"" + std::string(12000, 'x') + "\" tail\nEND\n");
    REQUIRE(rows.size() == 1);
    CHECK(rows.at(0).text == std::string(10238, 'x') + " x");
}

TEST_CASE("map.str: render() is read back as the same rows") {
    const auto rows = mapStringFile.parse(
        "MAP:Name\n\"Hormuz\"\nEND\nMAP:Long\n\"first line\n second\"\nEND\nMAP:E\n\"a\\nb\\tc \\\"q\\\" "
        "back\\\\slash\"\nEND\nMAP:None\nEND\nMAP:\xE9\n\"Stra\xDF"
        "e\"\nEND\nEND\n\"a label END\"\nEND\n\"quoted\n\"x\"\nEND\n");
    REQUIRE(rows.size() == 7);
    CHECK(rows.at(5).label == "END");
    CHECK(rows.at(6).label == "\"quoted");
    CHECK(mapStringFile.parse(mapStringFile.render(rows)) == rows);
    // Characters one byte cannot hold become '?'.
    CHECK(mapStringFile.parse(mapStringFile.render(Rows{{0, "MAP:Euro", "5 \xE2\x82\xAC"}})) ==
          Rows{{0, "MAP:Euro", "5 ?"}});
}
