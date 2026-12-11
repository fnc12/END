#include "saved_record_reader.h"

#include <cstddef>
#include <limits>

namespace etg {

    SavedRecordReader::SavedRecordReader(const SavedRecord& savedRecord) :
        savedRecord(savedRecord), taken(savedRecord.savedFields.size(), false) {}

    template<class Value>
    std::optional<Value> SavedRecordReader::read(std::string_view name, std::string_view typeName) {
        std::optional<Value> found;
        for (std::size_t index = 0; index < this->savedRecord.savedFields.size(); ++index) {
            const SavedField& savedField = this->savedRecord.savedFields.at(index);
            if (savedField.name != name) {
                continue;
            }
            if (this->taken.at(index) || found) {
                this->noteDamage("the field \"" + savedField.name + "\" twice");
                return std::nullopt;
            }
            this->taken.at(index) = true;
            const Value* value = std::get_if<Value>(&savedField.savedValue);
            if (value == nullptr) {
                this->noteDamage("the field \"" + savedField.name + "\" is not " + std::string(typeName));
                return std::nullopt;
            }
            found = *value;
        }
        return found;
    }

    std::optional<std::string> SavedRecordReader::text(std::string_view name) {
        return this->read<std::string>(name, "a text");
    }

    std::optional<bool> SavedRecordReader::boolean(std::string_view name) {
        return this->read<bool>(name, "a boolean");
    }

    std::optional<std::int64_t> SavedRecordReader::integer(std::string_view name) {
        return this->read<std::int64_t>(name, "an integer");
    }

    std::optional<std::int32_t> SavedRecordReader::signedInteger(std::string_view name) {
        const std::optional<std::int64_t> value = this->integer(name);
        if (!value) {
            return std::nullopt;
        }
        if (*value < std::numeric_limits<std::int32_t>::min() || *value > std::numeric_limits<std::int32_t>::max()) {
            this->noteDamage("the field \"" + std::string(name) + "\" is out of range");
            return std::nullopt;
        }
        return static_cast<std::int32_t>(*value);
    }

    std::optional<std::uint32_t> SavedRecordReader::unsignedInteger(std::string_view name) {
        const std::optional<std::int64_t> value = this->integer(name);
        if (!value) {
            return std::nullopt;
        }
        if (*value < 0 || *value > std::numeric_limits<std::uint32_t>::max()) {
            this->noteDamage("the field \"" + std::string(name) + "\" is out of range");
            return std::nullopt;
        }
        return static_cast<std::uint32_t>(*value);
    }

    void SavedRecordReader::require(std::string_view name, bool present) {
        if (!present) {
            this->noteDamage("no field \"" + std::string(name) + "\"");
        }
    }

    std::optional<SaveRefusal> SavedRecordReader::problem() const {
        if (this->firstProblem) {
            return this->firstProblem;
        }
        for (std::size_t index = 0; index < this->savedRecord.savedFields.size(); ++index) {
            if (!this->taken.at(index)) {
                return SaveRefusal{SaveRefusalKind::unknownContent,
                                   "the record \"" + this->savedRecord.kind + "\" has the field \"" +
                                       this->savedRecord.savedFields.at(index).name +
                                       "\", which this build does not know"};
            }
        }
        return std::nullopt;
    }

    void SavedRecordReader::noteDamage(std::string reason) {
        if (!this->firstProblem) {
            this->firstProblem = SaveRefusal{SaveRefusalKind::damaged,
                                             "the record \"" + this->savedRecord.kind + "\": " + std::move(reason)};
        }
    }
}
