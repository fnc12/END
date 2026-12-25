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

#pragma once

#include "Common/TestMapModelCameoReport.h"
#include "Common/TestMapTemplateTextReport.h"

#include <string_view>

class Object;
class TestMapAnimationReport;
class TestMapCanMakeName;
class TestMapListParser;

// -testMapListObjects <template;...> (Common/TestMap.h): after the last frame, every object of these templates ("*":
// every object), in the game's object order, with its template, weapons, production queue, build buttons and
// animations; first the model cameos read. Read only.
class TestMapObjectListReport {
  public:
    TestMapObjectListReport(const TestMapListParser& testMapListParser,
                            const TestMapCanMakeName& testMapCanMakeName,
                            const TestMapAnimationReport& testMapAnimationReport);

    void print(std::string_view templateNames) const;

    // How the local player sees the object (PartitionData's shroud status).
    std::string_view shroudName(const Object& object) const;

  private:
    // One object of -testMapListObjects and its build buttons.
    void printObject(Object& object) const;

    const TestMapListParser& testMapListParser;
    const TestMapCanMakeName& testMapCanMakeName;
    const TestMapAnimationReport& testMapAnimationReport;
    TestMapTemplateTextReport testMapTemplateTextReport;
    TestMapModelCameoReport testMapModelCameoReport;
};
