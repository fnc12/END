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

#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "GlobalDataOwner.h"

#include "Common/GlobalData.h"

GlobalDataOwner::GlobalDataOwner() : ownedGlobalData(std::make_unique<GlobalData>()) {
    TheWritableGlobalData = this->ownedGlobalData.get();
}

// GlobalData's destructor sets TheWritableGlobalData back to null.
GlobalDataOwner::~GlobalDataOwner() = default;

GlobalData& GlobalDataOwner::globalData() {
    return *this->ownedGlobalData;
}
