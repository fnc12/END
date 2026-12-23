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


#include "Common/TestMapAgentOrderParser.h"

#include <charconv>
#include <cmath>
#include <cstdlib>
#include <string>
#include <utility>

TestMapAgentOrderList TestMapAgentOrderParser::parseLine(std::string_view line) const {
    TestMapAgentOrderList orderList;
    while (!line.empty()) {
        const std::size_t separator = line.find(';');
        this->parseOrder(line.substr(0, separator), orderList);
        line.remove_prefix(separator == std::string_view::npos ? line.size() : separator + 1);
    }
    return orderList;
}

void TestMapAgentOrderParser::parseOrder(std::string_view text, TestMapAgentOrderList& orderList) const {
    const std::vector<std::string_view> orderWords = this->words(text);
    if (orderWords.empty() || orderWords.at(0) == "wait") {
        return;
    }
    const std::string_view verb = orderWords.at(0);
    if (verb == "quit") {
        orderList.quit = true;
        return;
    }
    TestMapAgentOrder order;
    std::optional<std::vector<std::uint32_t>> objectIds;
    if (orderWords.size() > 1) {
        objectIds = this->parseIds(orderWords.at(1));
    }
    if (verb == "move" || verb == "attackmove") {
        order.kind = verb == "move" ? TestMapAgentOrder::Kind::move : TestMapAgentOrder::Kind::attackMove;
        std::optional<float> x;
        std::optional<float> y;
        if (orderWords.size() == 4) {
            x = this->parseCoordinate(orderWords.at(2));
            y = this->parseCoordinate(orderWords.at(3));
        }
        if (!objectIds || !x || !y) {
            orderList.errors.push_back(std::string(text) + ": expected " + std::string(verb) + " <ids> <x> <y>");
            return;
        }
        order.x = *x;
        order.y = *y;
    } else if (verb == "attack") {
        std::optional<std::uint32_t> targetId;
        if (orderWords.size() == 3) {
            targetId = this->parseId(orderWords.at(2));
        }
        if (!objectIds || !targetId) {
            orderList.errors.push_back(std::string(text) + ": expected attack <ids> <target id>");
            return;
        }
        order.kind = TestMapAgentOrder::Kind::attack;
        order.targetId = *targetId;
    } else if (verb == "stop") {
        if (!objectIds || orderWords.size() != 2) {
            orderList.errors.push_back(std::string(text) + ": expected stop <ids>");
            return;
        }
        order.kind = TestMapAgentOrder::Kind::stop;
    } else {
        orderList.errors.push_back(std::string(text) + ": unknown order");
        return;
    }
    order.objectIds = std::move(*objectIds);
    orderList.orders.push_back(std::move(order));
}

std::optional<std::vector<std::uint32_t>> TestMapAgentOrderParser::parseIds(std::string_view text) const {
    std::vector<std::uint32_t> objectIds;
    while (true) {
        const std::size_t plus = text.find('+');
        const std::optional<std::uint32_t> objectId = this->parseId(text.substr(0, plus));
        if (!objectId) {
            return std::nullopt;
        }
        objectIds.push_back(*objectId);
        if (plus == std::string_view::npos) {
            return objectIds;
        }
        text.remove_prefix(plus + 1);
    }
}

std::optional<std::uint32_t> TestMapAgentOrderParser::parseId(std::string_view text) const {
    std::uint32_t objectId = 0;
    const std::from_chars_result result = std::from_chars(text.data(), text.data() + text.size(), objectId);
    if (text.empty() || result.ec != std::errc() || result.ptr != text.data() + text.size() || objectId == 0) {
        return std::nullopt;
    }
    return objectId;
}

std::optional<float> TestMapAgentOrderParser::parseCoordinate(std::string_view text) const {
    // std::from_chars of a float is missing from older standard libraries (Apple's before macOS 13.3): strtof of a copy,
    // which is null-terminated.
    const std::string copy(text);
    char* end = nullptr;
    const float value = std::strtof(copy.c_str(), &end);
    if (copy.empty() || end != copy.c_str() + copy.size() || !std::isfinite(value)) {
        return std::nullopt;
    }
    return value;
}

std::vector<std::string_view> TestMapAgentOrderParser::words(std::string_view text) const {
    std::vector<std::string_view> found;
    std::size_t position = 0;
    while (position < text.size()) {
        const std::size_t start = text.find_first_not_of(" \t\r\n", position);
        if (start == std::string_view::npos) {
            break;
        }
        const std::size_t end = text.find_first_of(" \t\r\n", start);
        found.push_back(text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
        position = end == std::string_view::npos ? text.size() : end;
    }
    return found;
}
