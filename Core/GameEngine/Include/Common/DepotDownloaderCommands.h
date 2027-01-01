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

// The DepotDownloader commands that download Zero Hour's Windows files (the same files on every system) from the
// player's own Steam account: by a QR code for the Steam app on the phone, or by the account name (the password then
// goes to the tool's standard input). https://github.com/SteamRE/DepotDownloader (GPL-2.0), run as a separate
// program, downloaded when the player asks for it, not shipped with END.

#pragma once

#include <string>
#include <string_view>

#include "Common/SteamDownloadCommand.h"

class DepotDownloaderCommands {
  public:
    DepotDownloaderCommands(std::string_view toolPath, std::string_view homeFolder);

    SteamDownloadCommand qrLogin(std::string_view installFolder) const;

    SteamDownloadCommand passwordLogin(std::string_view accountName, std::string_view installFolder) const;

    // Command & Conquer Generals Zero Hour on Steam.
    static constexpr std::string_view zeroHourAppId = "2732960";

  private:
    SteamDownloadCommand download(std::string_view installFolder) const;

    std::string toolPath;
    std::string homeFolder;
};
