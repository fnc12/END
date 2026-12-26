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

// end_map::ObjectContentsParser (the text of the map object property objectContents): one test case per function, a
// section per branch, the broken texts through GENERATE.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "end_map/object_contents_parser.h"

#include <string>
#include <tuple>

TEST_CASE("ObjectContentsParser", "[parse]") {
    const end_map::ObjectContentsParser objectContentsParser;

    SECTION("an empty text: no entries, no problem") {
        CHECK(objectContentsParser.parse("") == end_map::ObjectContentsList{});
    }

    SECTION("entries in the text's order, a template listed twice kept twice") {
        const end_map::ObjectContentsList expected{
            {{"AmericaInfantryRanger", 2}, {"AmericaInfantryMissileDefender", 1}, {"AmericaInfantryRanger", 99}},
            ""};

        CHECK(objectContentsParser.parse("AmericaInfantryRanger:2;AmericaInfantryMissileDefender:1;"
                                         "AmericaInfantryRanger:99") == expected);
    }

    SECTION("one entry") {
        const end_map::ObjectContentsList expected{{{"Chem_GLAInfantryRebel", 10}}, ""};

        CHECK(objectContentsParser.parse("Chem_GLAInfantryRebel:10") == expected);
    }

    SECTION("a text that breaks the format: no entries, the first problem") {
        const auto [text, problem] = GENERATE(table<std::string, std::string>({
            {"AmericaInfantryRanger", "entry 1 'AmericaInfantryRanger': no ':' between the template and the count"},
            {":2", "entry 1 ':2': no template"},
            {"Ranger:", "entry 1 'Ranger:': the count is not a number from 1 to 99"},
            {"Ranger:0", "entry 1 'Ranger:0': the count is not a number from 1 to 99"},
            {"Ranger:-1", "entry 1 'Ranger:-1': the count is not a number from 1 to 99"},
            {"Ranger:02", "entry 1 'Ranger:02': the count is not a number from 1 to 99"},
            {"Ranger:100", "entry 1 'Ranger:100': the count is not a number from 1 to 99"},
            {"Ranger:99999999999999999999",
             "entry 1 'Ranger:99999999999999999999': the count is not a number from 1 to 99"},
            {"Ranger:x", "entry 1 'Ranger:x': the count is not a number from 1 to 99"},
            {"Ranger:1:2", "entry 1 'Ranger:1:2': the count is not a number from 1 to 99"},
            {"Ranger:1 ", "entry 1 'Ranger:1 ': the count is not a number from 1 to 99"},
            {"Ran ger:1", "entry 1 'Ran ger:1': white space in the template"},
            {"Ranger:1;", "entry 2 '': no ':' between the template and the count"},
            {";Ranger:1", "entry 1 '': no ':' between the template and the count"},
            {"Ranger:1;;Bunker:1", "entry 2 '': no ':' between the template and the count"},
            {"Ranger:1;Bunker:0", "entry 2 'Bunker:0': the count is not a number from 1 to 99"},
        }));
        INFO(text);

        const end_map::ObjectContentsList expected{{}, problem};

        CHECK(objectContentsParser.parse(text) == expected);
    }
}
