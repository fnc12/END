#include "end_map/map_string_file.h"

#include "end_map/utf8_text.h"
#include "map_string_encoding.h"
#include "map_string_reader.h"

#include <algorithm>
#include <cstdint>

namespace end_map {

    namespace {
        constexpr std::size_t maximumTextLength = 10 * 1024;  // MAX_UITEXT_LENGTH

        // EOF as the engine's signed Char sees it: the byte 0xFF.
        constexpr char endOfFileCharacter = char(0xFF);

        // iswspace of the engine's (signed) Char: only ASCII whitespace.
        bool isSpace(char character) {
            return character == ' ' || character == '\t' || character == '\n' || character == '\v' ||
                   character == '\f' || character == '\r';
        }

        // removeLeadingAndTrailing.
        std::string_view trim(std::string_view text) {
            while (!text.empty() && isSpace(text.front())) {
                text.remove_prefix(1);
            }
            while (!text.empty() && isSpace(text.back())) {
                text.remove_suffix(1);
            }
            return text;
        }

        bool equalsEnd(std::string_view line) {
            if (line.size() != 3) {
                return false;
            }
            constexpr std::string_view end = "END";
            for (std::size_t index = 0; index < 3; ++index) {
                char upper = line.at(index);
                if (upper >= 'a' && upper <= 'z') {
                    upper = char(upper - 'a' + 'A');
                }
                if (upper != end.at(index)) {
                    return false;
                }
            }
            return true;
        }

        // readToEndOfQuote: the raw string after the opening quote (escapes not read yet), first from
        // the rest of its line, then from the file; then the rest of the closing quote's line (the
        // speech file name, which map strings do not keep) is skipped.
        std::string readToEndOfQuote(std::string_view rest, MapStringReader& mapStringReader) {
            std::size_t restOffset = 0;
            const auto next = [&]() -> std::optional<char> {
                if (restOffset < rest.size()) {
                    return rest.at(restOffset++);
                }
                return mapStringReader.readCharacter();
            };
            std::string raw;
            bool slash = false;
            std::size_t left = maximumTextLength;
            while (left > 0) {
                auto character = next();
                if (!character) {
                    return raw;  // the engine would read on forever
                }
                if (*character == endOfFileCharacter) {
                    return raw;
                }
                if (*character == '\n') {
                    slash = false;
                    *character = ' ';
                } else if (*character == '\\') {
                    slash = !slash;
                } else if (*character == '"' && !slash) {
                    break;
                } else {
                    slash = false;
                }
                if (isSpace(*character)) {
                    *character = ' ';
                }
                raw.push_back(*character);
                --left;
            }
            while (true) {
                const auto character = next();
                if (!character || *character == '\n' || *character == endOfFileCharacter) {
                    break;
                }
            }
            return raw;
        }

        // translateCopy: the escapes read, byte by byte (an escaped byte stands for itself, so a
        // UTF-8 sequence after a backslash stays whole); it stops at a zero byte.
        std::string translateCopy(std::string_view raw) {
            std::string text;
            text.reserve(raw.size());
            bool slash = false;
            for (const char character: raw) {
                if (character == '\0') {
                    break;
                }
                if (slash) {
                    slash = false;
                    if (character == 't') {
                        text.push_back('\t');
                    } else if (character == 'n') {
                        text.push_back('\n');
                    } else {
                        text.push_back(character);
                    }
                } else if (character != '\\') {
                    text.push_back(character);
                } else {
                    slash = true;
                }
            }
            return text;
        }

        // stripSpaces, as the engine writes it.
        std::u32string stripSpaces(const std::u32string& text) {
            std::u32string stripped;
            stripped.reserve(text.size());
            char32_t last = 0;
            bool skipAll = true;
            for (const char32_t character: text) {
                if (character == U' ' && (last == U' ' || skipAll)) {
                    continue;
                }
                if (character == U'\n' || character == U'\t') {
                    if (last == U' ') {
                        stripped.pop_back();
                    }
                    skipAll = true;
                    stripped.push_back(character);
                    last = character;
                    continue;
                }
                stripped.push_back(character);
                last = character;
                skipAll = false;
            }
            if (last == U' ') {
                stripped.pop_back();
            }
            return stripped;
        }

        constexpr std::string_view byteOrderMark = "\xEF\xBB\xBF";

        // The characters of a file's bytes: legacy, one byte one character U+0000..U+00FF; UTF-8
        // decoded, U+FFFD for what is not well formed.
        std::u32string decodeCharacters(std::string_view bytes, MapStringEncoding mapStringEncoding) {
            if (mapStringEncoding == MapStringEncoding::utf8) {
                return decodeUtf8(bytes);
            }
            std::u32string characters;
            characters.reserve(bytes.size());
            for (const char character: bytes) {
                characters.push_back(char32_t(std::uint8_t(character)));
            }
            return characters;
        }

        std::string toUtf8(const std::u32string& characters) {
            std::string text;
            text.reserve(characters.size());
            for (const char32_t character: characters) {
                appendUtf8CodePoint(text, character);
            }
            return text;
        }

        // A text of the rows back to bytes, one per character; '?' for what one byte cannot hold.
        std::string utf8ToLatin1(std::string_view text) {
            std::string bytes;
            bytes.reserve(text.size());
            if (!isValidUtf8WithoutZero(text)) {
                for (const char character: text) {
                    bytes.push_back(std::uint8_t(character) < 0x80 && character != '\0' ? character : '?');
                }
                return bytes;
            }
            std::size_t offset = 0;
            while (offset < text.size()) {
                const auto codePoint = nextUtf8CodePoint(text, offset);
                bytes.push_back(codePoint <= 0xFE ? char(std::uint8_t(codePoint)) : '?');
            }
            return bytes;
        }

        // Whether one byte of a legacy file holds every character of the text (0xFF cannot: the
        // engine reads it as the end of the file).
        bool fitsLegacy(std::string_view text) {
            if (!isValidUtf8WithoutZero(text)) {
                return true;  // rendered as ASCII and '?' either way
            }
            std::size_t offset = 0;
            while (offset < text.size()) {
                if (nextUtf8CodePoint(text, offset) > 0xFE) {
                    return false;
                }
            }
            return true;
        }

        // A text of the rows as the bytes of a file of that encoding.
        std::string encodeText(std::string_view text, MapStringEncoding mapStringEncoding) {
            if (mapStringEncoding == MapStringEncoding::legacy) {
                return utf8ToLatin1(text);
            }
            if (isValidUtf8WithoutZero(text)) {
                return std::string(text);
            }
            std::string bytes;
            bytes.reserve(text.size());
            for (const char character: text) {
                bytes.push_back(std::uint8_t(character) < 0x80 && character != '\0' ? character : '?');
            }
            return bytes;
        }
    }

    std::vector<MapStringRow> MapStringFile::parse(std::string_view bytes) const {
        std::vector<MapStringRow> mapStringRows;
        auto mapStringEncoding = MapStringEncoding::legacy;
        if (bytes.substr(0, byteOrderMark.size()) == byteOrderMark) {
            mapStringEncoding = MapStringEncoding::utf8;
            bytes.remove_prefix(byteOrderMark.size());
        }
        MapStringReader mapStringReader(bytes);
        while (true) {
            const auto labelLine = mapStringReader.readLine(maximumTextLength);
            if (!labelLine) {
                break;
            }
            const auto label = trim(*labelLine);
            if (label.empty() || label.substr(0, 2) == "//") {
                continue;
            }
            MapStringRow mapStringRow;
            mapStringRow.position = std::int64_t(mapStringRows.size());
            mapStringRow.label = toUtf8(decodeCharacters(label, mapStringEncoding));
            bool readString = false;
            bool fileEnded = false;
            while (true) {
                const auto line = mapStringReader.readLine(maximumTextLength - 1);
                if (!line) {
                    fileEnded = true;  // "Unexpected end of string file": the entry stays as read
                    break;
                }
                const auto trimmed = trim(*line);
                if (!trimmed.empty() && trimmed.front() == '"') {
                    auto rest = std::string(trimmed.substr(1));
                    rest.push_back('\n');
                    const auto raw = readToEndOfQuote(rest, mapStringReader);
                    if (!readString) {
                        mapStringRow.text =
                            toUtf8(stripSpaces(decodeCharacters(translateCopy(raw), mapStringEncoding)));
                        readString = true;
                    }
                } else if (equalsEnd(trimmed)) {
                    break;
                }
            }
            mapStringRows.push_back(std::move(mapStringRow));
            if (fileEnded) {
                break;
            }
        }
        return mapStringRows;
    }

    std::string MapStringFile::render(const std::vector<MapStringRow>& mapStringRows) const {
        const bool legacy =
            std::all_of(mapStringRows.begin(), mapStringRows.end(), [](const MapStringRow& mapStringRow) {
                return fitsLegacy(mapStringRow.label) && fitsLegacy(mapStringRow.text);
            });
        const auto mapStringEncoding = legacy ? MapStringEncoding::legacy : MapStringEncoding::utf8;
        std::string bytes;
        if (mapStringEncoding == MapStringEncoding::utf8) {
            bytes += byteOrderMark;
        }
        for (const auto& mapStringRow: mapStringRows) {
            bytes += encodeText(mapStringRow.label, mapStringEncoding);
            bytes += "\n\"";
            for (const char character: encodeText(mapStringRow.text, mapStringEncoding)) {
                if (character == '\\' || character == '"') {
                    bytes.push_back('\\');
                    bytes.push_back(character);
                } else if (character == '\n') {
                    bytes += "\\n";
                } else if (character == '\t') {
                    bytes += "\\t";
                } else if (isSpace(character)) {
                    bytes.push_back(' ');
                } else {
                    bytes.push_back(character);
                }
            }
            bytes += "\"\nEND\n\n";
        }
        return bytes;
    }
}
