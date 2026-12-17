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

// GeneralsX @feature fnc12 09/12/2026 Map links from the web: the main menu's side of a link (Common/MapLinkInbox.h).
// The map's map.json from endrts.com says its version, size and SHA-256 (end_links::MapManifest). The map is used as
// it is when the player's copy (Maps/<install name>/<install name>.endmap in the user folder) or the copy shipped with
// the game has that SHA-256; otherwise the file is downloaded, checked against map.json and written over the player's
// copy. A box shows the progress with CANCEL. Done, update() gives the map's MapCache key and the main menu opens the
// Skirmish screen with it.

#pragma once

#include "Common/AsciiString.h"
#include "GameClient/MapLinkFailure.h"

#include "end_links/map_link.h"
#include "end_links/map_manifest.h"

#include <cstdint>
#include <optional>
#include <string>

class GameWindow;

class MapLinkDialog {
  public:
    void open(const end_links::MapLink& mapLink);

    Bool isOpen() const;

    // Every frame of the main menu: the map's MapCache key once it is installed and listed, else empty.
    AsciiString update();

    // The link's map is wanted in the online lobby (?mode=online); the Skirmish screen opens for now.
    Bool wantsOnline() const;

  private:
    enum class Stage {
        manifest,
        file,
    };

    void followManifest();

    void followFile();

    // The MapCache key of an installed copy with the manifest's bytes: the player's copy first, then the shipped one.
    AsciiString installedKey(Bool onlyPlayerCopy) const;

    // The player's copy: <user data>Maps/<install name>/<install name>.endmap.
    std::string playerCopyFolder() const;

    std::string playerCopyPath() const;

    Bool writePlayerCopy(const std::string& bytes) const;

    void showBox(const std::wstring& text);

    void setBoxText(const std::wstring& text);

    void fail(MapLinkFailure mapLinkFailure);

    void close();

    GameWindow* box = nullptr;

    Bool opened = FALSE;

    Stage stage = Stage::manifest;

    end_links::MapLink mapLink;

    std::optional<end_links::MapManifest> mapManifest;

    std::uint64_t shownPercent = 101;

    AsciiString finishedKey;
};
