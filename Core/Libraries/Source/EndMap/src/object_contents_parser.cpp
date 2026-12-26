/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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

#include "end_map/object_contents_parser.h"

namespace end_map {

    ObjectContentsList ObjectContentsParser::parse(std::string_view text) const {
        ObjectContentsList objectContentsList;
        if (text.empty()) {
            return objectContentsList;
        }
        std::size_t entryStart = 0;
        while (true) {
            const std::size_t entryEnd = text.find(entrySeparator, entryStart);
            const std::string_view entryText =
                text.substr(entryStart,
                            entryEnd == std::string_view::npos ? std::string_view::npos : entryEnd - entryStart);
            std::string problem;
            std::optional<ObjectContentsEntry> entry = this->parseEntry(entryText, problem);
            if (!entry) {
                const std::size_t entryNumber = objectContentsList.entries.size() + 1;
                objectContentsList.entries.clear();
                objectContentsList.problem =
                    "entry " + std::to_string(entryNumber) + " '" + std::string(entryText) + "': " + problem;
                return objectContentsList;
            }
            objectContentsList.entries.push_back(std::move(*entry));
            if (entryEnd == std::string_view::npos) {
                return objectContentsList;
            }
            entryStart = entryEnd + 1;
        }
    }

    std::optional<ObjectContentsEntry> ObjectContentsParser::parseEntry(std::string_view entryText,
                                                                        std::string& problem) const {
        const std::size_t separator = entryText.find(countSeparator);
        if (separator == std::string_view::npos) {
            problem = "no ':' between the template and the count";
            return std::nullopt;
        }
        const std::string_view templateName = entryText.substr(0, separator);
        if (templateName.empty()) {
            problem = "no template";
            return std::nullopt;
        }
        for (const char character: templateName) {
            if (character == ' ' || character == '\t' || character == '\r' || character == '\n') {
                problem = "white space in the template";
                return std::nullopt;
            }
        }
        const std::optional<std::int64_t> count = this->parseCount(entryText.substr(separator + 1));
        if (!count) {
            problem = "the count is not a number from 1 to " + std::to_string(maximumCount);
            return std::nullopt;
        }
        return ObjectContentsEntry{std::string(templateName), *count};
    }

    std::optional<std::int64_t> ObjectContentsParser::parseCount(std::string_view countText) const {
        if (countText.empty() || countText.front() == '0') {
            return std::nullopt;
        }
        std::int64_t count = 0;
        for (const char character: countText) {
            if (character < '0' || character > '9') {
                return std::nullopt;
            }
            count = count * 10 + (character - '0');
            if (count > maximumCount) {
                return std::nullopt;
            }
        }
        return count;
    }
}
