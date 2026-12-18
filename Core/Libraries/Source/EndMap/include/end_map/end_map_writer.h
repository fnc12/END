#pragma once

// Writes an END map file canonically (END-TRIGGERS-DESIGN.md 7.3): a fresh database in memory
// (page_size 4096, the pinned SQLite's default; rollback journal, never WAL), application_id and
// user_version set, the rows inserted in primary key order in one transaction, VACUUM, then the
// database image taken with sqlite3_serialize (DatabaseImage). The same content gives the same bytes with the same
// SQLite; the identity never depends on it (ContentDigester). A file is written next to its target
// and renamed over it, so a failed write leaves no half file.

#include "map_content.h"
#include "write_error.h"

#include <filesystem>
#include <optional>
#include <string>
#include <variant>

namespace end_map {

    class DatabaseImage;

    class EndMapWriter {
      public:
        // The file's bytes.
        std::variant<std::string, WriteError> write(const MapContent& mapContent) const;

        std::optional<WriteError> writeFile(const MapContent& mapContent, const std::filesystem::path& path) const;

      private:
        // The rows into a fresh storage (makeWritingStorage, src/schema.h), VACUUM, the image. A template over the
        // storage type, which depends on the format version; defined and used in end_map_writer.cpp only.
        template<class Storage>
        std::variant<std::string, WriteError> writeStorage(Storage& storage,
                                                           const DatabaseImage& databaseImage,
                                                           const MapContent& mapContent) const;
    };
}
