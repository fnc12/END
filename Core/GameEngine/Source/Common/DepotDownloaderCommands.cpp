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

// DepotDownloader commands for Zero Hour (Common/DepotDownloaderCommands.h).

#include "Common/DepotDownloaderCommands.h"

DepotDownloaderCommands::DepotDownloaderCommands(std::string_view toolPath, std::string_view homeFolder) :
    toolPath(toolPath), homeFolder(homeFolder) {}

SteamDownloadCommand DepotDownloaderCommands::qrLogin(std::string_view installFolder) const {
    SteamDownloadCommand steamDownloadCommand = this->download(installFolder);
    steamDownloadCommand.arguments.emplace_back("-qr");
    return steamDownloadCommand;
}

SteamDownloadCommand DepotDownloaderCommands::passwordLogin(std::string_view accountName,
                                                            std::string_view installFolder) const {
    // No -password: DepotDownloader then asks for it and reads it from the standard input.
    SteamDownloadCommand steamDownloadCommand = this->download(installFolder);
    steamDownloadCommand.arguments.emplace_back("-username");
    steamDownloadCommand.arguments.emplace_back(accountName);
    return steamDownloadCommand;
}

SteamDownloadCommand DepotDownloaderCommands::download(std::string_view installFolder) const {
    // Steam on a Mac or Linux offers no Zero Hour: the Windows depots hold the game's data.
    SteamDownloadCommand steamDownloadCommand;
    steamDownloadCommand.program = this->toolPath;
    steamDownloadCommand
        .arguments = {"-app", std::string(zeroHourAppId), "-os", "windows", "-dir", std::string(installFolder)};
    steamDownloadCommand.homeFolder = this->homeFolder;
    return steamDownloadCommand;
}
