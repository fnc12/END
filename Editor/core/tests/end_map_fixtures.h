#pragma once

// END map content for the EndMap tests: every table filled, blobs with every byte value, texts in
// UTF-8.

#include "end_map/format.h"
#include "end_map/game.h"
#include "end_map/map_content.h"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace end_map_tests {

    inline std::vector<char> bytesOf(std::string_view text) {
        return std::vector<char>(text.begin(), text.end());
    }

    // Every byte value, `count` times over.
    inline std::vector<char> everyByte(int count) {
        std::vector<char> bytes;
        for (int round = 0; round < count; ++round) {
            for (int value = 0; value < 256; ++value) {
                bytes.push_back(char(value));
            }
        }
        return bytes;
    }

    inline end_map::MapContent fullContent() {
        using namespace end_map;
        MapContent mapContent;
        mapContent.mapInfo = MapInfoRow{1, Format::firstVersion, std::int64_t(Game::zeroHour), 1};
        mapContent.mapChunks.bytes = everyByte(40);  // a few pages
        mapContent.mapIni.push_back(MapIniRow{0, "map.ini", bytesOf(std::string_view("Object A\r\nEnd\0;\xFF", 16))});
        mapContent.mapIni.push_back(MapIniRow{1, "solo.ini", bytesOf("")});
        mapContent.mapStrings.push_back(MapStringRow{0, "MAP:Name", "Hormuz"});
        mapContent.mapStrings.push_back(MapStringRow{1,
                                                     "MAP:Text",
                                                     "Stra\xC3\x9F"
                                                     "e\nzwei"});
        mapContent.mapStrings.push_back(MapStringRow{5, "MAP:Empty", ""});
        mapContent.mapFiles.push_back(MapFileRow{"assetusage.txt", bytesOf("a.w3d\n")});
        mapContent.mapFiles.push_back(MapFileRow{"preview.tga", everyByte(3)});
        mapContent.mapFiles.push_back(MapFileRow{"readme.txt", {}});
        mapContent.triggerCategories.push_back(TriggerCategoryRow{0, "Oil"});
        mapContent.triggerVariables.push_back(TriggerVariableRow{0, "TensionPoints", "integer", "0"});
        mapContent.triggers.push_back(TriggerRow{0, "Kills raise tension", "Oil", true, false, "trigger ..."});
        mapContent.triggers.push_back(TriggerRow{1, "Off", "", false, true, ""});
        mapContent.predefinedInitials.push_back(
            PredefinedInitialRow{0, "DepositAmount[object_type(\"TechOilDerrick\")]", "150"});
        return mapContent;
    }

    template<class Value, class Variant>
    Value valueOf(Variant&& variant) {
        if (!std::holds_alternative<Value>(variant)) {
            FAIL("not the expected alternative");
        }
        return std::get<Value>(std::forward<Variant>(variant));
    }
}
