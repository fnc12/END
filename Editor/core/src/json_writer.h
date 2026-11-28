#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace end_editor {

    // Writes JSON text into a string as it goes (the agent server's answers): no tree is built.
    // Strings are written as UTF-8; a byte that is not part of valid UTF-8 becomes U+FFFD, so the
    // text is always valid JSON. A number that is not finite is written as null.
    class JsonWriter {
      public:
        explicit JsonWriter(std::string& out) : out(out) {}

        JsonWriter& beginObject();
        JsonWriter& endObject();
        JsonWriter& beginArray();
        JsonWriter& endArray();
        JsonWriter& key(std::string_view name);
        JsonWriter& value(std::string_view text);
        JsonWriter& value(const char* text) {
            return this->value(std::string_view(text));
        }
        JsonWriter& value(bool flag);
        JsonWriter& value(std::int64_t number);
        JsonWriter& value(int number) {
            return this->value(std::int64_t(number));
        }
        JsonWriter& value(double number);
        JsonWriter& null();

        // key(name), then value(v).
        template<class T>
        JsonWriter& field(std::string_view name, const T& v) {
            this->key(name);
            return this->value(v);
        }

      private:
        void separate();

        std::string& out;
        bool comma = false;  // a value was written at this level: the next one needs a comma
    };
}
