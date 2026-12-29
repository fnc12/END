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

// Small audio files for the tests, made byte by byte: a RIFF WAVE file and the start of an MP3 file (what
// end_map::MapAudioFileChecker reads of them).

#include <cstdint>
#include <string>

namespace end_editor_tests {

    inline std::string littleEndian(std::uint32_t value, int byteCount) {
        std::string bytes;
        for (int index = 0; index < byteCount; ++index) {
            bytes.push_back(char((value >> (8 * index)) & 0xFF));
        }
        return bytes;
    }

    inline std::string riffChunk(const std::string& chunkId, const std::string& data) {
        std::string bytes = chunkId + littleEndian(std::uint32_t(data.size()), 4) + data;
        if (data.size() % 2 != 0) {
            bytes.push_back('\0');
        }
        return bytes;
    }

    inline std::string formatChunk(std::uint16_t formatTag, std::uint16_t channels, std::uint16_t bitsPerSample) {
        const std::uint32_t sampleRate = 22050;
        const std::uint16_t blockAlign = std::uint16_t(channels * bitsPerSample / 8);
        return riffChunk("fmt ",
                         littleEndian(formatTag, 2) + littleEndian(channels, 2) + littleEndian(sampleRate, 4) +
                             littleEndian(sampleRate * blockAlign, 4) + littleEndian(blockAlign, 2) +
                             littleEndian(bitsPerSample, 2));
    }

    // A WAVE file of these chunks (formatChunk, riffChunk("data", ...)).
    inline std::string waveOf(const std::string& chunks) {
        return "RIFF" + littleEndian(std::uint32_t(4 + chunks.size()), 4) + "WAVE" + chunks;
    }

    // A WAVE file of 16 bit PCM samples with a short silence.
    inline std::string waveFile(std::uint16_t channels = 1) {
        return waveOf(formatChunk(1, channels, 16) + riffChunk("data", std::string(64, '\0')));
    }

    // The start of an MP3 file: an ID3v2 tag (when tagged) and one MPEG 1 layer III frame header (128 kbit/s,
    // 44100 Hz) with an empty frame.
    inline std::string mp3File(bool tagged = true) {
        std::string bytes;
        if (tagged) {
            bytes += std::string("ID3\x03\x00\x00", 6) + std::string("\x00\x00\x00\x04", 4) + std::string(4, '\0');
        }
        bytes += std::string("\xFF\xFB\x90\x00", 4) + std::string(413, '\0');
        return bytes;
    }
}
