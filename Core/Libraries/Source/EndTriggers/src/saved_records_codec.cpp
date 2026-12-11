#include "end_triggers/saved_records_codec.h"

#include "byte_reader.h"
#include "byte_writer.h"

#include <cstddef>
#include <optional>
#include <type_traits>

namespace etg {

    namespace {
        constexpr std::uint8_t integerTag = 'i';
        constexpr std::uint8_t booleanTag = 'b';
        constexpr std::uint8_t textTag = 't';

        // The fewest bytes a record (its kind's length, its field count) and a field (its name's length, its tag)
        // take: a count above what the bytes left can hold is damage, never a reason to allocate.
        constexpr std::size_t smallestRecord = 8;
        constexpr std::size_t smallestField = 5;

        SaveRefusal damaged(std::string reason) {
            return SaveRefusal{SaveRefusalKind::damaged, "the END triggers records: " + std::move(reason)};
        }
    }

    std::string SavedRecordsCodec::encode(const std::vector<SavedRecord>& savedRecords) const {
        ByteWriter byteWriter;
        byteWriter.writeUnsigned(static_cast<std::uint32_t>(savedRecords.size()));
        for (const SavedRecord& savedRecord: savedRecords) {
            byteWriter.writeText(savedRecord.kind);
            byteWriter.writeUnsigned(static_cast<std::uint32_t>(savedRecord.savedFields.size()));
            for (const SavedField& savedField: savedRecord.savedFields) {
                byteWriter.writeText(savedField.name);
                std::visit(
                    [&byteWriter](const auto& value) {
                        using Value = std::decay_t<decltype(value)>;
                        if constexpr (std::is_same_v<Value, std::int64_t>) {
                            byteWriter.writeByte(integerTag);
                            byteWriter.writeSigned64(value);
                        } else if constexpr (std::is_same_v<Value, bool>) {
                            byteWriter.writeByte(booleanTag);
                            byteWriter.writeBoolean(value);
                        } else {
                            byteWriter.writeByte(textTag);
                            byteWriter.writeText(value);
                        }
                    },
                    savedField.savedValue);
            }
        }
        return byteWriter.bytes();
    }

    std::variant<std::vector<SavedRecord>, SaveRefusal> SavedRecordsCodec::decode(std::string_view bytes) const {
        ByteReader byteReader(bytes);
        const std::optional<std::uint32_t> recordCount = byteReader.readUnsigned();
        if (!recordCount || *recordCount > byteReader.remaining() / smallestRecord) {
            return damaged("no record count, or more records than bytes");
        }
        std::vector<SavedRecord> savedRecords;
        savedRecords.reserve(*recordCount);
        for (std::uint32_t recordIndex = 0; recordIndex < *recordCount; ++recordIndex) {
            SavedRecord savedRecord;
            std::optional<std::string> kind = byteReader.readText();
            const std::optional<std::uint32_t> fieldCount = byteReader.readUnsigned();
            if (!kind || !fieldCount || *fieldCount > byteReader.remaining() / smallestField) {
                return damaged("record " + std::to_string(recordIndex) + " is cut short");
            }
            savedRecord.kind = std::move(*kind);
            savedRecord.savedFields.reserve(*fieldCount);
            for (std::uint32_t fieldIndex = 0; fieldIndex < *fieldCount; ++fieldIndex) {
                std::optional<std::string> name = byteReader.readText();
                const std::optional<std::uint8_t> tag = byteReader.readByte();
                if (!name || !tag) {
                    return damaged("a field of the record \"" + savedRecord.kind + "\" is cut short");
                }
                SavedField savedField;
                savedField.name = std::move(*name);
                if (*tag == integerTag) {
                    const std::optional<std::int64_t> value = byteReader.readSigned64();
                    if (!value) {
                        return damaged("the field \"" + savedField.name + "\" is cut short");
                    }
                    savedField.savedValue = *value;
                } else if (*tag == booleanTag) {
                    const std::optional<std::uint8_t> value = byteReader.readByte();
                    if (!value || *value > 1) {
                        return damaged("the field \"" + savedField.name + "\" is not a boolean");
                    }
                    savedField.savedValue = *value == 1;
                } else if (*tag == textTag) {
                    std::optional<std::string> value = byteReader.readText();
                    if (!value) {
                        return damaged("the field \"" + savedField.name + "\" is cut short");
                    }
                    savedField.savedValue = std::move(*value);
                } else {
                    return damaged("the field \"" + savedField.name + "\" has the unknown value tag " +
                                   std::to_string(*tag));
                }
                savedRecord.savedFields.push_back(std::move(savedField));
            }
            savedRecords.push_back(std::move(savedRecord));
        }
        if (byteReader.remaining() != 0) {
            return damaged(std::to_string(byteReader.remaining()) + " bytes after the last record");
        }
        return savedRecords;
    }
}
