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

// EditorTestMapPath (GameClient/EditorTestMapPath.h): the END Editor's Play test copy is not one of the player's maps.
// The owner saw "Bay of Pigs" under Unofficial Maps on the gaming PC (30/12/2026) after Bay of Pigs had moved into
// EndMaps.big: it was the editor's test copy <user data>/Maps/__EditorTest/__EditorTest.endmap, which holds the edited
// map with its own name.
#include <catch2/catch_all.hpp>

#include "GameClient/EditorTestMapPath.h"

#include <string_view>

TEST_CASE("EditorTestMapPath", "[isTestCopy]") {
    const EditorTestMapPath editorTestMapPath;

    SECTION("the test copy, as the map cache names it on each system") {
        const std::string_view mapPath = GENERATE(
            std::string_view("c:\\users\\player\\onedrive\\documents\\command and conquer generals zero hour "
                             "data\\maps\\__editortest\\__editortest.endmap"),
            std::string_view("/users/player/library/application support/generalsx/generalszh/maps/__editortest/"
                             "__editortest.endmap"),
            std::string_view("/home/player/.local/share/end/maps/__EditorTest/__EditorTest.endmap"),
            std::string_view("maps\\__editortest\\__editortest.map"));
        CHECK(editorTestMapPath.isTestCopy(mapPath));
    }

    SECTION("the player's maps and END's own maps") {
        const std::string_view mapPath =
            GENERATE(std::string_view("c:\\users\\player\\documents\\command and conquer generals zero hour "
                                      "data\\maps\\corridors\\corridors.endmap"),
                     std::string_view("maps\\bay of pigs\\bay of pigs.endmap"),
                     std::string_view("maps\\straight to hormuz\\straight to hormuz.endmap"),
                     std::string_view("/home/player/maps/__editortest2/__editortest2.endmap"),
                     std::string_view("/home/player/maps/my__editortest/my__editortest.endmap"),
                     std::string_view("/home/player/maps/__editortest/bay of pigs/bay of pigs.endmap"));
        CHECK_FALSE(editorTestMapPath.isTestCopy(mapPath));
    }

    SECTION("a path with no folder") {
        CHECK_FALSE(editorTestMapPath.isTestCopy("__editortest.endmap"));
        CHECK_FALSE(editorTestMapPath.isTestCopy(""));
    }
}
