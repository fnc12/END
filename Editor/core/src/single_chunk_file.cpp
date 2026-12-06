#include "single_chunk_file.h"

#include "data_chunk.h"

namespace end_editor {

    namespace {
        void putU32(std::string& out, std::uint32_t value) {
            for (int i = 0; i < 4; ++i) {
                out.push_back(char((value >> (8 * i)) & 0xFF));
            }
        }
    }

    std::string SingleChunkFile::make(const std::map<std::uint32_t, std::string>& names,
                                      std::string_view chunkName,
                                      std::uint16_t version,
                                      std::string_view data) const {
        std::uint32_t chunkId = 0;
        std::string out = "CkMp";
        putU32(out, std::uint32_t(names.size()));
        for (const auto& [id, name]: names) {
            out.push_back(char(name.size()));
            out.append(name);
            putU32(out, id);
            if (name == chunkName) {
                chunkId = id;
            }
        }
        if (chunkId == 0) {
            throw ChunkError("the name table has no " + std::string(chunkName));
        }
        putU32(out, chunkId);
        out.push_back(char(version & 0xFF));
        out.push_back(char(version >> 8));
        putU32(out, std::uint32_t(data.size()));
        out.append(data);
        return out;
    }
}
