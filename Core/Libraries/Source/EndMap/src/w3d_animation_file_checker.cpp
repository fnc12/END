#include "end_map/w3d_animation_file_checker.h"

#include <cctype>
#include <cstdint>

namespace end_map {

    namespace {
        constexpr std::uint32_t animationChunk = 0x00000200;
        constexpr std::uint32_t animationHeaderChunk = 0x00000201;
        constexpr std::uint32_t compressedAnimationChunk = 0x00000280;
        constexpr std::uint32_t compressedAnimationHeaderChunk = 0x00000281;
        constexpr std::size_t chunkHeaderSize = 8;
        // The header's version, then its 16 byte name.
        constexpr std::size_t headerNameOffset = 4;
        constexpr std::size_t nameFieldSize = 16;
    }

    std::uint32_t W3dAnimationFileChecker::readUnsigned32(const std::vector<char>& bytes, std::size_t offset) const {
        std::uint32_t value = 0;
        for (std::size_t index = 0; index < 4; ++index) {
            value |= std::uint32_t(static_cast<unsigned char>(bytes.at(offset + index))) << (8 * index);
        }
        return value;
    }

    bool W3dAnimationFileChecker::readChunkHeader(const std::vector<char>& bytes,
                                                  std::size_t offset,
                                                  std::size_t end,
                                                  std::uint32_t& type,
                                                  std::size_t& dataSize) const {
        if (end - offset < chunkHeaderSize) {
            return false;
        }
        type = this->readUnsigned32(bytes, offset);
        // The top bit marks a chunk that holds chunks.
        dataSize = this->readUnsigned32(bytes, offset + 4) & 0x7FFFFFFFu;
        return dataSize <= end - offset - chunkHeaderSize;
    }

    std::optional<std::string> W3dAnimationFileChecker::check(std::string_view clipName,
                                                              const std::vector<char>& bytes) const {
        if (bytes.empty()) {
            return "an empty file";
        }
        std::size_t offset = 0;
        while (offset < bytes.size()) {
            std::uint32_t type = 0;
            std::size_t dataSize = 0;
            if (!this->readChunkHeader(bytes, offset, bytes.size(), type, dataSize)) {
                return "a chunk runs past the end of the file";
            }
            if (type != animationChunk && type != compressedAnimationChunk) {
                return "a chunk that is not an animation (type " + std::to_string(type) + ")";
            }
            const std::uint32_t expectedHeader =
                type == animationChunk ? animationHeaderChunk : compressedAnimationHeaderChunk;
            const std::size_t dataStart = offset + chunkHeaderSize;
            const std::size_t dataEnd = dataStart + dataSize;
            std::size_t subOffset = dataStart;
            bool first = true;
            while (subOffset < dataEnd) {
                std::uint32_t subType = 0;
                std::size_t subSize = 0;
                if (!this->readChunkHeader(bytes, subOffset, dataEnd, subType, subSize)) {
                    return "a chunk of the animation runs past its end";
                }
                if (first) {
                    if (subType != expectedHeader) {
                        return "the animation does not start with its header";
                    }
                    if (subSize < headerNameOffset + nameFieldSize * 2) {
                        return "the animation's header is too short";
                    }
                    const std::size_t nameStart = subOffset + chunkHeaderSize + headerNameOffset;
                    std::string name;
                    for (std::size_t index = 0; index < nameFieldSize && bytes.at(nameStart + index) != '\0'; ++index) {
                        name.push_back(char(std::tolower(static_cast<unsigned char>(bytes.at(nameStart + index)))));
                    }
                    if (name != clipName) {
                        return "the animation is named '" + name + "', not '" + std::string(clipName) + "'";
                    }
                    first = false;
                }
                subOffset += chunkHeaderSize + subSize;
            }
            if (first) {
                return "an animation without its header";
            }
            offset = dataEnd;
        }
        return std::nullopt;
    }
}
