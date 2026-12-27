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

// Points fontconfig at the configuration vcpkg built with it, as the game's launcher points it at the copy in the app
// bundle (scripts/build/macos/bundle-macos-zh.sh): the static fontconfig of vcpkg finds no default configuration and
// then knows no font directory. A FONTCONFIG_FILE already set is kept. Construct it before the first fontconfig call.
class FontconfigTestConfiguration {
  public:
    FontconfigTestConfiguration();
};
