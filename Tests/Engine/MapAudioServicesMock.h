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

#include "Common/MapAudioServices.h"

#include <set>
#include <string>
#include <variant>
#include <vector>

// MapAudioServices for the tests: records every call in `calls` (the arguments copied) and answers with its public
// fields. Nothing of the engine is touched.
class MapAudioServicesMock final : public MapAudioServices {
  public:
    struct HasAudioEventCall {
        std::string eventName;

        bool operator==(const HasAudioEventCall&) const = default;
    };

    struct SoundFilePathCall {
        std::string soundName;

        bool operator==(const SoundFilePathCall&) const = default;
    };

    struct MusicFilePathCall {
        std::string musicFileName;

        bool operator==(const MusicFilePathCall&) const = default;
    };

    struct MountFileCall {
        std::string path;
        std::vector<char> bytes;

        bool operator==(const MountFileCall&) const = default;
    };

    struct AddSoundEventCall {
        std::string eventName;
        std::string soundName;

        bool operator==(const AddSoundEventCall&) const = default;
    };

    struct AddMusicEventCall {
        std::string eventName;
        std::string musicFileName;

        bool operator==(const AddMusicEventCall&) const = default;
    };

    using Call = std::variant<HasAudioEventCall,
                              SoundFilePathCall,
                              MusicFilePathCall,
                              MountFileCall,
                              AddSoundEventCall,
                              AddMusicEventCall>;

    // The calls in the order they were made; the const methods (as the interface's) record too.
    mutable std::vector<Call> calls;

    // What the methods answer: hasAudioEvent whether the name is in gameEvents; soundFilePath
    // "Sounds\<sound name>.wav", musicFilePath "Tracks\<file name>"; mountFile false for a path in gameFiles.
    std::set<std::string> gameEvents;
    std::set<std::string> gameFiles;

    bool hasAudioEvent(std::string_view eventName) const override;
    std::string soundFilePath(std::string_view soundName) const override;
    std::string musicFilePath(std::string_view musicFileName) const override;
    bool mountFile(const std::string& path, const std::vector<char>& bytes) override;
    void addSoundEvent(std::string_view eventName, std::string_view soundName) override;
    void addMusicEvent(std::string_view eventName, std::string_view musicFileName) override;
};
