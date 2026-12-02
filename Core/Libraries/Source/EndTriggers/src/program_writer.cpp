#include "end_triggers/program_writer.h"

#include "program_encoder.h"

#include "end_map/sha256.h"

namespace etg {

    std::string ProgramWriter::write(const Program& program) const {
        return ProgramEncoder().encode(program);
    }

    std::string ProgramWriter::hash(const Program& program) const {
        end_map::Sha256 sha256;
        sha256.add(this->write(program));
        const end_map::Sha256::Digest digest = sha256.finish();
        constexpr std::string_view hexDigits = "0123456789abcdef";
        std::string text;
        text.reserve(digest.size() * 2);
        for (const std::uint8_t byte: digest) {
            text.push_back(hexDigits.at(byte >> 4));
            text.push_back(hexDigits.at(byte & 0x0F));
        }
        return text;
    }
}
