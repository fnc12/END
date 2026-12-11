#pragma once

#include "end_triggers/save_refusal.h"
#include "end_triggers/saved_record.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace etg {

    // Reads the fields of one saved record by name. A read gives the value when the record has the field with
    // that type, none when it has no such field; a field of another type or a field twice is noted as damage. After
    // the reads, problem() also names a field no read asked for: one this build does not know.
    class SavedRecordReader {
      public:
        explicit SavedRecordReader(const SavedRecord& savedRecord);

        std::optional<std::string> text(std::string_view name);

        std::optional<bool> boolean(std::string_view name);

        std::optional<std::int64_t> integer(std::string_view name);

        // An integer that must fit in 32 bits, signed or not: damage noted when it does not.
        std::optional<std::int32_t> signedInteger(std::string_view name);

        std::optional<std::uint32_t> unsignedInteger(std::string_view name);

        // A required field the record lacks: damage noted.
        void require(std::string_view name, bool present);

        std::optional<SaveRefusal> problem() const;

      private:
        template<class Value>
        std::optional<Value> read(std::string_view name, std::string_view typeName);

        void noteDamage(std::string reason);

        const SavedRecord& savedRecord;
        std::vector<bool> taken;
        std::optional<SaveRefusal> firstProblem;
    };
}
