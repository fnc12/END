#include "end_model/image_encoder.h"

#include <algorithm>
#include <array>
#include <cstdint>

namespace end_model {

    namespace {
        void appendBigEndian(std::string& out, std::uint32_t value) {
            out.push_back(char((value >> 24) & 0xFF));
            out.push_back(char((value >> 16) & 0xFF));
            out.push_back(char((value >> 8) & 0xFF));
            out.push_back(char(value & 0xFF));
        }

        class Crc32 {
          public:
            Crc32() {
                for (std::uint32_t n = 0; n < 256; ++n) {
                    std::uint32_t c = n;
                    for (int k = 0; k < 8; ++k) {
                        c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
                    }
                    this->table.at(n) = c;
                }
            }

            std::uint32_t of(const std::string& bytes) const {
                std::uint32_t c = 0xFFFFFFFFu;
                for (const char byte: bytes) {
                    c = this->table.at((c ^ std::uint8_t(byte)) & 0xFF) ^ (c >> 8);
                }
                return c ^ 0xFFFFFFFFu;
            }

          private:
            std::array<std::uint32_t, 256> table{};
        };

        void appendChunk(std::string& out, const char* type, const std::string& data, const Crc32& crc32) {
            appendBigEndian(out, std::uint32_t(data.size()));
            const std::string typed = std::string(type, 4) + data;
            out += typed;
            appendBigEndian(out, crc32.of(typed));
        }
    }

    std::string ImageEncoder::tga(const Image& image) const {
        std::string out(18, '\0');
        out.at(2) = 2;  // uncompressed true colour
        out.at(12) = char(image.width & 0xFF);
        out.at(13) = char((image.width >> 8) & 0xFF);
        out.at(14) = char(image.height & 0xFF);
        out.at(15) = char((image.height >> 8) & 0xFF);
        out.at(16) = 32;
        out.at(17) = char(0x20 | 8);  // rows from the top, 8 bits of alpha
        out.reserve(out.size() + image.rgba.size());
        for (std::size_t index = 0; index + 3 < image.rgba.size(); index += 4) {
            out.push_back(char(image.rgba.at(index + 2)));
            out.push_back(char(image.rgba.at(index + 1)));
            out.push_back(char(image.rgba.at(index)));
            out.push_back(char(image.rgba.at(index + 3)));
        }
        return out;
    }

    std::string ImageEncoder::png(const Image& image) const {
        const Crc32 crc32;
        std::string out("\x89PNG\r\n\x1a\n", 8);

        std::string header;
        appendBigEndian(header, image.width);
        appendBigEndian(header, image.height);
        header += std::string("\x08\x06\x00\x00\x00", 5);  // 8 bits, RGBA, deflate, no filter, no interlace
        appendChunk(out, "IHDR", header, crc32);

        // The rows, each after its filter byte (0: none), in stored deflate blocks.
        std::string raw;
        const std::size_t rowSize = std::size_t(image.width) * 4;
        raw.reserve((rowSize + 1) * image.height);
        for (std::uint32_t y = 0; y < image.height; ++y) {
            raw.push_back('\0');
            raw.append(reinterpret_cast<const char*>(image.rgba.data()) + y * rowSize, rowSize);
        }
        std::string compressed("\x78\x01", 2);
        std::size_t position = 0;
        do {
            const std::size_t length = std::min<std::size_t>(65535, raw.size() - position);
            const bool last = position + length == raw.size();
            compressed.push_back(last ? '\x01' : '\x00');
            compressed.push_back(char(length & 0xFF));
            compressed.push_back(char((length >> 8) & 0xFF));
            compressed.push_back(char(~length & 0xFF));
            compressed.push_back(char((~length >> 8) & 0xFF));
            compressed.append(raw, position, length);
            position += length;
        } while (position < raw.size());
        std::uint32_t a = 1;
        std::uint32_t b = 0;
        for (const char byte: raw) {
            a = (a + std::uint8_t(byte)) % 65521;
            b = (b + a) % 65521;
        }
        appendBigEndian(compressed, (b << 16) | a);
        appendChunk(out, "IDAT", compressed, crc32);
        appendChunk(out, "IEND", "", crc32);
        return out;
    }
}
