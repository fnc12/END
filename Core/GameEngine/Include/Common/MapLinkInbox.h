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

// GeneralsX @feature fnc12 09/12/2026 Map links from the web (endrts://map/<owner>/<map>[?mode=...]):
// where a link comes in and waits for the main menu. A link arrives
//   - as an argument of the game's start (Windows' registry command and Linux' .desktop file pass it so);
//   - from SDL as a dropped "file" (macOS hands the app its URLs as Apple events; SDL3 turns them into
//     SDL_EVENT_DROP_FILE with the link as the text), when the game already runs and when it starts by the link;
//   - from a later start of the game (InstanceHandoffServer): that start gives its link here and quits, so
//     there is never a second game.
// Outside a battle the newest link waits until the main menu takes it (MapLinkDialog). In a battle a link
// only gets a note in the corner (the owner's rule: never interrupt the fight) and is not kept.
// GeneralsX @feature fnc12 10/12/2026 A link that starts the game skips the intro and the main menu and opens its
// Skirmish screen at once (Common/MapLinkStartFlow.h); startFlow() says whether that is happening.

#pragma once

#include "end_links/instance_handoff_server.h"
#include "end_links/map_link.h"

#include "Common/MapLinkStartFlow.h"

#include <filesystem>
#include <optional>
#include <string_view>

class MapLinkInbox {
  public:
    // Before the engine starts: a link among the arguments goes to the game that already runs. TRUE: it took the
    // link and this start quits. Otherwise the link (if any) waits here and this game listens for later starts.
    Bool handOffArguments(Int argumentCount, char** arguments);

    void receive(std::string_view link);

    // Every frame: the links of later starts.
    void update();

    // The link waiting for the main menu, taken.
    std::optional<end_links::MapLink> take();

    void stop();

    // Whether a link started the game (the intro and the main menu are skipped for it).
    MapLinkStartFlow& startFlow();

  private:
    std::optional<std::filesystem::path> portFilePath() const;

    Bool inBattle() const;

    void noteInBattle(const end_links::MapLink& mapLink) const;

    std::optional<end_links::MapLink> waiting;

    MapLinkStartFlow mapLinkStartFlow;

    end_links::InstanceHandoffServer instanceHandoffServer;
};

extern MapLinkInbox TheMapLinkInbox;
