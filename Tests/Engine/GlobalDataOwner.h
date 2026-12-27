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

#include <memory>

class GlobalData;

// The engine's GlobalData of one test, as the game makes it before parsing the command line. GlobalData's
// destructor checks TheWritableGlobalData, so the instance is TheWritableGlobalData while it lives; the classes under
// test get it by reference.
class GlobalDataOwner {
  public:
    GlobalDataOwner();
    ~GlobalDataOwner();

    GlobalDataOwner(const GlobalDataOwner&) = delete;
    GlobalDataOwner& operator=(const GlobalDataOwner&) = delete;

    GlobalData& globalData();

  private:
    std::unique_ptr<GlobalData> ownedGlobalData;
};
