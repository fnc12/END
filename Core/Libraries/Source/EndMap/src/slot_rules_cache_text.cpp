#include "end_map/slot_rules_cache_text.h"

#include "end_map/slot_rule_values.h"

#include <algorithm>
#include <charconv>

namespace end_map {

    namespace {
        constexpr std::string_view yesFlag = "yes";

        constexpr std::string_view noFlag = "no";

        constexpr std::size_t slotColumnCount = 11;

        constexpr std::size_t ruleColumnCount = 2;
    }

    std::string SlotRulesCacheText::lines(const std::vector<MapSlotRow>& mapSlots,
                                          const std::vector<MapRuleRow>& mapRules) const {
        std::string text;
        for (const MapSlotRow& mapSlotRow: mapSlots) {
            text += "  " + std::string(slotKey) + " = " + this->slotValue(mapSlotRow) + "\n";
        }
        for (const MapRuleRow& mapRuleRow: mapRules) {
            text += "  " + std::string(ruleKey) + " = " + this->ruleValue(mapRuleRow) + "\n";
        }
        text += "  " + std::string(readKey) + " = " + std::string(yesFlag) + "\n";
        return text;
    }

    std::string SlotRulesCacheText::slotValue(const MapSlotRow& mapSlotRow) const {
        std::string value = std::to_string(mapSlotRow.position);
        for (const std::string& column: {this->textColumn(mapSlotRow.controller),
                                         std::string(this->flagColumn(mapSlotRow.controllerLocked)),
                                         this->textColumn(mapSlotRow.factions),
                                         std::string(this->flagColumn(mapSlotRow.factionHidden)),
                                         this->textColumn(mapSlotRow.difficulty),
                                         std::string(this->flagColumn(mapSlotRow.difficultyLocked)),
                                         this->textColumn(mapSlotRow.startPositions),
                                         this->textColumn(mapSlotRow.teams),
                                         this->textColumn(mapSlotRow.startingObjects),
                                         this->textColumn(mapSlotRow.startingMoney)}) {
            value += ' ';
            value += column;
        }
        return value;
    }

    std::optional<MapSlotRow> SlotRulesCacheText::readSlot(std::string_view value) const {
        const std::vector<std::string_view> slotColumns = this->columns(value);
        if (slotColumns.size() != slotColumnCount) {
            return std::nullopt;
        }
        MapSlotRow mapSlotRow;
        const std::string_view position = slotColumns.at(0);
        const char* positionEnd = position.data() + position.size();
        const auto [parsedEnd, error] = std::from_chars(position.data(), positionEnd, mapSlotRow.position);
        if (error != std::errc() || parsedEnd != positionEnd || mapSlotRow.position < 0) {
            return std::nullopt;
        }
        const std::optional<bool> controllerLocked = this->readFlagColumn(slotColumns.at(2));
        const std::optional<bool> factionHidden = this->readFlagColumn(slotColumns.at(4));
        const std::optional<bool> difficultyLocked = this->readFlagColumn(slotColumns.at(6));
        if (!controllerLocked.has_value() || !factionHidden.has_value() || !difficultyLocked.has_value()) {
            return std::nullopt;
        }
        mapSlotRow.controller = this->readTextColumn(slotColumns.at(1));
        mapSlotRow.controllerLocked = *controllerLocked;
        mapSlotRow.factions = this->readTextColumn(slotColumns.at(3));
        mapSlotRow.factionHidden = *factionHidden;
        mapSlotRow.difficulty = this->readTextColumn(slotColumns.at(5));
        mapSlotRow.difficultyLocked = *difficultyLocked;
        mapSlotRow.startPositions = this->readTextColumn(slotColumns.at(7));
        mapSlotRow.teams = this->readTextColumn(slotColumns.at(8));
        mapSlotRow.startingObjects = this->readTextColumn(slotColumns.at(9));
        mapSlotRow.startingMoney = this->readTextColumn(slotColumns.at(10));
        return mapSlotRow;
    }

    std::string SlotRulesCacheText::ruleValue(const MapRuleRow& mapRuleRow) const {
        return this->textColumn(mapRuleRow.key) + ' ' + this->textColumn(mapRuleRow.value);
    }

    std::optional<MapRuleRow> SlotRulesCacheText::readRule(std::string_view value) const {
        const std::vector<std::string_view> ruleColumns = this->columns(value);
        if (ruleColumns.size() != ruleColumnCount) {
            return std::nullopt;
        }
        return MapRuleRow{this->readTextColumn(ruleColumns.at(0)), this->readTextColumn(ruleColumns.at(1))};
    }

    std::vector<std::string_view> SlotRulesCacheText::columns(std::string_view value) const {
        std::vector<std::string_view> result;
        std::size_t start = value.find_first_not_of(' ');
        while (start != std::string_view::npos) {
            const std::size_t end = value.find(' ', start);
            result.push_back(value.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
            start = end == std::string_view::npos ? end : value.find_first_not_of(' ', end);
        }
        return result;
    }

    std::string SlotRulesCacheText::textColumn(std::string_view text) const {
        if (text.empty()) {
            return std::string(emptyText);
        }
        std::string column(text);
        std::replace(column.begin(), column.end(), SlotRuleValues::listSeparator, cacheListSeparator);
        return column;
    }

    std::string SlotRulesCacheText::readTextColumn(std::string_view column) const {
        if (column == emptyText) {
            return std::string();
        }
        std::string text(column);
        std::replace(text.begin(), text.end(), cacheListSeparator, SlotRuleValues::listSeparator);
        return text;
    }

    std::string_view SlotRulesCacheText::flagColumn(bool flag) const {
        return flag ? yesFlag : noFlag;
    }

    std::optional<bool> SlotRulesCacheText::readFlagColumn(std::string_view column) const {
        if (column == yesFlag) {
            return true;
        }
        if (column == noFlag) {
            return false;
        }
        return std::nullopt;
    }
}
