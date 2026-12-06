#include "script_chunk_translator.h"

#include "data_chunk.h"

#include <utility>

namespace end_editor {

    namespace {
        // Chunk versions of Scripts.cpp (K_SCRIPT_*_VERSION_*), as map_scripts.cpp reads them.
        constexpr std::uint16_t scriptVersionWithDelay = 2;
        constexpr std::uint16_t groupVersionWithSubroutine = 2;
        constexpr std::uint16_t conditionVersionWithName = 4;
        constexpr std::uint16_t actionVersionWithName = 2;

        void putU32(std::string& out, std::uint32_t value) {
            for (int i = 0; i < 4; ++i) {
                out.push_back(char((value >> (8 * i)) & 0xFF));
            }
        }
    }

    ScriptChunkTranslator::ScriptChunkTranslator(const std::map<std::uint32_t, std::string>& sourceNames,
                                                 std::function<std::uint32_t(const std::string&)> targetId) :
        sourceNames(sourceNames), targetId(std::move(targetId)) {}

    std::string ScriptChunkTranslator::translate(std::string_view chunk) const {
        std::string out;
        out.reserve(chunk.size());
        std::size_t at = 0;
        this->translateChunk(chunk, at, out);
        if (at != chunk.size()) {
            throw ChunkError(std::to_string(chunk.size() - at) + " bytes after the chunk");
        }
        return out;
    }

    void ScriptChunkTranslator::translateChunk(std::string_view bytes, std::size_t& at, std::string& out) const {
        if (at + DataChunkReader::headerBytes > bytes.size()) {
            throw ChunkError("a chunk header past the end");
        }
        const auto& name = this->sourceName(this->readU32(bytes, at, bytes.size()));
        const auto version = std::uint16_t(std::uint8_t(bytes.at(at + 4)) | (std::uint8_t(bytes.at(at + 5)) << 8));
        const auto size = this->readU32(bytes, at + 6, bytes.size());
        const auto start = at + DataChunkReader::headerBytes;
        const auto end = start + size;
        if (end > bytes.size()) {
            throw ChunkError("chunk " + name + " runs past its parent");
        }
        putU32(out, this->targetId(name));
        out.append(bytes.substr(at + 4, 6));
        at = start;
        if (name == "Script") {
            // Script::WriteScriptDataChunk: name, comment, condition comment, action comment, active, one
            // shot, easy, normal, hard, subroutine, (version 2) delay; then its OrCondition and actions.
            for (int i = 0; i < 4; ++i) {
                this->copyAsciiString(bytes, at, end, out);
            }
            this->copy(bytes, at, 6, end, out);
            if (version >= scriptVersionWithDelay) {
                this->copy(bytes, at, 4, end, out);
            }
            this->translateChildren(bytes, at, end, out);
        } else if (name == "ScriptGroup") {
            // ScriptGroup::WriteGroupDataChunk: name, active, (version 2) subroutine; then its scripts.
            this->copyAsciiString(bytes, at, end, out);
            this->copy(bytes, at, version >= groupVersionWithSubroutine ? 2 : 1, end, out);
            this->translateChildren(bytes, at, end, out);
        } else if (name == "OrCondition") {
            this->translateChildren(bytes, at, end, out);
        } else if (name == "Condition" || name == "ScriptAction" || name == "ScriptActionFalse") {
            // The type, (from these versions on) its name key, then the parameters (no names in them).
            this->copy(bytes, at, 4, end, out);
            const auto nameVersion = name == "Condition" ? conditionVersionWithName : actionVersionWithName;
            if (version >= nameVersion) {
                this->translateNameKey(bytes, at, end, out);
            }
            this->copy(bytes, at, end - at, end, out);
        } else {
            // A chunk the engine does not read inside a script: copied as it is.
            this->copy(bytes, at, end - at, end, out);
        }
        at = end;
    }

    void ScriptChunkTranslator::translateChildren(std::string_view bytes,
                                                  std::size_t at,
                                                  std::size_t end,
                                                  std::string& out) const {
        const auto children = bytes.substr(0, end);
        while (at < end) {
            this->translateChunk(children, at, out);
        }
    }

    void ScriptChunkTranslator::copy(std::string_view bytes,
                                     std::size_t& at,
                                     std::size_t count,
                                     std::size_t end,
                                     std::string& out) const {
        if (at + count > end) {
            throw ChunkError("a read past the end of its chunk");
        }
        out.append(bytes.substr(at, count));
        at += count;
    }

    void ScriptChunkTranslator::copyAsciiString(std::string_view bytes,
                                                std::size_t& at,
                                                std::size_t end,
                                                std::string& out) const {
        if (at + 2 > end) {
            throw ChunkError("a read past the end of its chunk");
        }
        const auto length = std::size_t(std::uint8_t(bytes.at(at)) | (std::uint8_t(bytes.at(at + 1)) << 8));
        this->copy(bytes, at, 2 + length, end, out);
    }

    void ScriptChunkTranslator::translateNameKey(std::string_view bytes,
                                                 std::size_t& at,
                                                 std::size_t end,
                                                 std::string& out) const {
        const auto keyAndType = this->readU32(bytes, at, end);
        const auto id = this->targetId(this->sourceName(keyAndType >> 8));
        putU32(out, (id << 8) | (keyAndType & 0xFF));
        at += 4;
    }

    const std::string& ScriptChunkTranslator::sourceName(std::uint32_t id) const {
        const auto found = this->sourceNames.find(id);
        if (found == this->sourceNames.end()) {
            throw ChunkError("unknown name id " + std::to_string(id));
        }
        return found->second;
    }

    std::uint32_t ScriptChunkTranslator::readU32(std::string_view bytes, std::size_t at, std::size_t end) const {
        if (at + 4 > end) {
            throw ChunkError("a read past the end of its chunk");
        }
        std::uint32_t value = 0;
        for (std::size_t i = 0; i < 4; ++i) {
            value |= std::uint32_t(std::uint8_t(bytes.at(at + i))) << (8 * i);
        }
        return value;
    }
}
