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

// END @feature fnc12 17/12/2026 Which END build a LAN lobby player is, so the lobby keeps different builds apart as the
// END relay does with its rooms (OnlineRelay::gameVersion: "END-<commit, 12 digits>-<INI CRC>"); games of two builds
// can differ in their simulation (they desync) and in what they read (a map of a newer END's format,
// end_map::FormatVersionRule). Zero Hour's own check of the join request's exe and INI CRCs is compiled out (#if
// !RTS_ZEROHOUR, LANAPIhandlers.cpp), so on a real LAN a 0.1.5 client could join any newer host. Two places carry it:
// - the join request (LANMessage::GameToJoin): endBuildMagic and endBuild after EA's fields, in bytes an older client
//   leaves as whatever its stack held (it never clears the message), so a request is of this END only with the magic
//   and a terminated identity that is this build's; the host denies any other with RET_CRC_MISMATCH, the reason a
//   0.1.5 client already shows ("LAN:ErrorCRCMismatch");
// - the host's game options (GameInfoToAsciiString, key EV): a joining client refuses a game whose host is another
//   build, or one without EV (an older END), before it asks to join. Older clients skip the key (GameOptionsReader).
// Standalone (no engine types): Tests/Catch2/end_lobby_build_tests.cpp.

#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

class EndLobbyBuild {
  public:
    // "ENDB": the join request carries an END build identity after it.
    static constexpr std::uint32_t joinMagic = 0x454E4442;

    // The bytes of the join request's identity field, its terminating zero included.
    static constexpr std::size_t joinFieldSize = 32;

    // The identity of the build of that commit (its full hash) and INI CRC, as the relay's rooms name it.
    EndLobbyBuild(std::string_view commit, std::uint32_t iniChecksum);

    // A given identity (-lanTestEndBuild: a test that plays another build).
    explicit EndLobbyBuild(std::string_view identity);

    const std::string& identity() const;

    // Fills the join request's fields.
    void writeJoinFields(std::uint32_t& magicField, char* identityField, std::size_t identityFieldSize) const;

    // The join request is this build's: the magic, a zero within the field, and this identity before it.
    bool isSameBuild(std::uint32_t magicField, const char* identityField, std::size_t identityFieldSize) const;

    // A host's announced identity (EV) is this build's; an empty one (an END before 17/12/2026) is not.
    bool isSameBuild(std::string_view announcedIdentity) const;

  private:
    std::string buildIdentity;
};
