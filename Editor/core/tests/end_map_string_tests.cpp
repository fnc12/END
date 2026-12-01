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
    // Every character fits one byte: a legacy file, no byte order mark.
    CHECK(mapStringFile.render(Rows{{0,
                                     "MAP:\xC3\xA9",
                                     "Stra\xC3\x9F"
                                     "e"}}) == "MAP:\xE9\n\"Stra\xDF"
                                               "e\"\nEND\n\n");
    // One that does not (a euro sign, Cyrillic, U+00FF which the engine reads as the end of the
    // file): UTF-8 with the byte order mark, read back as the same rows.
    const Rows unicodeRows{
        {0, "MAP:Euro", "5 \xE2\x82\xAC"},
        {1, "MAP:\xD0\x98\xD0\xBC\xD1\x8F", "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82 \"x\""},
        {2, "MAP:Y", "\xC3\xBF"}};
    const auto unicodeFile = mapStringFile.render(unicodeRows);
    CHECK(unicodeFile.substr(0, 3) == "\xEF\xBB\xBF");
    CHECK(mapStringFile.parse(unicodeFile) == unicodeRows);
}

TEST_CASE("map.str: the UTF-8 byte order mark makes the file UTF-8") {
    // Without it the same bytes are legacy, one character each (what the engine always showed).
    const std::string entry = "MAP:Name\n\"\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82 \xE2\x82\xAC\"\nEND\n";
    CHECK(mapStringFile.parse("\xEF\xBB\xBF" + entry) ==
          Rows{{0, "MAP:Name", "\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82 \xE2\x82\xAC"}});
    CHECK(mapStringFile.parse(entry) ==
          Rows{{0,
                "MAP:Name",
                "\xC3\x90\xC2\x9F\xC3\x91\xC2\x80\xC3\x90\xC2\xB8\xC3\x90\xC2\xB2\xC3\x90\xC2\xB5\xC3\x91\xC2\x82 "
                "\xC3\xA2\xC2\x82\xC2\xAC"}});
    // The mark is dropped, so the first label is the label (in a legacy file it would be part of it).
    CHECK(mapStringFile.parse("\xEF\xBB\xBF"
                              "MAP:First\n\"a\"\nEND\n") == Rows{{0, "MAP:First", "a"}});
    // Escapes, spaces and line ends as in a legacy file; an escaped UTF-8 letter stays whole.
    CHECK(mapStringFile.parse("\xEF\xBB\xBF"
                              "MAP:E\r\n\"  \\\xD0\x96 \\n  \xD0\xB6  \"\r\nEND\r\n") ==
          Rows{{0, "MAP:E", "\xD0\x96\n\xD0\xB6"}});
    // What is not well formed becomes U+FFFD, one for each maximal ill-formed part: a lone
    // continuation byte, a cut sequence, an overlong form, a surrogate, a Latin-1 byte.
    CHECK(mapStringFile.parse("\xEF\xBB\xBF"
                              "MAP:Bad\n\"a\x80"
                              "b\xE2\x82"
                              "c\xC0\xAF"
                              "d\xED\xA0\x80"
                              "e\xE9"
                              "f\"\nEND\n") == Rows{{0,
                                                     "MAP:Bad",
                                                     "a\xEF\xBF\xBD"
                                                     "b\xEF\xBF\xBD"
                                                     "c\xEF\xBF\xBD\xEF\xBF\xBD"
                                                     "d\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD"
                                                     "e\xEF\xBF\xBD"
                                                     "f"}});
    // A character above U+FFFF is kept in the rows (the engine shows U+FFFD for it).
    CHECK(mapStringFile.parse("\xEF\xBB\xBF"
                              "MAP:Emoji\n\"\xF0\x9F\x98\x80\"\nEND\n") == Rows{{0, "MAP:Emoji", "\xF0\x9F\x98\x80"}});
}
