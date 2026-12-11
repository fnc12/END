#pragma once

#include "save_refusal.h"
#include "saved_record.h"

#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace etg {

    // The bytes of the END triggers chunk of a save game, version 4 and later (END-TRIGGERS-DESIGN.md 9.13):
    // the record count, then each record: its kind (a text), its field count and each field: its name (a text), a
    // tag byte ('i' integer: 8 bytes, 'b' boolean: 1 byte, 't' text) and the value. Little endian; a text is its
    // byte count (4 bytes) and its bytes. Nothing in it depends on the place of a record or a field, so new kinds
    // and fields need no new layout.
    class SavedRecordsCodec {
      public:
        std::string encode(const std::vector<SavedRecord>& savedRecords) const;

        // The records of the bytes; a damaged refusal when they are not the format (cut short, an unknown tag,
        // bytes after the last record).
        std::variant<std::vector<SavedRecord>, SaveRefusal> decode(std::string_view bytes) const;
    };
}
