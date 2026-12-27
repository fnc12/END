#include "end_triggers/highlighter.h"

#include "end_triggers/keywords.h"
#include "end_triggers/value_type.h"

#include "characters.h"
#include "lexeme.h"
#include "lexer.h"
#include "parse_failure.h"

namespace etg {

    Highlighter::Highlighter(const FunctionTable& functionTable) : functionTable(functionTable) {}

    std::vector<HighlightToken> Highlighter::highlight(std::string_view text) const {
        std::vector<Lexeme> lexemes;
        std::size_t lineStart = 0;
        std::size_t line = 0;
        while (lineStart <= text.size()) {
            std::size_t lineBreak = text.find('\n', lineStart);
            if (lineBreak == std::string_view::npos) {
                lineBreak = text.size();
            }
            std::size_t lineEnd = lineBreak;
            if (lineEnd > lineStart && text.at(lineEnd - 1) == '\r') {
                --lineEnd;
            }
            this->readLine(text, lineStart, lineEnd, line, lexemes);
            lineStart = lineBreak + 1;
            ++line;
        }
        std::vector<HighlightToken> highlightTokens;
        highlightTokens.reserve(lexemes.size());
        for (std::size_t index = 0; index < lexemes.size(); ++index) {
            const Lexeme& lexeme = lexemes.at(index);
            HighlightToken highlightToken;
            highlightToken.highlightKind = this->kindOf(text, lexemes, index);
            highlightToken.byteStart = static_cast<std::uint32_t>(lexeme.start);
            highlightToken.byteLength = static_cast<std::uint32_t>(lexeme.length);
            highlightTokens.push_back(highlightToken);
        }
        this->placeInUnits(text, highlightTokens);
        return highlightTokens;
    }

    void Highlighter::readLine(std::string_view text,
                               std::size_t lineStart,
                               std::size_t lineEnd,
                               std::size_t line,
                               std::vector<Lexeme>& lexemes) const {
        const std::string_view lineText = text.substr(lineStart, lineEnd - lineStart);
        std::size_t cursor = 0;  // into the line: where the last token (or unreadable piece) ended
        Token token;
        while (cursor < lineText.size()) {
            Lexer lexer(lineText.substr(cursor));
            try {
                for (;;) {
                    lexer.read(token);
                    if (token.tokenKind == TokenKind::end) {
                        return;
                    }
                    const std::size_t start = static_cast<std::size_t>(token.source.data() - lineText.data());
                    lexemes.push_back(Lexeme{token.tokenKind, false, lineStart + start, token.source.size(), line});
                    cursor = start + token.source.size();
                }
            } catch (const ParseFailure&) {
                std::size_t start = cursor;
                while (start < lineText.size() && (lineText.at(start) == ' ' || lineText.at(start) == '\t')) {
                    ++start;
                }
                const std::size_t end = this->unreadableEnd(lineText, start);
                lexemes.push_back(Lexeme{TokenKind::end, true, lineStart + start, end - start, line});
                cursor = end;
            }
        }
    }

    std::size_t Highlighter::unreadableEnd(std::string_view line, std::size_t start) const {
        if (start >= line.size()) {
            return line.size();
        }
        const char first = line.at(start);
        if (first == '/') {
            return line.size();
        }
        if (first == '"') {
            for (std::size_t position = start + 1; position < line.size(); ++position) {
                if (line.at(position) == '\\') {
                    ++position;
                } else if (line.at(position) == '"') {
                    return position + 1;
                }
            }
            return line.size();
        }
        const std::size_t length = utf8SequenceLength(line, start);
        return start + (length == 0 ? 1 : length);
    }

    HighlightKind
    Highlighter::kindOf(std::string_view text, const std::vector<Lexeme>& lexemes, std::size_t index) const {
        const Lexeme& lexeme = lexemes.at(index);
        if (lexeme.unreadable) {
            return HighlightKind::error;
        }
        switch (lexeme.tokenKind) {
            case TokenKind::name: {
                const bool beforeParenthesis =
                    index + 1 < lexemes.size() && lexemes.at(index + 1).line == lexeme.line &&
                    !lexemes.at(index + 1).unreadable && lexemes.at(index + 1).tokenKind == TokenKind::leftParenthesis;
                bool afterVariableKeyword = false;
                if (index > 0) {
                    const Lexeme& previous = lexemes.at(index - 1);
                    afterVariableKeyword = previous.line == lexeme.line && !previous.unreadable &&
                                           previous.tokenKind == TokenKind::name &&
                                           text.substr(previous.start, previous.length) == "variable";
                }
                return this->nameKind(text.substr(lexeme.start, lexeme.length),
                                      beforeParenthesis,
                                      afterVariableKeyword);
            }
            case TokenKind::integer:
            case TokenKind::decimal:
                return HighlightKind::number;
            case TokenKind::text:
                return HighlightKind::text;
            case TokenKind::comment:
                return HighlightKind::comment;
            case TokenKind::leftParenthesis:
            case TokenKind::rightParenthesis:
            case TokenKind::leftBracket:
            case TokenKind::rightBracket:
            case TokenKind::leftBrace:
            case TokenKind::rightBrace:
            case TokenKind::comma:
            case TokenKind::semicolon:
                return HighlightKind::punctuation;
            case TokenKind::assign:
            case TokenKind::plus:
            case TokenKind::minus:
            case TokenKind::star:
            case TokenKind::slash:
            case TokenKind::percent:
            case TokenKind::wrappingPlus:
            case TokenKind::wrappingMinus:
            case TokenKind::wrappingStar:
            case TokenKind::equal:
            case TokenKind::notEqual:
            case TokenKind::less:
            case TokenKind::lessOrEqual:
            case TokenKind::greater:
            case TokenKind::greaterOrEqual:
                return HighlightKind::operatorSymbol;
            case TokenKind::end:
            case TokenKind::newline:
                break;
        }
        return HighlightKind::error;
    }

    HighlightKind
    Highlighter::nameKind(std::string_view name, bool beforeParenthesis, bool afterVariableKeyword) const {
        const bool keyword = isKeyword(name);
        // A keyword is a call only when the table has a function of that name: trigger("T"), not (x).
        if (keyword && !beforeParenthesis) {
            return HighlightKind::keyword;
        }
        // Before the function table: area, player, object_type, ... are types and calls both.
        if (afterVariableKeyword && !beforeParenthesis && valueTypeFromName(name)) {
            return HighlightKind::typeName;
        }
        if (const auto functionId = this->functionTable.findFunction(name)) {
            const FunctionEntry& functionEntry = this->functionTable.at(*functionId);
            switch (functionEntry.functionKind) {
                case FunctionKind::event:
                    return HighlightKind::event;
                case FunctionKind::action:
                    return HighlightKind::action;
                case FunctionKind::call:
                    break;
            }
            return functionEntry.returnValueType == ValueType::boolean ? HighlightKind::condition
                                                                       : HighlightKind::function;
        }
        if (keyword) {
            return HighlightKind::keyword;
        }
        if (beforeParenthesis || name.find('.') != std::string_view::npos) {
            return HighlightKind::error;
        }
        if (this->functionTable.findPredefinedVariable(name)) {
            return HighlightKind::predefinedVariable;
        }
        return HighlightKind::variable;
    }

    void Highlighter::placeInUnits(std::string_view text, std::vector<HighlightToken>& highlightTokens) const {
        std::size_t position = 0;
        std::uint32_t utf16 = 0;
        std::uint32_t characters = 0;
        // A UTF-8 lead byte starts a character; one of four bytes is two UTF-16 code units.
        const auto advanceTo = [&](std::size_t target) {
            for (; position < target; ++position) {
                const auto byte = static_cast<unsigned char>(text.at(position));
                if ((byte & 0xC0) != 0x80) {
                    ++characters;
                    utf16 += byte >= 0xF0 ? 2 : 1;
                }
            }
        };
        for (HighlightToken& highlightToken: highlightTokens) {
            advanceTo(highlightToken.byteStart);
            highlightToken.utf16Start = utf16;
            highlightToken.characterStart = characters;
            advanceTo(std::size_t(highlightToken.byteStart) + highlightToken.byteLength);
            highlightToken.utf16Length = utf16 - highlightToken.utf16Start;
            highlightToken.characterLength = characters - highlightToken.characterStart;
        }
    }
}
