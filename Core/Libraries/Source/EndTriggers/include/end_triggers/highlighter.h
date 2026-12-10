#pragma once

// The colors of the text form for the editor's text view (the macOS, Windows and Linux clients
// through the editor core's end_editor_trigger_tokens). One tokenizer for every client: the
// parser's own Lexer, read line by line and never stopping at an error, so a half-typed text is
// colored too, its unreadable pieces as errors. Names are told apart with the function table
// (an event, a condition, an action, a function, a predefined variable) and the keywords. The
// grammar is line based (a text or a comment ends with its line) and a name's kind looks only at its
// own line, so a line's colors depend only on that line: a client may color again only the lines an
// edit touched.

#include "function_table.h"
#include "highlight_token.h"

#include <cstddef>
#include <string_view>
#include <vector>

namespace etg {

    struct Lexeme;

    class Highlighter {
      public:
        explicit Highlighter(const FunctionTable& functionTable = builtInFunctionTable());

        // The tokens of any text (a whole map's set, one trigger, a half-typed line), in order and
        // not overlapping. Never throws for bad text; it is thread safe (it keeps no state).
        std::vector<HighlightToken> highlight(std::string_view text) const;

      private:
        const FunctionTable& functionTable;

        // The tokens of one line (lineEnd before its line break), an unreadable piece as one token
        // and the reading going on after it.
        void readLine(std::string_view text,
                      std::size_t lineStart,
                      std::size_t lineEnd,
                      std::size_t line,
                      std::vector<Lexeme>& lexemes) const;

        // Where an unreadable piece starting at start ends: a text at its closing quote, a comment
        // at the line's end, anything else after its one character.
        std::size_t unreadableEnd(std::string_view line, std::size_t start) const;

        HighlightKind kindOf(std::string_view text, const std::vector<Lexeme>& lexemes, std::size_t index) const;

        HighlightKind nameKind(std::string_view name, bool beforeParenthesis, bool afterVariableKeyword) const;

        // Fills the UTF-16 and character positions of the tokens (in order) from their bytes.
        void placeInUnits(std::string_view text, std::vector<HighlightToken>& highlightTokens) const;
    };
}
