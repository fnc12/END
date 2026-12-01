#pragma once

// A map's string file (map.str) as the engine reads it: GameTextManager::parseMapStringFile and its
// helpers readLine, removeLeadingAndTrailing, readToEndOfQuote, translateCopy and stripSpaces
// (Core/GameEngine/Source/GameClient/GameText.cpp), reimplemented byte for byte:
// - a label line (trimmed of whitespace; empty lines and lines starting with "//" skipped), then
//   lines up to one that is "END" (any case); the first line starting with '"' is the string, which
//   runs on over line ends to the next unescaped '"' (line ends and whitespace become spaces, at most
//   10240 characters), the rest of its last line (the speech file name) is skipped; another string
//   of the same entry is read and dropped;
// - lines are read at most 10240 bytes (label) or 10239 bytes (inside an entry) at a time, and end at
//   a zero byte;
// - escapes \\ \' \" \? \t \n, any other escaped character stands for itself;
// - spaces: none at the start, none before or after a line end or tab, runs of them as one, none at
//   the end;
// - the characters (END-TRIGGERS-DESIGN.md 7.13): a file that starts with the UTF-8 byte order mark
//   EF BB BF is UTF-8 (the mark is dropped; what is not well formed becomes U+FFFD); any other file
//   is legacy, each byte one character U+0000..U+00FF, as translateCopy has always made it. Labels
//   and strings alike; the rows hold real UTF-8 text;
// - an entry cut off by the end of the file keeps what was read (the engine's lookup table still
//   holds it); the same label twice gives two rows, like the engine's table.
// Where the engine's behaviour is undefined or does not end, the parser stops cleanly: a string
// still open at the end of the file ends there (the engine reads on forever), and a byte 0xFF (EOF
// as a signed char) ends the string at that byte (the engine leaves its buffer unterminated).
// TheLanguageFilter is applied by the engine when it loads the rows, not here.

#include "map_string_row.h"

#include <string>
#include <string_view>
#include <vector>

namespace end_map {

    class MapStringFile {
      public:
        std::vector<MapStringRow> parse(std::string_view bytes) const;

        // A map.str that parse() reads back as the same rows (for rows parse() made): each entry as
        // label, quoted string with escapes, END. A legacy file (one byte per character) when every
        // character is at most U+00FE, so the original engine shows it too; otherwise UTF-8 with the
        // byte order mark.
        std::string render(const std::vector<MapStringRow>& mapStringRows) const;
    };
}
