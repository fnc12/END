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

// The open map's own audio in the editor (map_audio/): the map.audio.* commands on its audio files
// (MapSideFiles::audioFiles), which the END map saved from it carries in map_files (end_map::MapAudioFiles).
#include "editor_core.h"

#include "map_audio/map_audio_editor.h"

namespace end_editor {

    std::string EditorCore::accept(MapAudioEdit&& command) {
        if (!this->hasMap()) {
            return this->refuse("error:no_map", "Open a map first: its audio belongs to a map");
        }
        this->queueBeforeModelLoading(EditMapAudio{std::move(command)});
        return "";
    }

    void EditorCore::runEditMapAudio(const MapAudioEdit& edit) {
        if (!this->document) {
            return;
        }
        const MapAudioEditor mapAudioEditor;
        const MapAudioEditResult result = mapAudioEditor.run(edit, this->sideFiles.audioFiles);
        const bool refused = !result.error.empty();
        std::string message = result.done;
        std::string noteKind = "info";
        if (refused) {
            message = "error: " + result.error;
            noteKind = "error";
        } else {
            this->audioFilesEdited = true;
        }
        this->editor.setNote(message, noteKind);
        this->updateMapEditState(message);
        this->publishEditor();
    }
}
