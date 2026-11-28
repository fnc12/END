#include "string_table.h"

#include <cstdint>
#include <cstring>

namespace end_editor {

    namespace {
        // The four-byte tags as the file stores them (little-endian ints of 'CSF ', 'LBL ', 'STR ', 'STRW').
        constexpr std::uint32_t tag(char a, char b, char c, char d) {
            return std::uint32_t(a) << 24 | std::uint32_t(b) << 16 | std::uint32_t(c) << 8 | std::uint32_t(d);
        }
        constexpr std::uint32_t csfId = tag('C', 'S', 'F', ' ');
        constexpr std::uint32_t labelId = tag('L', 'B', 'L', ' ');
        constexpr std::uint32_t stringId = tag('S', 'T', 'R', ' ');
        constexpr std::uint32_t waveStringId = tag('S', 'T', 'R', 'W');

        class Reader {
          public:
            explicit Reader(std::string_view bytes) : bytes(bytes) {}
            bool u32(std::uint32_t& value) {
                if (this->at + 4 > this->bytes.size()) {
                    return false;
                }
                const auto* p = reinterpret_cast<const unsigned char*>(this->bytes.data() + this->at);
                value = std::uint32_t(p[0]) | std::uint32_t(p[1]) << 8 | std::uint32_t(p[2]) << 16 |
                        std::uint32_t(p[3]) << 24;
                this->at += 4;
                return true;
            }
            bool take(std::size_t count, std::string_view& out) {
                if (this->at + count > this->bytes.size()) {
                    return false;
                }
                out = this->bytes.substr(this->at, count);
                this->at += count;
                return true;
            }

          private:
            std::string_view bytes;
            std::size_t at = 0;
        };

        void appendUtf8(std::string& out, std::uint32_t c) {
            if (c < 0x80) {
                out += char(c);
            } else if (c < 0x800) {
                out += char(0xC0 | (c >> 6));
                out += char(0x80 | (c & 0x3F));
            } else {
                out += char(0xE0 | (c >> 12));
                out += char(0x80 | ((c >> 6) & 0x3F));
                out += char(0x80 | (c & 0x3F));
            }
        }
    }

    std::string lowerLabel(std::string_view label) {
        std::string out(label);
        for (auto& c: out) {
            if (c >= 'A' && c <= 'Z') {
                c = char(c - 'A' + 'a');
            }
        }
        return out;
    }

    bool StringTable::read(std::string_view bytes) {
        this->strings.clear();
        Reader reader(bytes);
        std::uint32_t id = 0, version = 0, labels = 0, count = 0, skip = 0, language = 0;
        if (!reader.u32(id) || id != csfId || !reader.u32(version) || !reader.u32(labels) || !reader.u32(count) ||
            !reader.u32(skip) || !reader.u32(language)) {
            return false;
        }
        std::string_view ignored;
        if (!reader.take(skip, ignored)) {
            return false;
        }
        this->strings.reserve(labels);
        std::string text;
        for (std::uint32_t i = 0; i < labels; ++i) {
            std::uint32_t strings = 0, length = 0;
            std::string_view label;
            if (!reader.u32(id) || id != labelId || !reader.u32(strings) || !reader.u32(length) ||
                !reader.take(length, label)) {
                break;
            }
            for (std::uint32_t n = 0; n < strings; ++n) {
                std::string_view chars, wave;
                if (!reader.u32(id) || (id != stringId && id != waveStringId) || !reader.u32(length) ||
                    !reader.take(std::size_t(length) * 2, chars)) {
                    return !this->strings.empty();
                }
                if (id == waveStringId && (!reader.u32(length) || !reader.take(length, wave))) {
                    return !this->strings.empty();
                }
                if (n != 0) {
                    continue;  // the game uses the first string
                }
                text.clear();
                for (std::size_t c = 0; c + 1 < chars.size(); c += 2) {
                    const auto unit = std::uint16_t(
                        ~(std::uint16_t(std::uint8_t(chars[c])) | std::uint16_t(std::uint8_t(chars[c + 1])) << 8));
                    appendUtf8(text, unit);
                }
                this->strings.emplace(lowerLabel(label), text);
            }
        }
        return true;
    }

    const std::string* StringTable::find(std::string_view label) const {
        const auto found = this->strings.find(lowerLabel(label));
        return found == this->strings.end() ? nullptr : &found->second;
    }
}
