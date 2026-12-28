#include "lexer.h"

#include "characters.h"
#include "parse_failure.h"

namespace etg {

    Lexer::Lexer(std::string_view text) : text(text) {}

    void Lexer::read(Token& token) {
        while (this->peek(0) == ' ' || this->peek(0) == '\t') {
            this->advance(1);
        }
        token.line = this->line;
        token.column = this->column;
        token.magnitude = 0;
        token.value.clear();
        const std::size_t start = this->position;
        if (this->position >= this->text.size()) {
            token.tokenKind = TokenKind::end;
        } else {
            this->scan(token);
        }
        token.source = this->text.substr(start, this->position - start);
        token.next = this->peek(0);
        if (token.tokenKind == TokenKind::newline) {
            ++this->line;
            this->column = 1;
        }
    }

    char Lexer::peek(std::size_t offset) const {
        const std::size_t index = this->position + offset;
        if (index < this->text.size()) {
            return this->text.at(index);
        }
        return '\0';
    }

    void Lexer::advance(std::size_t count) {
        this->position += count;
        this->column += static_cast<std::uint32_t>(count);
    }

    bool Lexer::atLineEnd() const {
        return this->position >= this->text.size() || this->peek(0) == '\n' ||
               (this->peek(0) == '\r' && this->peek(1) == '\n');
    }

    void Lexer::scan(Token& token) {
        const char character = this->peek(0);
        const auto single = [this, &token](TokenKind tokenKind) {
            token.tokenKind = tokenKind;
            this->advance(1);
        };
        const auto pair = [this, &token, &single](char second, TokenKind both, TokenKind one) {
            if (this->peek(1) == second) {
                token.tokenKind = both;
                this->advance(2);
            } else {
                single(one);
            }
        };
        switch (character) {
            case '\n':
                token.tokenKind = TokenKind::newline;
                this->position += 1;
                return;
            case '\r':
                if (this->peek(1) == '\n') {
                    token.tokenKind = TokenKind::newline;
                    this->position += 2;
                    return;
                }
                break;
            case '/':
                if (this->peek(1) == '/') {
                    this->scanComment(token);
                    return;
                }
                return single(TokenKind::slash);
            case '"':
                this->scanText(token);
                return;
            case '(':
                return single(TokenKind::leftParenthesis);
            case ')':
                return single(TokenKind::rightParenthesis);
            case '[':
                return single(TokenKind::leftBracket);
            case ']':
                return single(TokenKind::rightBracket);
            case '{':
                return single(TokenKind::leftBrace);
            case '}':
                return single(TokenKind::rightBrace);
            case ',':
                return single(TokenKind::comma);
            case ';':
                return single(TokenKind::semicolon);
            case '+':
                return single(TokenKind::plus);
            case '-':
                return single(TokenKind::minus);
            case '*':
                return single(TokenKind::star);
            case '%':
                return single(TokenKind::percent);
            case '=':
                return pair('=', TokenKind::equal, TokenKind::assign);
            case '<':
                return pair('=', TokenKind::lessOrEqual, TokenKind::less);
            case '>':
                return pair('=', TokenKind::greaterOrEqual, TokenKind::greater);
            case '!':
                if (this->peek(1) == '=') {
                    token.tokenKind = TokenKind::notEqual;
                    this->advance(2);
                    return;
                }
                break;
            case '&':
                if (this->peek(1) == '+') {
                    token.tokenKind = TokenKind::wrappingPlus;
                    this->advance(2);
                    return;
                }
                if (this->peek(1) == '-') {
                    token.tokenKind = TokenKind::wrappingMinus;
                    this->advance(2);
                    return;
                }
                if (this->peek(1) == '*') {
                    token.tokenKind = TokenKind::wrappingStar;
                    this->advance(2);
                    return;
                }
                break;
            default:
                break;
        }
        if (isDigit(character)) {
            this->scanNumber(token);
            return;
        }
        if (isNameStart(character)) {
            this->scanName(token);
            return;
        }
        failParse(ErrorKind::unexpectedCharacter,
                  this->line,
                  this->column,
                  "unexpected character " + this->describeCharacter(static_cast<unsigned char>(character)));
    }

    // Digits: an integer; digits, '.', digits: a decimal number, whose digits the parser reads (FixedDecimal).
    void Lexer::scanNumber(Token& token) {
        token.tokenKind = TokenKind::integer;
        constexpr std::uint64_t cap = std::uint64_t(1) << 32;
        while (isDigit(this->peek(0))) {
            token.magnitude = token.magnitude * 10 + static_cast<std::uint64_t>(this->peek(0) - '0');
            if (token.magnitude > cap) {
                token.magnitude = cap;
            }
            this->advance(1);
        }
        if (this->peek(0) != '.' || !isDigit(this->peek(1))) {
            return;
        }
        token.tokenKind = TokenKind::decimal;
        this->advance(1);
        while (isDigit(this->peek(0))) {
            this->advance(1);
        }
    }

    // A name, or a dotted function id: object.did_die, oil.set_income.
    void Lexer::scanName(Token& token) {
        token.tokenKind = TokenKind::name;
        this->advance(1);
        for (;;) {
            while (isNameCharacter(this->peek(0))) {
                this->advance(1);
            }
            if (this->peek(0) != '.' || !isNameStart(this->peek(1))) {
                return;
            }
            this->advance(1);
        }
    }

    std::string Lexer::describeCharacter(unsigned char character) const {
        if (character >= 0x21 && character < 0x7F) {
            return std::string("'") + static_cast<char>(character) + "'";
        }
        static constexpr std::string_view hexadecimalDigits = "0123456789ABCDEF";
        return std::string("0x") + hexadecimalDigits.at(character >> 4) + hexadecimalDigits.at(character & 0xF);
    }

    void Lexer::takeUtf8(std::string& out) {
        const std::size_t length = utf8SequenceLength(this->text, this->position);
        if (length == 0) {
            failParse(ErrorKind::invalidUtf8, this->line, this->column, "the text is not valid UTF-8");
        }
        out.append(this->text.substr(this->position, length));
        this->advance(length);
    }

    // "//", one optional space, then the rest of the line.
    void Lexer::scanComment(Token& token) {
        token.tokenKind = TokenKind::comment;
        this->advance(2);
        if (this->peek(0) == ' ') {
            this->advance(1);
        }
        while (!this->atLineEnd()) {
            if (this->peek(0) == '\r') {
                failParse(ErrorKind::unexpectedCharacter, this->line, this->column, "unexpected character 0x0D");
            }
            this->takeUtf8(token.value);
        }
    }

    void Lexer::scanText(Token& token) {
        token.tokenKind = TokenKind::text;
        const std::uint32_t startColumn = this->column;
        this->advance(1);
        for (;;) {
            if (this->atLineEnd() || this->peek(0) == '\r') {
                failParse(ErrorKind::unterminatedText, this->line, startColumn, "the text has no closing '\"'");
            }
            const char character = this->peek(0);
            if (character == '"') {
                this->advance(1);
                return;
            }
            if (character == '\\') {
                const char escaped = this->peek(1);
                if (escaped != '"' && escaped != '\\') {
                    failParse(ErrorKind::invalidEscape,
                              this->line,
                              this->column,
                              "only \\\" and \\\\ are escapes in a text");
                }
                token.value += escaped;
                this->advance(2);
                continue;
            }
            this->takeUtf8(token.value);
        }
    }
}
