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

#include <string_view>

class Object;
class TestMapListParser;

// -testMapAnimations (Common/TestMap.h), and the animations of an object of -testMapListObjects. Read only.
class TestMapAnimationReport {
  public:
    explicit TestMapAnimationReport(const TestMapListParser& testMapListParser);

    // -testMapAnimations "skeleton.clip;...": whether each animation is found as the models find it.
    void print(std::string_view animationNames) const;

    // The animation each Draw module of the object's drawable plays now.
    void printObject(const Object& animatedObject) const;

  private:
    const TestMapListParser& testMapListParser;
};
