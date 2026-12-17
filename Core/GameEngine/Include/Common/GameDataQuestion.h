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

// GeneralsX @feature fnc12 10/12/2026 One question of the "Where is Zero Hour?" dialog (Common/GameDataPrompt.h): its
// words (UTF-8), the folder the folder picker opens in (empty: the system's choice) and, when storePageUrl is set, a
// button that opens that page in the browser and leaves the question open.

#pragma once

#include <string>

struct GameDataQuestion {
    std::string title;
    std::string message;
    std::string chooseButton;
    std::string quitButton;
    std::string pickerTitle;
    std::string startFolder;
    std::string storePageButton;
    std::string storePageUrl;
};
