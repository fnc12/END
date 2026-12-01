#pragma once

#include "token.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace etg {

    // Splits the text form into tokens. Spaces and tabs separate tokens; a line break is a token
    // (the grammar is line based); "//" reads the rest of the line as a comment.
    class Lexer {
      public:
        explicit Lexer(std::string_view text);

        // Reads the next token into token (its value buffer is reused).
        void read(Token& token);

      private:
        std::string_view text;
        std::size_t position = 0;
        std::uint32_t line = 1;
        std::uint32_t column = 1;

        // The character offset characters ahead, '\0' past the end.
        char peek(std::size_t offset) const;

        void advance(std::size_t count);

        bool atLineEnd() const;

        void scan(Token& token);

        void scanNumber(Token& token);

        void scanName(Token& token);

        // Appends the UTF-8 sequence at the position to out, or fails.
        void takeUtf8(std::string& out);

        void scanComment(Token& token);

        void scanText(Token& token);

        static std::string describeCharacter(unsigned char character);
    };
}
