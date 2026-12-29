#pragma once

// The files of an open map that the editor does not edit but an END map keeps (map_ini's solo.ini,
// map_files' readme.txt and assetusage.txt): read when the map is opened (next to an EA map, or from
// the END map), written into the END map by "Save as END map". The preview is drawn again on every
// save, map.ini and map.str are the map's layer (LayerFiles).

#include <map>
#include <optional>
#include <string>

namespace end_editor {

    struct MapSideFiles {
        std::optional<std::string> soloIni;

        std::optional<std::string> readme;

        std::optional<std::string> assetUsage;

        // The map's own animation clips (end_map::MapAssetFileName, "art/w3d/<clip>.w3d" -> the file's
        // bytes): the editor neither shows nor edits them yet, but keeps them through open and save.
        std::map<std::string, std::string> animationFiles;

        // The map's own audio files (end_map::MapAudioFileName, "audio/sounds/<event>.wav" -> the file's bytes):
        // added and deleted by map.audio.*, kept through open and save of an END map.
        std::map<std::string, std::string> audioFiles;

        bool operator==(const MapSideFiles&) const = default;
    };
}
