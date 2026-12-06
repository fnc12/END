#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>

namespace end_editor {

    // Moves a Script or ScriptGroup chunk (and every chunk inside it) from one file's name table to
    // another's: each chunk header's name id, and the name key a Condition (version 4) and a ScriptAction
    // or ScriptActionFalse (version 2) store after their type (DataChunkOutput::writeNameKey: the id
    // shifted by 8 over the type byte). Everything else is copied as it is; the sizes do not change. The
    // layouts are Scripts.cpp's (Script::WriteScriptDataChunk and the others).
    class ScriptChunkTranslator {
      public:
        // `targetId` gives the id of a name in the target table (adding it when the target lacks it).
        ScriptChunkTranslator(const std::map<std::uint32_t, std::string>& sourceNames,
                              std::function<std::uint32_t(const std::string&)> targetId);

        // The whole chunk (its header and data) with the target's ids. Throws ChunkError when it is damaged.
        std::string translate(std::string_view chunk) const;

      private:
        // Translates the chunk at `at` into `out`; `at` moves past it.
        void translateChunk(std::string_view bytes, std::size_t& at, std::string& out) const;
        // The chunks from `at` up to `end`.
        void translateChildren(std::string_view bytes, std::size_t at, std::size_t end, std::string& out) const;
        // Copies `count` bytes from `at`.
        void copy(std::string_view bytes, std::size_t& at, std::size_t count, std::size_t end, std::string& out) const;
        // Copies a string (its 16-bit length, its bytes).
        void copyAsciiString(std::string_view bytes, std::size_t& at, std::size_t end, std::string& out) const;
        // A name key with the target's id for its name.
        void translateNameKey(std::string_view bytes, std::size_t& at, std::size_t end, std::string& out) const;
        const std::string& sourceName(std::uint32_t id) const;
        std::uint32_t readU32(std::string_view bytes, std::size_t at, std::size_t end) const;

        const std::map<std::uint32_t, std::string>& sourceNames;
        std::function<std::uint32_t(const std::string&)> targetId;
    };
}
