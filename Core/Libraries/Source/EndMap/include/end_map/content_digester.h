#pragma once

// Computes a map's identity from its content (END-TRIGGERS-DESIGN.md 7.3), in one pass over the
// canonical content stream, which is never built in memory:
//
//   stream = integer(format version), then the tables in this order, each as
//            text(table name), integer(row count), then its rows in primary key order, each row its
//            columns in schema order:
//            map_info, map_chunks, map_ini, map_strings, map_files, trigger_categories,
//            trigger_variables, triggers, predefined_initials, and from format version 3 on
//            (FormatVersionRule::slotRulesVersion) map_slots, map_rules (map_slots' starting_money only from
//            version 4 on, FormatVersionRule::startingMoneyAndGeneralPowersVersion)
//   value  = one tag byte (1 integer, 2 text, 3 blob), the length of the bytes as a little endian
//            uint32, then the bytes: an integer (and a flag, 0 or 1) as a little endian int64 (length
//            8), a text as its UTF-8 bytes, a blob as it is.
//
// The CRC (EngineCrc), the length and the SHA-256 are taken of that stream. It depends only on the
// content: not on SQLite, its version, the page layout or how the file was written.

#include "content_digest.h"
#include "map_content.h"

namespace end_map {

    class ContentDigester {
      public:
        ContentDigest digest(const MapContent& mapContent) const;
    };
}
