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

// GeneralsX @feature fnc12 09/12/2026 Map links from the web: where a link comes in (Common/MapLinkInbox.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/MapLinkInbox.h"

#include "GameClient/InGameUI.h"
#include "GameClient/MapLinkTexts.h"
#include "GameClient/OnlineConnectDialog.h"
#include "GameLogic/GameLogic.h"
#include "PlatformCacheDirectory.h"

#include "end_links/instance_handoff_client.h"
#include "end_links/map_link_parser.h"

MapLinkInbox TheMapLinkInbox;

namespace {
    // In the user's cache directory: written by the running game, read by a later start.
    constexpr std::string_view portFileName = "EndInstanceZH.port";
}

Bool MapLinkInbox::handOffArguments(Int argumentCount, char** arguments) {
    const end_links::MapLinkParser mapLinkParser;
    const std::optional<std::filesystem::path> portFile = this->portFilePath();
    for (Int index = 1; index < argumentCount; ++index) {
        const std::string_view argument = arguments[index];
        if (!mapLinkParser.isGameLink(argument)) {
            continue;
        }
        if (portFile.has_value() && end_links::InstanceHandoffClient().send(*portFile, argument)) {
            DEBUG_LOG(("MapLinkInbox: the running game took the link; this start quits"));
            return TRUE;
        }
        this->receive(argument);
    }
    if (portFile.has_value() && !this->instanceHandoffServer.open(*portFile)) {
        DEBUG_LOG(("MapLinkInbox: no handoff listener; a second start with a link opens a second game"));
    }
    return FALSE;
}

void MapLinkInbox::receive(std::string_view link) {
    const std::optional<end_links::MapLink> mapLink = end_links::MapLinkParser().parse(link);
    if (!mapLink.has_value()) {
        DEBUG_LOG(("MapLinkInbox: not a map link the game opens, ignored"));
        return;
    }
    if (this->inBattle()) {
        this->noteInBattle(*mapLink);
        return;
    }
    this->waiting = mapLink;
    this->mapLinkStartFlow.linkArrived();
}

void MapLinkInbox::update() {
    for (const std::string& link: this->instanceHandoffServer.poll()) {
        this->receive(link);
    }
}

std::optional<end_links::MapLink> MapLinkInbox::take() {
    std::optional<end_links::MapLink> mapLink = std::move(this->waiting);
    this->waiting.reset();
    return mapLink;
}

void MapLinkInbox::stop() {
    this->instanceHandoffServer.close();
}

MapLinkStartFlow& MapLinkInbox::startFlow() {
    return this->mapLinkStartFlow;
}

std::optional<std::filesystem::path> MapLinkInbox::portFilePath() const {
    const std::optional<std::filesystem::path> cacheDirectory = Platform::GetUserCacheDirectory();
    if (!cacheDirectory.has_value()) {
        return std::nullopt;
    }
    return *cacheDirectory / portFileName;
}

Bool MapLinkInbox::inBattle() const {
    return TheGameLogic != nullptr && TheGameLogic->isInGame() && !TheGameLogic->isInShellGame();
}

void MapLinkInbox::noteInBattle(const end_links::MapLink& mapLink) const {
    if (TheInGameUI == nullptr) {
        return;
    }
    const MapLinkTexts mapLinkTexts(OnlineConnectDialog::russianTexts());
    TheInGameUI->messageNoFormat(UnicodeString(mapLinkTexts.battleNote(mapLink.owner, mapLink.map).c_str()));
}
