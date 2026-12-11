#include "byte_writer.h"

namespace etg {

    void ByteWriter::writeByte(std::uint8_t value) {
        this->written.push_back(static_cast<char>(value));
    }

    void ByteWriter::writeBoolean(bool value) {
        if (value) {
            this->writeByte(1);
        } else {
            this->writeByte(0);
        }
    }

    void ByteWriter::writeUnsigned(std::uint32_t value) {
        for (int shift = 0; shift < 32; shift += 8) {
            this->writeByte(static_cast<std::uint8_t>((value >> shift) & 0xFFu));
        }
    }

    void ByteWriter::writeSigned(std::int32_t value) {
        this->writeUnsigned(static_cast<std::uint32_t>(value));
    }

    void ByteWriter::writeSigned64(std::int64_t value) {
        const auto bits = static_cast<std::uint64_t>(value);
        for (int shift = 0; shift < 64; shift += 8) {
            this->writeByte(static_cast<std::uint8_t>((bits >> shift) & 0xFFu));
        }
    }

    void ByteWriter::writeText(std::string_view text) {
        this->writeUnsigned(static_cast<std::uint32_t>(text.size()));
        this->written.append(text);
    }

    const std::string& ByteWriter::bytes() const {
        return this->written;
    }
}
