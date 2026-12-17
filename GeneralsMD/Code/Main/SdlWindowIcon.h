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

// GeneralsX @feature fnc12 10/12/2026 END's own icon "A1" (the graphite shield) on the game's window on macOS and
// Linux. On Linux it is the title bar's and the taskbar's icon wherever the desktop cannot match the window to
// studio.fnc.END.desktop; on macOS SDL makes it the application's icon, so the Dock shows it while the game runs even
// though the binary is Contents/Resources/bin/END, outside the bundle's Contents/MacOS (the Dock would not take the
// bundle's end-game.icns for it). The image is built into the program (EndWindowIconImage.h, made by CMakeLists.txt
// from assets/end-game/): no file to find at run time. Windows takes the icon from END.exe's resources (RTS.RC).

#pragma once

struct SDL_Window;

class SdlWindowIcon {
  public:
    // Sets the icon; when SDL cannot, says so on stderr and leaves the window as it is.
    void applyTo(SDL_Window& window) const;
};
