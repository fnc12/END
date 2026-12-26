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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/CommandLineArguments.h"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <format>
#include <system_error>

CommandLineArguments::CommandLineArguments(std::span<char* const> arguments, std::size_t flagIndex) :
    arguments(arguments), flagIndex(flagIndex), nextIndex(flagIndex + 1) {}

std::size_t CommandLineArguments::remaining() const {
    if (this->nextIndex >= this->arguments.size()) {
        return 0;
    }
    return this->arguments.size() - this->nextIndex;
}

std::optional<std::string_view> CommandLineArguments::peek() const {
    if (this->remaining() == 0) {
        return std::nullopt;
    }
    return std::string_view(this->arguments[this->nextIndex]);
}

bool CommandLineArguments::nextStartsWithDigit() const {
    const std::optional<std::string_view> argument = this->peek();
    return argument.has_value() && !argument->empty() && argument->front() >= '0' && argument->front() <= '9';
}

std::optional<std::string_view> CommandLineArguments::next() {
    std::optional<std::string_view> argument = this->peek();
    if (argument.has_value()) {
        ++this->nextIndex;
    }
    return argument;
}

bool CommandLineArguments::readText(AsciiString& setting) {
    const std::optional<std::string_view> argument = this->next();
    if (!argument.has_value()) {
        return false;
    }
    setting.set(argument->data(), static_cast<int>(argument->size()));
    return true;
}

std::optional<Int> CommandLineArguments::nextInteger() {
    if (this->remaining() == 0) {
        return std::nullopt;
    }
    const std::size_t argumentIndex = this->nextIndex;
    ++this->nextIndex;
    return this->integerAt(argumentIndex);
}

std::optional<Int> CommandLineArguments::peekInteger() {
    if (this->remaining() == 0) {
        return std::nullopt;
    }
    return this->integerAt(this->nextIndex);
}

bool CommandLineArguments::readInteger(Int& setting) {
    const std::optional<Int> value = this->nextInteger();
    if (!value.has_value()) {
        return false;
    }
    setting = *value;
    return true;
}

std::optional<double> CommandLineArguments::nextDouble() {
    if (this->remaining() == 0) {
        return std::nullopt;
    }
    const std::size_t argumentIndex = this->nextIndex;
    ++this->nextIndex;
    // std::from_chars of a double is missing from older standard libraries (Apple's): strtod, which needs the
    // terminated C string, which every argument of the process is.
    const char* const text = this->arguments[argumentIndex];
    char* end = nullptr;
    const double value = std::strtod(text, &end);
    if (end == text || *end != '\0' || !std::isfinite(value)) {
        this->addNotANumberError(argumentIndex);
        return std::nullopt;
    }
    return value;
}

std::size_t CommandLineArguments::consumedCount() const {
    return this->nextIndex - this->flagIndex;
}

const std::vector<std::string>& CommandLineArguments::errors() const {
    return this->errorTexts;
}

std::optional<Int> CommandLineArguments::integerAt(std::size_t argumentIndex) {
    const std::string_view text = this->arguments[argumentIndex];
    Int value = 0;
    const std::from_chars_result result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (text.empty() || result.ec != std::errc() || result.ptr != text.data() + text.size()) {
        this->addNotANumberError(argumentIndex);
        return std::nullopt;
    }
    return value;
}

void CommandLineArguments::addNotANumberError(std::size_t argumentIndex) {
    this->errorTexts.push_back(
        std::format("{} '{}' is not a number", this->arguments[this->flagIndex], this->arguments[argumentIndex]));
}
