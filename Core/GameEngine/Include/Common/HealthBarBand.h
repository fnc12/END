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


// The colour of an object's health bar as a player names it at a glance (Drawable::drawHealthBar shades it from green
// at full health through yellow at half to red): -testMapAgent's player sees this, not the hit points.
// Standalone (no engine types): Tests/Catch2/health_bar_band_tests.cpp.

#pragma once

#include <string_view>

class HealthBarBand {
  public:
    // "green" above two thirds of the maximum health, "red" below one third, "yellow" between.
    std::string_view nameFor(float healthRatio) const;
};
