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

// What a map's own audio file (MapAudioFileName) must be, checked by ContentChecker: a map file comes from other
// players, and each of the game's audio players (Miles on Windows, MiniAudio and OpenAL on macOS and Linux) must
// play it the same. So only what all of them read:
// - a .wav file: a RIFF WAVE file whose "fmt " chunk comes before its "data" chunk, with PCM samples of 8 or 16 bits
//   or IMA ADPCM samples (the only two Miles plays as sounds), a sample rate, and sound in its data chunk; a sound
//   has one channel (the game places sounds in the world, and Miles plays no stereo sound there), music one or two;
// - a .mp3 file (music only): an MPEG audio layer III frame header first, after an ID3v2 tag if it has one.
// Every chunk and tag must fit in the file.

#include "map_audio_kind.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_map {

    class MapAudioFileChecker {
      public:
        // The first rule the bytes of a file of this kind and extension (MapAudioFileName::extension) break, or
        // nothing.
        std::optional<std::string> check(MapAudioKind mapAudioKind,
                                         std::string_view extension,
                                         const std::vector<char>& bytes) const;

      private:
        std::optional<std::string> checkWave(MapAudioKind mapAudioKind, std::string_view bytes) const;

        std::optional<std::string> checkMp3(std::string_view bytes) const;

        std::uint32_t readUnsigned32(std::string_view bytes, std::size_t offset) const;

        std::uint16_t readUnsigned16(std::string_view bytes, std::size_t offset) const;
    };
}
