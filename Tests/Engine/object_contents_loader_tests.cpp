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

// ObjectContentsLoader (GameLogic/ObjectContentsLoader.h) with ObjectContentsServicesMock and TestMapMock: one test
// case per function, a section per branch; each checks the whole call lists. The objects, teams and templates are
// addresses the loader only passes on.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>

#include "GameLogic/ObjectContentsLoader.h"
#include "ObjectContentsServicesMock.h"
#include "TestMapMock.h"

#include <cstdint>

namespace {
    // Distinct addresses for the objects, the team and the templates of a test.
    template<typename Type>
    Type& fake(std::uintptr_t address) {
        return *reinterpret_cast<Type*>(address);
    }

    using Services = ObjectContentsServicesMock;
    using Notes = TestMapMock;
}

TEST_CASE("ObjectContentsLoader", "[constructor]") {
    ObjectContentsServicesMock objectContentsServicesMock;
    TestMapMock testMapMock;

    const ObjectContentsLoader objectContentsLoader(objectContentsServicesMock, &testMapMock);

    CHECK(objectContentsServicesMock.calls.empty());
    CHECK(testMapMock.calls.empty());
}

TEST_CASE("ObjectContentsLoader", "[load]") {
    Object& containerObject = fake<Object>(0x1000);
    Team& team = fake<Team>(0x2000);
    const ThingTemplate* rangerTemplate = &fake<const ThingTemplate>(0x3000);
    const ThingTemplate* defenderTemplate = &fake<const ThingTemplate>(0x3100);
    Object* firstObject = &fake<Object>(0x4000);
    Object* secondObject = &fake<Object>(0x4100);
    Object* thirdObject = &fake<Object>(0x4200);
    ObjectContentsServicesMock objectContentsServicesMock;
    objectContentsServicesMock.templates = {{"AmericaInfantryRanger", rangerTemplate},
                                            {"AmericaInfantryMissileDefender", defenderTemplate}};
    objectContentsServicesMock.createdObjects = {firstObject, secondObject, thirdObject};
    objectContentsServicesMock.room = 4;
    TestMapMock testMapMock;
    ObjectContentsLoader objectContentsLoader(objectContentsServicesMock, &testMapMock);
    const std::string_view twoRangersAndADefender = "AmericaInfantryRanger:2;AmericaInfantryMissileDefender:1";

    SECTION("an empty text: nothing put inside, not refused, nothing noted") {
        CHECK(objectContentsLoader.load(containerObject, team, ""));

        CHECK(objectContentsServicesMock.calls.empty());
        CHECK(testMapMock.calls.empty());
    }

    SECTION("a text that breaks the format: refused with the parser's problem, nothing asked of the engine") {
        CHECK_FALSE(objectContentsLoader.load(containerObject, team, "AmericaInfantryRanger"));

        CHECK(objectContentsServicesMock.calls.empty());
        const std::vector<Notes::Call> expectedNotes = {Notes::NoteObjectContentsRefusedCall{
            &containerObject,
            "entry 1 'AmericaInfantryRanger': no ':' between the template and the count"}};
        CHECK(testMapMock.calls == expectedNotes);
    }

    SECTION("a container without a contain module: refused") {
        objectContentsServicesMock.hasContainResult = FALSE;

        CHECK_FALSE(objectContentsLoader.load(containerObject, team, twoRangersAndADefender));

        const std::vector<Services::Call> expectedCalls = {Services::HasContainCall{&containerObject}};
        CHECK(objectContentsServicesMock.calls == expectedCalls);
        const std::vector<Notes::Call> expectedNotes = {
            Notes::NoteObjectContentsRefusedCall{&containerObject, "the object has no contain module"}};
        CHECK(testMapMock.calls == expectedNotes);
    }

    SECTION("an unknown template: refused before any object is made") {
        CHECK_FALSE(objectContentsLoader.load(containerObject, team, "AmericaInfantryRanger:1;NoSuchUnit:1"));

        const std::vector<Services::Call> expectedCalls = {Services::HasContainCall{&containerObject},
                                                           Services::FindTemplateCall{"AmericaInfantryRanger"},
                                                           Services::FindTemplateCall{"NoSuchUnit"}};
        CHECK(objectContentsServicesMock.calls == expectedCalls);
        const std::vector<Notes::Call> expectedNotes = {
            Notes::NoteObjectContentsRefusedCall{&containerObject, "no template NoSuchUnit"}};
        CHECK(testMapMock.calls == expectedNotes);
    }

    SECTION("every object taken: all put inside, the count noted") {
        CHECK(objectContentsLoader.load(containerObject, team, twoRangersAndADefender));

        const std::vector<Services::Call> expectedCalls = {
            Services::HasContainCall{&containerObject},
            Services::FindTemplateCall{"AmericaInfantryRanger"},
            Services::FindTemplateCall{"AmericaInfantryMissileDefender"},
            Services::CreateObjectCall{rangerTemplate, &team, &containerObject},
            Services::IsValidContainerForCall{&containerObject, firstObject, FALSE},
            Services::IsValidContainerForCall{&containerObject, firstObject, TRUE},
            Services::AddToContainCall{&containerObject, firstObject},
            Services::CreateObjectCall{rangerTemplate, &team, &containerObject},
            Services::IsValidContainerForCall{&containerObject, secondObject, FALSE},
            Services::IsValidContainerForCall{&containerObject, secondObject, TRUE},
            Services::AddToContainCall{&containerObject, secondObject},
            Services::CreateObjectCall{defenderTemplate, &team, &containerObject},
            Services::IsValidContainerForCall{&containerObject, thirdObject, FALSE},
            Services::IsValidContainerForCall{&containerObject, thirdObject, TRUE},
            Services::AddToContainCall{&containerObject, thirdObject}};
        CHECK(objectContentsServicesMock.calls == expectedCalls);
        const std::vector<Notes::Call> expectedNotes = {Notes::NoteObjectContentsCall{3}};
        CHECK(testMapMock.calls == expectedNotes);
    }

    SECTION("without a -testMap run: put inside, nothing noted") {
        ObjectContentsLoader loaderWithoutTestMap(objectContentsServicesMock, nullptr);

        CHECK(loaderWithoutTestMap.load(containerObject, team, "AmericaInfantryRanger:1"));

        const std::vector<Services::Call> expectedCalls = {
            Services::HasContainCall{&containerObject},
            Services::FindTemplateCall{"AmericaInfantryRanger"},
            Services::CreateObjectCall{rangerTemplate, &team, &containerObject},
            Services::IsValidContainerForCall{&containerObject, firstObject, FALSE},
            Services::IsValidContainerForCall{&containerObject, firstObject, TRUE},
            Services::AddToContainCall{&containerObject, firstObject}};
        CHECK(objectContentsServicesMock.calls == expectedCalls);
        CHECK(testMapMock.calls.empty());
    }

    SECTION("a refused list without a -testMap run: refused, nothing noted") {
        ObjectContentsLoader loaderWithoutTestMap(objectContentsServicesMock, nullptr);

        CHECK_FALSE(loaderWithoutTestMap.load(containerObject, team, "NoSuchUnit:1"));

        const std::vector<Services::Call> expectedCalls = {Services::HasContainCall{&containerObject},
                                                           Services::FindTemplateCall{"NoSuchUnit"}};
        CHECK(objectContentsServicesMock.calls == expectedCalls);
        CHECK(testMapMock.calls.empty());
    }

    SECTION("an object the container does not take: it and those put inside before it are destroyed, refused") {
        objectContentsServicesMock.takesObjects = FALSE;

        CHECK_FALSE(objectContentsLoader.load(containerObject, team, "AmericaInfantryRanger:1"));

        const std::vector<Services::Call> expectedCalls = {
            Services::HasContainCall{&containerObject},
            Services::FindTemplateCall{"AmericaInfantryRanger"},
            Services::CreateObjectCall{rangerTemplate, &team, &containerObject},
            Services::IsValidContainerForCall{&containerObject, firstObject, FALSE},
            Services::DestroyObjectCall{firstObject}};
        CHECK(objectContentsServicesMock.calls == expectedCalls);
        const std::vector<Notes::Call> expectedNotes = {
            Notes::NoteObjectContentsRefusedCall{&containerObject, "it does not take AmericaInfantryRanger"}};
        CHECK(testMapMock.calls == expectedNotes);
    }

    SECTION("more objects than room: the last made and those inside (last first) destroyed, refused") {
        objectContentsServicesMock.room = 2;

        CHECK_FALSE(objectContentsLoader.load(containerObject, team, twoRangersAndADefender));

        const std::vector<Services::Call> expectedCalls = {
            Services::HasContainCall{&containerObject},
            Services::FindTemplateCall{"AmericaInfantryRanger"},
            Services::FindTemplateCall{"AmericaInfantryMissileDefender"},
            Services::CreateObjectCall{rangerTemplate, &team, &containerObject},
            Services::IsValidContainerForCall{&containerObject, firstObject, FALSE},
            Services::IsValidContainerForCall{&containerObject, firstObject, TRUE},
            Services::AddToContainCall{&containerObject, firstObject},
            Services::CreateObjectCall{rangerTemplate, &team, &containerObject},
            Services::IsValidContainerForCall{&containerObject, secondObject, FALSE},
            Services::IsValidContainerForCall{&containerObject, secondObject, TRUE},
            Services::AddToContainCall{&containerObject, secondObject},
            Services::CreateObjectCall{defenderTemplate, &team, &containerObject},
            Services::IsValidContainerForCall{&containerObject, thirdObject, FALSE},
            Services::IsValidContainerForCall{&containerObject, thirdObject, TRUE},
            Services::DestroyObjectCall{thirdObject},
            Services::RemoveFromContainCall{&containerObject, secondObject},
            Services::DestroyObjectCall{secondObject},
            Services::RemoveFromContainCall{&containerObject, firstObject},
            Services::DestroyObjectCall{firstObject}};
        CHECK(objectContentsServicesMock.calls == expectedCalls);
        const std::vector<Notes::Call> expectedNotes = {
            Notes::NoteObjectContentsRefusedCall{&containerObject,
                                                 "no room for AmericaInfantryMissileDefender after 2 objects"}};
        CHECK(testMapMock.calls == expectedNotes);
    }

    SECTION("an object that could not be made: those put inside before it destroyed, refused") {
        objectContentsServicesMock.createdObjects = {firstObject};

        CHECK_FALSE(objectContentsLoader.load(containerObject, team, "AmericaInfantryRanger:2"));

        const std::vector<Services::Call> expectedCalls = {
            Services::HasContainCall{&containerObject},
            Services::FindTemplateCall{"AmericaInfantryRanger"},
            Services::CreateObjectCall{rangerTemplate, &team, &containerObject},
            Services::IsValidContainerForCall{&containerObject, firstObject, FALSE},
            Services::IsValidContainerForCall{&containerObject, firstObject, TRUE},
            Services::AddToContainCall{&containerObject, firstObject},
            Services::CreateObjectCall{rangerTemplate, &team, &containerObject},
            Services::RemoveFromContainCall{&containerObject, firstObject},
            Services::DestroyObjectCall{firstObject}};
        CHECK(objectContentsServicesMock.calls == expectedCalls);
        const std::vector<Notes::Call> expectedNotes = {
            Notes::NoteObjectContentsRefusedCall{&containerObject, "no object AmericaInfantryRanger could be made"}};
        CHECK(testMapMock.calls == expectedNotes);
    }
}
