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

// END @feature fnc12 17/12/2026 Which END build a LAN lobby player is (GameNetwork/EndLobbyBuild.h).

#include "GameNetwork/EndLobbyBuild.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>

EndLobbyBuild::EndLobbyBuild(std::string_view commit, std::uint32_t iniChecksum) {
    // As OnlineRelay::gameVersion names the relay's rooms; a field of the join request holds it whole.
    this->buildIdentity = "END-";
    this->buildIdentity += commit.substr(0, std::min<std::size_t>(commit.size(), 12));
    std::array<char, 16> iniText{};
    std::snprintf(iniText.data(), iniText.size(), "-%08X", unsigned(iniChecksum));
    this->buildIdentity += iniText.data();
}

EndLobbyBuild::EndLobbyBuild(std::string_view identity) :
    buildIdentity(identity.substr(0, std::min(identity.size(), joinFieldSize - 1))) {}

const std::string& EndLobbyBuild::identity() const {
    return this->buildIdentity;
}

void EndLobbyBuild::writeJoinFields(std::uint32_t& magicField,
                                    char* identityField,
                                    std::size_t identityFieldSize) const {
    magicField = joinMagic;
    if (identityField == nullptr || identityFieldSize == 0) {
        return;
    }
    std::memset(identityField, 0, identityFieldSize);
    const std::size_t length = std::min(this->buildIdentity.size(), identityFieldSize - 1);
    std::memcpy(identityField, this->buildIdentity.data(), length);
}

bool EndLobbyBuild::isSameBuild(std::uint32_t magicField,
                                const char* identityField,
                                std::size_t identityFieldSize) const {
    if (magicField != joinMagic || identityField == nullptr) {
        return false;
    }
    const void* zero = std::memchr(identityField, 0, identityFieldSize);
    if (zero == nullptr) {
        return false;
    }
    const std::size_t length = std::size_t(static_cast<const char*>(zero) - identityField);
    return this->isSameBuild(std::string_view(identityField, length));
}

bool EndLobbyBuild::isSameBuild(std::string_view announcedIdentity) const {
    return !announcedIdentity.empty() && announcedIdentity == this->buildIdentity;
}
