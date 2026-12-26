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

#pragma once

#include "Lib/BaseType.h"

#include "end_map/object_contents_parser.h"

#include <functional>
#include <string_view>
#include <vector>

class Object;
class ObjectContentsServices;
class Team;
class TestMap;
class ThingTemplate;

// The map object property objectContents at the map load (GameLogic::startNewGame): the objects it lists
// (end_map::ObjectContentsParser) are created on the container's team and put inside it through its contain module,
// as TransportContain's InitialPayload is, before the first frame. All or nothing: a list the container does not take
// whole (a text that breaks the format, an unknown template, a container without a contain module, an object its
// contain module does not take, more than it has room for) is refused, the objects already made for it are
// destroyed and the container stays empty; the map loads. What was put inside and what was refused is noted to the
// -testMap run (TestMap::noteObjectContents, TestMap::noteObjectContentsRefused).
class ObjectContentsLoader {
  public:
    // testMap: the -testMap run, null without one.
    ObjectContentsLoader(ObjectContentsServices& objectContentsServices, TestMap* testMap);

    // Puts the objects of the text inside the container; FALSE when the list was refused. An empty text puts
    // nothing and is not refused.
    Bool load(Object& containerObject, Team& team, std::string_view objectContents);

  private:
    // The template of every entry, in the entries' order; FALSE (and refused) when one is unknown.
    Bool findTemplates(const Object& containerObject,
                       const end_map::ObjectContentsList& objectContentsList,
                       std::vector<std::reference_wrapper<const ThingTemplate>>& thingTemplates);

    // Takes out and destroys the objects already put inside for a refused list.
    void destroyContained(Object& containerObject, const std::vector<std::reference_wrapper<Object>>& containedObjects);

    void refuse(const Object& containerObject, std::string_view reason);

    ObjectContentsServices& objectContentsServices;
    TestMap* testMap = nullptr;
    end_map::ObjectContentsParser objectContentsParser;
};
