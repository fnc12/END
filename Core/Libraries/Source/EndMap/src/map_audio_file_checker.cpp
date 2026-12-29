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

#include "end_map/map_audio_file_checker.h"

#include "end_map/map_audio_file_name.h"

namespace end_map {

    namespace {
        // WAVE format tags (mmreg.h): the two Miles plays as sounds.
        constexpr std::uint16_t pcmFormat = 0x0001;
        constexpr std::uint16_t imaAdpcmFormat = 0x0011;

        // The size of a RIFF chunk header: its id and its data size.
        constexpr std::size_t chunkHeaderSize = 8;

        // The fields of a "fmt " chunk up to the bits per sample.
        constexpr std::size_t formatChunkSize = 16;

        // An ID3v2 tag's header, and its footer when the header's flags say it has one.
        constexpr std::size_t id3HeaderSize = 10;
        constexpr std::uint8_t id3FooterFlag = 0x10;

        // An MPEG audio frame header.
        constexpr std::size_t mpegFrameHeaderSize = 4;
    }

    std::optional<std::string> MapAudioFileChecker::check(MapAudioKind mapAudioKind,
                                                          std::string_view extension,
                                                          const std::vector<char>& bytes) const {
        if (bytes.empty()) {
            return "the file is empty";
        }
        const std::string_view fileBytes(bytes.data(), bytes.size());
        if (extension == MapAudioFileName::waveExtension) {
            return this->checkWave(mapAudioKind, fileBytes);
        }
        if (extension == MapAudioFileName::mp3Extension && mapAudioKind == MapAudioKind::music) {
            return this->checkMp3(fileBytes);
        }
        return "a sound is a .wav file, music a .mp3 or .wav file";
    }

    std::optional<std::string> MapAudioFileChecker::checkWave(MapAudioKind mapAudioKind, std::string_view bytes) const {
        if (bytes.size() < 12 || bytes.substr(0, 4) != "RIFF" || bytes.substr(8, 4) != "WAVE") {
            return "not a WAVE file (no RIFF WAVE header)";
        }
        bool hasFormat = false;
        bool hasData = false;
        std::size_t offset = 12;
        while (offset < bytes.size()) {
            if (bytes.size() - offset < chunkHeaderSize) {
                return "a chunk header is cut short";
            }
            const std::string_view chunkId = bytes.substr(offset, 4);
            const std::size_t chunkSize = this->readUnsigned32(bytes, offset + 4);
            const std::size_t dataOffset = offset + chunkHeaderSize;
            if (chunkSize > bytes.size() - dataOffset) {
                return "the chunk '" + std::string(chunkId) + "' runs past the end of the file";
            }
            if (chunkId == "fmt ") {
                if (chunkSize < formatChunkSize) {
                    return "the format chunk is too short";
                }
                const std::uint16_t formatTag = this->readUnsigned16(bytes, dataOffset);
                const std::uint16_t channels = this->readUnsigned16(bytes, dataOffset + 2);
                const std::uint32_t sampleRate = this->readUnsigned32(bytes, dataOffset + 4);
                const std::uint16_t bitsPerSample = this->readUnsigned16(bytes, dataOffset + 14);
                const bool pcm = formatTag == pcmFormat && (bitsPerSample == 8 || bitsPerSample == 16);
                const bool imaAdpcm = formatTag == imaAdpcmFormat && bitsPerSample == 4;
                if (!pcm && !imaAdpcm) {
                    return "the samples are neither PCM of 8 or 16 bits nor IMA ADPCM";
                }
                if (sampleRate == 0) {
                    return "no sample rate";
                }
                if (mapAudioKind == MapAudioKind::sound && channels != 1) {
                    return "a sound has one channel (mono)";
                }
                if (channels != 1 && channels != 2) {
                    return "music has one or two channels";
                }
                hasFormat = true;
            } else if (chunkId == "data") {
                if (!hasFormat) {
                    return "the data chunk comes before the format chunk";
                }
                if (chunkSize == 0) {
                    return "the data chunk holds no sound";
                }
                hasData = true;
            }
            // Chunks are padded to an even size; the pad byte of the last chunk may be missing.
            offset = dataOffset + chunkSize + (chunkSize % 2);
        }
        if (!hasFormat) {
            return "no format chunk";
        }
        if (!hasData) {
            return "no data chunk";
        }
        return std::nullopt;
    }

    std::optional<std::string> MapAudioFileChecker::checkMp3(std::string_view bytes) const {
        std::size_t offset = 0;
        if (bytes.starts_with("ID3")) {
            if (bytes.size() < id3HeaderSize) {
                return "the ID3 tag is cut short";
            }
            std::size_t tagSize = 0;
            for (std::size_t index = 6; index < id3HeaderSize; ++index) {
                const auto sizeByte = std::uint8_t(bytes.at(index));
                if (sizeByte >= 0x80) {
                    return "the ID3 tag's size is not a sync safe number";
                }
                tagSize = tagSize * 0x80 + sizeByte;
            }
            offset = id3HeaderSize + tagSize;
            if ((std::uint8_t(bytes.at(5)) & id3FooterFlag) != 0) {
                offset += id3HeaderSize;
            }
        }
        if (offset > bytes.size() || bytes.size() - offset < mpegFrameHeaderSize) {
            return "no MPEG audio frame after the ID3 tag";
        }
        const auto first = std::uint8_t(bytes.at(offset));
        const auto second = std::uint8_t(bytes.at(offset + 1));
        const auto third = std::uint8_t(bytes.at(offset + 2));
        const bool frameSync = first == 0xFF && (second & 0xE0) == 0xE0;
        const unsigned version = (second >> 3) & 0x03;
        const unsigned layer = (second >> 1) & 0x03;
        if (!frameSync || version == 1 || layer != 1) {
            return "not an MP3 file (no MPEG audio layer III frame at its start)";
        }
        const unsigned bitrateIndex = third >> 4;
        const unsigned sampleRateIndex = (third >> 2) & 0x03;
        if (bitrateIndex == 0 || bitrateIndex == 0x0F || sampleRateIndex == 0x03) {
            return "the first MPEG frame has no valid bit rate or sample rate";
        }
        return std::nullopt;
    }

    std::uint32_t MapAudioFileChecker::readUnsigned32(std::string_view bytes, std::size_t offset) const {
        return std::uint32_t(std::uint8_t(bytes.at(offset))) |
               (std::uint32_t(std::uint8_t(bytes.at(offset + 1))) << 8) |
               (std::uint32_t(std::uint8_t(bytes.at(offset + 2))) << 16) |
               (std::uint32_t(std::uint8_t(bytes.at(offset + 3))) << 24);
    }

    std::uint16_t MapAudioFileChecker::readUnsigned16(std::string_view bytes, std::size_t offset) const {
        return std::uint16_t(std::uint8_t(bytes.at(offset)) | (std::uint8_t(bytes.at(offset + 1)) << 8));
    }
}
