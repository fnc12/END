#include "json_writer.h"

#include <charconv>
#include <cmath>

namespace end_editor {

    namespace {
        // The length of the valid UTF-8 sequence at the start of `text`, 0 when it is not one.
        std::size_t utf8Length(std::string_view text) {
            const auto byte = [&](std::size_t i) {
                return static_cast<unsigned char>(text[i]);
            };
            const auto continuation = [&](std::size_t i) {
                return i < text.size() && (byte(i) & 0xC0) == 0x80;
            };
            const unsigned char first = byte(0);
            if (first < 0x80) {
                return 1;
            }
            if (first >= 0xC2 && first <= 0xDF) {
                return continuation(1) ? 2 : 0;
            }
            if (first >= 0xE0 && first <= 0xEF) {
                if (!continuation(1) || !continuation(2)) {
                    return 0;
                }
                // No overlong forms, no surrogates.
                if ((first == 0xE0 && byte(1) < 0xA0) || (first == 0xED && byte(1) >= 0xA0)) {
                    return 0;
                }
                return 3;
            }
            if (first >= 0xF0 && first <= 0xF4) {
                if (!continuation(1) || !continuation(2) || !continuation(3)) {
                    return 0;
                }
                if ((first == 0xF0 && byte(1) < 0x90) || (first == 0xF4 && byte(1) >= 0x90)) {
                    return 0;
                }
                return 4;
            }
            return 0;
        }
    }

    void JsonWriter::separate() {
        if (this->comma) {
            this->out += ',';
        }
    }

    JsonWriter& JsonWriter::beginObject() {
        this->separate();
        this->out += '{';
        this->comma = false;
        return *this;
    }

    JsonWriter& JsonWriter::endObject() {
        this->out += '}';
        this->comma = true;
        return *this;
    }

    JsonWriter& JsonWriter::beginArray() {
        this->separate();
        this->out += '[';
        this->comma = false;
        return *this;
    }

    JsonWriter& JsonWriter::endArray() {
        this->out += ']';
        this->comma = true;
        return *this;
    }

    JsonWriter& JsonWriter::key(std::string_view name) {
        this->value(name);
        this->out += ':';
        this->comma = false;
        return *this;
    }

    JsonWriter& JsonWriter::value(std::string_view text) {
        static constexpr char hex[] = "0123456789abcdef";
        this->separate();
        this->out += '"';
        std::size_t i = 0;
        while (i < text.size()) {
            const char c = text[i];
            const auto u = static_cast<unsigned char>(c);
            if (u >= 0x80) {
                const auto length = utf8Length(text.substr(i));
                if (length == 0) {
                    this->out += "\\ufffd";
                    ++i;
                } else {
                    this->out.append(text.data() + i, length);
                    i += length;
                }
                continue;
            }
            if (c == '"' || c == '\\') {
                this->out += '\\';
                this->out += c;
            } else if (c == '\n') {
                this->out += "\\n";
            } else if (c == '\t') {
                this->out += "\\t";
            } else if (c == '\r') {
                this->out += "\\r";
            } else if (u < 0x20) {
                this->out += "\\u00";
                this->out += hex[u >> 4];
                this->out += hex[u & 15];
            } else {
                this->out += c;
            }
            ++i;
        }
        this->out += '"';
        this->comma = true;
        return *this;
    }

    JsonWriter& JsonWriter::value(bool flag) {
        this->separate();
        this->out += flag ? "true" : "false";
        this->comma = true;
        return *this;
    }

    JsonWriter& JsonWriter::value(std::int64_t number) {
        this->separate();
        char text[24];
        const auto result = std::to_chars(text, text + sizeof(text), number);
        this->out.append(text, result.ptr);
        this->comma = true;
        return *this;
    }

    JsonWriter& JsonWriter::value(double number) {
        if (!std::isfinite(number)) {
            return this->null();
        }
        this->separate();
        char text[32];
        const auto result = std::to_chars(text, text + sizeof(text), number);  // the shortest exact form
        this->out.append(text, result.ptr);
        this->comma = true;
        return *this;
    }

    JsonWriter& JsonWriter::null() {
        this->separate();
        this->out += "null";
        this->comma = true;
        return *this;
    }
}
