/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// GeneralsX @feature fnc12 08/12/2026 Reads a Valve KeyValues text file (Common/ValveDataReader.h).

#include "Common/ValveDataReader.h"

#include <cctype>
#include <string>
#include <vector>

namespace {
    // The text being read and the reading position; each token is a quoted or bare string, "{" or "}".
    class ValveDataCursor {
      public:
        explicit ValveDataCursor(std::string_view text) : text(text) {}

        // Skips spaces and // comments; true when a token follows.
        bool skipToToken() {
            while (this->position < this->text.size()) {
                const char character = this->text.at(this->position);
                if (std::isspace(static_cast<unsigned char>(character))) {
                    ++this->position;
                } else if (character == '/' && this->position + 1 < this->text.size() &&
                           this->text.at(this->position + 1) == '/') {
                    while (this->position < this->text.size() && this->text.at(this->position) != '\n') {
                        ++this->position;
                    }
                } else {
                    return true;
                }
            }
            return false;
        }

        char peek() const {
            return this->text.at(this->position);
        }

        void advance() {
            ++this->position;
        }

        // A quoted or bare string at the position; nullopt when a quoted one is not closed.
        std::optional<std::string> readString() {
            std::string result;
            if (this->peek() != '"') {
                while (this->position < this->text.size()) {
                    const char character = this->text.at(this->position);
                    if (std::isspace(static_cast<unsigned char>(character)) || character == '{' || character == '}' ||
                        character == '"') {
                        break;
                    }
                    result.push_back(character);
                    ++this->position;
                }
                return result;
            }
            ++this->position;
            while (this->position < this->text.size()) {
                const char character = this->text.at(this->position);
                ++this->position;
                if (character == '"') {
                    return result;
                }
                if (character == '\\' && this->position < this->text.size()) {
                    const char escaped = this->text.at(this->position);
                    ++this->position;
                    if (escaped == 'n') {
                        result.push_back('\n');
                    } else if (escaped == 't') {
                        result.push_back('\t');
                    } else {
                        result.push_back(escaped);
                    }
                    continue;
                }
                result.push_back(character);
            }
            return std::nullopt;
        }

      private:
        std::string_view text;
        size_t position = 0;
    };

    // The entries up to the closing "}" (inner block) or the end of the text (the file); nullopt on malformed text.
    std::optional<std::vector<ValveDataNode>> readEntries(ValveDataCursor& valveDataCursor, bool innerBlock) {
        std::vector<ValveDataNode> entries;
        while (valveDataCursor.skipToToken()) {
            if (valveDataCursor.peek() == '}') {
                if (!innerBlock) {
                    return std::nullopt;
                }
                valveDataCursor.advance();
                return entries;
            }
            if (valveDataCursor.peek() == '{') {
                return std::nullopt;
            }
            std::optional<std::string> key = valveDataCursor.readString();
            if (!key || !valveDataCursor.skipToToken()) {
                return std::nullopt;
            }
            ValveDataNode valveDataNode;
            valveDataNode.key = std::move(*key);
            if (valveDataCursor.peek() == '{') {
                valveDataCursor.advance();
                std::optional<std::vector<ValveDataNode>> block = readEntries(valveDataCursor, true);
                if (!block) {
                    return std::nullopt;
                }
                valveDataNode.value = std::move(*block);
            } else if (valveDataCursor.peek() == '}') {
                return std::nullopt;
            } else {
                std::optional<std::string> text = valveDataCursor.readString();
                if (!text) {
                    return std::nullopt;
                }
                valveDataNode.value = std::move(*text);
            }
            entries.push_back(std::move(valveDataNode));
        }
        if (innerBlock) {
            return std::nullopt;
        }
        return entries;
    }
}

std::optional<ValveDataNode> ValveDataReader::read(std::string_view text) const {
    ValveDataCursor valveDataCursor(text);
    std::optional<std::vector<ValveDataNode>> entries = readEntries(valveDataCursor, false);
    if (!entries) {
        return std::nullopt;
    }
    ValveDataNode root;
    root.value = std::move(*entries);
    return root;
}
