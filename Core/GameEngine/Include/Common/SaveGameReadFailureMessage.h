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

#include <string>
#include <string_view>

// What a player is told when a save game cannot be read and no part of the game said why (SaveLoadFailureReason):
// which END made the save and which of its parts (a save game block, CHUNK_...) this build could not read. Never a
// crash or a game going on with garbage: the load stops there and the reason names the save's build, so a save of a
// newer END or of a format a release broke is told apart from a damaged file.
class SaveGameReadFailureMessage {
  public:
    // endVersion: the END version the save names (SaveGameInfo::endVersion, "END 0.1.6 (0c92a3795)"), empty for a save
    // of a build before END 0.1.0. blockName: the block that could not be read.
    std::string text(std::string_view endVersion, std::string_view blockName) const;
};
