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

// How END starts a Steam download tool (DepotDownloader) for the player's own Zero Hour: the program, its
// arguments and the HOME it runs with. The password is never here: not in the arguments, not in the environment.
// The runner writes it to the tool's standard input when the tool asks (DepotDownloaderEventKind::askedForPassword).

#pragma once

#include <string>
#include <vector>

struct SteamDownloadCommand {
    std::string program;
    std::vector<std::string> arguments;

    // The tool keeps the Steam login token under HOME: a throwaway folder, removed after the download, so nothing
    // of the player's login stays on the computer.
    std::string homeFolder;
};
