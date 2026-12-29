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

// The commands of a map's own audio, "map.audio.*", as typed values: read once at the C ABI boundary
// (MapAudioCommandParser), run by MapAudioEditor on the map's audio files (MapSideFiles::audioFiles). They are not
// undo steps: the files are kept beside the map like its animation clips, and map.audio.delete takes one away again.

#include "add_map_audio.h"
#include "delete_map_audio.h"

#include <variant>

namespace end_editor {

    using MapAudioEdit = std::variant<AddMapAudio, DeleteMapAudio>;
}
