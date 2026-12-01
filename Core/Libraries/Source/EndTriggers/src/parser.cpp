// The text form's parser: a lexer over the text and a recursive descent parser with one token of
// lookahead. The grammar is line based: every category, variable, event, condition and action is
// one line, so an expression never continues on the next line. The first error ends the parse
// (thrown inside, returned as a value at the boundary).

#include "end_triggers/text_form.h"

#include <array>
#include <cstdint>
#include <limits>
#include <utility>

namespace etg {

    namespace {
        // Nesting of parentheses, unary operators and if blocks: the input comes from other players.
        constexpr int maxDepth = 200;

        constexpr std::array<std::string_view, 22> keywords{
            "etg",        "category", "variable", "initial", "trigger", "disabled", "initially_off", "events",
            "conditions", "actions",  "set",      "if",      "else",    "true",     "false",         "and",
            "or",         "not",      "for",      "each",    "wait",    "while"};

        enum class Tok : std::uint8_t {
            end,
            newline,
            name,
            integer,
            text,
            comment,
            lparen,
            rparen,
            lbracket,
            rbracket,
            lbrace,
            rbrace,
            comma,
            assign,
            plus,
            minus,
            star,
            slash,
            percent,
            wrappingPlus,
            wrappingMinus,
            wrappingStar,
            eq,
            ne,
            lt,
            le,
            gt,
            ge,
        };

        struct Token {
            Tok kind = Tok::end;
            std::string_view source;  // as written
            std::uint32_t line = 1;
            std::uint32_t column = 1;
            std::uint64_t magnitude = 0;  // integer: its value, saturated above 2^31
            std::string value;  // text and comment: decoded
            char next = '\0';  // the character right after the token
        };

        struct Failure {
            Error error;
        };

        [[noreturn]] void fail(ErrorKind kind, std::uint32_t line, std::uint32_t column, std::string message) {
            throw Failure{Error{kind, SourceSpan{line, column, 1}, std::move(message), std::nullopt}};
        }

        bool isNameStart(char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
        }
        bool isNameChar(char c) {
            return isNameStart(c) || (c >= '0' && c <= '9');
        }
        bool isDigit(char c) {
            return c >= '0' && c <= '9';
        }

        // The length of the UTF-8 sequence at text[i], 0 when it is not valid UTF-8 (overlong
        // forms, surrogates and values above U+10FFFF included).
        std::size_t utf8Length(std::string_view text, std::size_t i) {
            const auto byte = [&](std::size_t k) {
                return static_cast<unsigned char>(text[k]);
            };
            const unsigned char c = byte(i);
            if (c < 0x80) {
                return 1;
            }
            std::size_t length = 0;
            std::uint32_t code = 0;
            if (c >= 0xC2 && c <= 0xDF) {
                length = 2;
                code = c & 0x1F;
            } else if (c >= 0xE0 && c <= 0xEF) {
                length = 3;
                code = c & 0x0F;
            } else if (c >= 0xF0 && c <= 0xF4) {
                length = 4;
                code = c & 0x07;
            } else {
                return 0;
            }
            if (i + length > text.size()) {
                return 0;
            }
            for (std::size_t k = 1; k < length; ++k) {
                if ((byte(i + k) & 0xC0) != 0x80) {
                    return 0;
                }
                code = (code << 6) | (byte(i + k) & 0x3F);
            }
            if ((length == 3 && (code < 0x800 || (code >= 0xD800 && code <= 0xDFFF))) ||
                (length == 4 && (code < 0x10000 || code > 0x10FFFF))) {
                return 0;
            }
            return length;
        }

        class Lexer {
          public:
            explicit Lexer(std::string_view text) : text(text) {}

            // Reads the next token into token (its value buffer is reused).
            void read(Token& token) {
                while (this->position < this->text.size() &&
                       (this->text[this->position] == ' ' || this->text[this->position] == '\t')) {
                    this->advance(1);
                }
                token.line = this->line;
                token.column = this->column;
                token.magnitude = 0;
                token.value.clear();
                const std::size_t start = this->position;
                if (this->position >= this->text.size()) {
                    token.kind = Tok::end;
                } else {
                    this->scan(token);
                }
                token.source = this->text.substr(start, this->position - start);
                token.next = this->position < this->text.size() ? this->text[this->position] : '\0';
                if (token.kind == Tok::newline) {
                    ++this->line;
                    this->column = 1;
                }
            }

          private:
            std::string_view text;
            std::size_t position = 0;
            std::uint32_t line = 1;
            std::uint32_t column = 1;

            char at(std::size_t offset) const {
                const std::size_t i = this->position + offset;
                return i < this->text.size() ? this->text[i] : '\0';
            }
            void advance(std::size_t count) {
                this->position += count;
                this->column += static_cast<std::uint32_t>(count);
            }
            bool atLineEnd() const {
                return this->position >= this->text.size() || this->at(0) == '\n' ||
                       (this->at(0) == '\r' && this->at(1) == '\n');
            }

            void scan(Token& token) {
                const char c = this->at(0);
                const auto single = [&](Tok kind) {
                    token.kind = kind;
                    this->advance(1);
                };
                const auto pair = [&](char second, Tok both, Tok one) {
                    if (this->at(1) == second) {
                        token.kind = both;
                        this->advance(2);
                    } else {
                        single(one);
                    }
                };
                switch (c) {
                    case '\n':
                        token.kind = Tok::newline;
                        this->position += 1;
                        return;
                    case '\r':
                        if (this->at(1) == '\n') {
                            token.kind = Tok::newline;
                            this->position += 2;
                            return;
                        }
                        break;
                    case '#':
                        this->comment(token);
                        return;
                    case '"':
                        this->quoted(token);
                        return;
                    case '(':
                        return single(Tok::lparen);
                    case ')':
                        return single(Tok::rparen);
                    case '[':
                        return single(Tok::lbracket);
                    case ']':
                        return single(Tok::rbracket);
                    case '{':
                        return single(Tok::lbrace);
                    case '}':
                        return single(Tok::rbrace);
                    case ',':
                        return single(Tok::comma);
                    case '+':
                        return single(Tok::plus);
                    case '-':
                        return single(Tok::minus);
                    case '*':
                        return single(Tok::star);
                    case '/':
                        return single(Tok::slash);
                    case '%':
                        return single(Tok::percent);
                    case '=':
                        return pair('=', Tok::eq, Tok::assign);
                    case '<':
                        return pair('=', Tok::le, Tok::lt);
                    case '>':
                        return pair('=', Tok::ge, Tok::gt);
                    case '!':
                        if (this->at(1) == '=') {
                            token.kind = Tok::ne;
                            this->advance(2);
                            return;
                        }
                        break;
                    case '&': {
                        const char second = this->at(1);
                        if (second == '+' || second == '-' || second == '*') {
                            token.kind = second == '+'   ? Tok::wrappingPlus
                                         : second == '-' ? Tok::wrappingMinus
                                                         : Tok::wrappingStar;
                            this->advance(2);
                            return;
                        }
                        break;
                    }
                    default:
                        break;
                }
                if (isDigit(c)) {
                    token.kind = Tok::integer;
                    constexpr std::uint64_t cap = std::uint64_t(1) << 32;
                    while (isDigit(this->at(0))) {
                        token.magnitude = token.magnitude * 10 + static_cast<std::uint64_t>(this->at(0) - '0');
                        if (token.magnitude > cap) {
                            token.magnitude = cap;
                        }
                        this->advance(1);
                    }
                    return;
                }
                if (isNameStart(c)) {
                    token.kind = Tok::name;
                    this->advance(1);
                    for (;;) {
                        while (isNameChar(this->at(0))) {
                            this->advance(1);
                        }
                        if (this->at(0) == '.' && isNameStart(this->at(1))) {
                            this->advance(1);
                            continue;
                        }
                        break;
                    }
                    return;
                }
                fail(ErrorKind::unexpectedCharacter,
                     this->line,
                     this->column,
                     "unexpected character " + describeCharacter(static_cast<unsigned char>(c)));
            }

            static std::string describeCharacter(unsigned char c) {
                if (c >= 0x21 && c < 0x7F) {
                    return std::string("'") + static_cast<char>(c) + "'";
                }
                static constexpr char hex[] = "0123456789ABCDEF";
                return std::string("0x") + hex[c >> 4] + hex[c & 0xF];
            }

            // Appends the UTF-8 sequence at the position to out, or fails.
            void takeUtf8(std::string& out) {
                const std::size_t length = utf8Length(this->text, this->position);
                if (length == 0) {
                    fail(ErrorKind::invalidUtf8, this->line, this->column, "the text is not valid UTF-8");
                }
                out.append(this->text.substr(this->position, length));
                this->advance(length);
            }

            void comment(Token& token) {
                token.kind = Tok::comment;
                this->advance(1);
                if (this->at(0) == ' ') {
                    this->advance(1);
                }
                while (!this->atLineEnd()) {
                    if (this->at(0) == '\r') {
                        fail(ErrorKind::unexpectedCharacter, this->line, this->column, "unexpected character 0x0D");
                    }
                    this->takeUtf8(token.value);
                }
            }

            void quoted(Token& token) {
                token.kind = Tok::text;
                const std::uint32_t startColumn = this->column;
                this->advance(1);
                for (;;) {
                    if (this->atLineEnd() || this->at(0) == '\r') {
                        fail(ErrorKind::unterminatedText, this->line, startColumn, "the text has no closing '\"'");
                    }
                    const char c = this->at(0);
                    if (c == '"') {
                        this->advance(1);
                        return;
                    }
                    if (c == '\\') {
                        const char escaped = this->at(1);
                        if (escaped != '"' && escaped != '\\') {
                            fail(ErrorKind::invalidEscape,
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
        };

        const char* describe(Tok kind) {
            switch (kind) {
                case Tok::end:
                    return "the end of the text";
                case Tok::newline:
                    return "the end of the line";
                case Tok::integer:
                    return "an integer";
                case Tok::text:
                    return "a text";
                case Tok::comment:
                    return "a comment";
                default:
                    return nullptr;
            }
        }

        bool isComparison(Tok kind) {
            return kind >= Tok::eq && kind <= Tok::ge;
        }
        BinaryOp binaryOp(Tok kind) {
            switch (kind) {
                case Tok::plus:
                    return BinaryOp::add;
                case Tok::minus:
                    return BinaryOp::sub;
                case Tok::star:
                    return BinaryOp::mul;
                case Tok::wrappingPlus:
                    return BinaryOp::wrappingAdd;
                case Tok::wrappingMinus:
                    return BinaryOp::wrappingSub;
                case Tok::wrappingStar:
                    return BinaryOp::wrappingMul;
                case Tok::slash:
                    return BinaryOp::div;
                case Tok::percent:
                    return BinaryOp::mod;
                case Tok::eq:
                    return BinaryOp::eq;
                case Tok::ne:
                    return BinaryOp::ne;
                case Tok::lt:
                    return BinaryOp::lt;
                case Tok::le:
                    return BinaryOp::le;
                case Tok::gt:
                    return BinaryOp::gt;
                default:
                    return BinaryOp::ge;
            }
        }

        class Parser {
          public:
            Parser(std::string_view text, const FunctionTable& table) : lexer(text), table(table) {
                this->lexer.read(this->current);
            }

            TriggerMap file() {
                TriggerMap map;
                this->skipBlankLines();
                this->keyword("etg");
                const Token& version = this->peek();
                if (version.kind != Tok::integer) {
                    this->unexpected("the format version");
                }
                if (version.magnitude != formatVersion) {
                    fail(ErrorKind::unsupportedVersion,
                         version.line,
                         version.column,
                         "format version " + std::string(version.source) + " is not supported (this build reads " +
                             std::to_string(formatVersion) + ")");
                }
                map.formatVersion = formatVersion;
                this->take();
                this->endOfLine();
                for (;;) {
                    this->skipBlankLines();
                    const Token& token = this->peek();
                    if (token.kind == Tok::end) {
                        return map;
                    }
                    if (this->isWord("category")) {
                        map.categories.push_back(this->category());
                    } else if (this->isWord("variable")) {
                        map.variables.push_back(this->variableDeclaration());
                    } else if (this->isWord("initial")) {
                        map.predefinedInitials.push_back(this->initial());
                    } else if (this->isWord("trigger")) {
                        map.triggers.push_back(this->trigger());
                    } else if (token.kind == Tok::comment) {
                        fail(ErrorKind::unexpectedToken,
                             token.line,
                             token.column,
                             "a comment is allowed only at the start of a trigger or among its actions");
                    } else {
                        this->unexpected("category, variable, initial or trigger");
                    }
                }
            }

            Trigger singleTrigger() {
                this->skipBlankLines();
                if (!this->isWord("trigger")) {
                    this->unexpected("trigger");
                }
                Trigger result = this->trigger();
                this->skipBlankLines();
                if (this->peek().kind != Tok::end) {
                    this->unexpected("the end of the text");
                }
                return result;
            }

            Expression singleExpression() {
                Expression result = this->expression();
                if (this->peek().kind != Tok::end) {
                    this->unexpected("the end of the expression");
                }
                return result;
            }

          private:
            Lexer lexer;
            const FunctionTable& table;
            Token current;
            std::uint32_t lastLine = 1;
            std::uint32_t lastEnd = 1;  // the column after the last token taken
            int depth = 0;

            struct DepthGuard {
                Parser& parser;
                explicit DepthGuard(Parser& parser) : parser(parser) {
                    if (++parser.depth > maxDepth) {
                        const Token& token = parser.peek();
                        fail(ErrorKind::tooDeep,
                             token.line,
                             token.column,
                             "nested deeper than " + std::to_string(maxDepth) + " levels");
                    }
                }
                ~DepthGuard() {
                    --this->parser.depth;
                }
            };

            const Token& peek() const {
                return this->current;
            }
            // Takes the current token and returns it; the next one becomes current.
            Token take() {
                Token taken = std::move(this->current);
                this->lastLine = taken.line;
                this->lastEnd = taken.column + static_cast<std::uint32_t>(taken.source.size());
                this->current = Token{};
                this->lexer.read(this->current);
                return taken;
            }

            bool isWord(std::string_view word) const {
                return this->current.kind == Tok::name && this->current.source == word;
            }

            [[noreturn]] void unexpected(std::string_view expected) const {
                const Token& token = this->peek();
                std::string message = "expected " + std::string(expected) + ", found ";
                if (const char* what = describe(token.kind)) {
                    message += what;
                } else if (token.kind == Tok::name && isKeyword(token.source)) {
                    message += "keyword '" + std::string(token.source) + "'";
                } else {
                    message += "'" + std::string(token.source) + "'";
                }
                fail(ErrorKind::unexpectedToken, token.line, token.column, std::move(message));
            }

            Token expect(Tok kind, std::string_view expected) {
                if (this->peek().kind != kind) {
                    this->unexpected(expected);
                }
                return this->take();
            }
            void keyword(std::string_view word) {
                if (!this->isWord(word)) {
                    this->unexpected(word);
                }
                this->take();
            }
            void endOfLine() {
                const Tok kind = this->peek().kind;
                if (kind == Tok::newline) {
                    this->take();
                } else if (kind != Tok::end) {
                    this->unexpected("the end of the line");
                }
            }
            void skipBlankLines() {
                while (this->peek().kind == Tok::newline) {
                    this->take();
                }
            }
            // The "- " that disables a line: a minus followed by a space or tab at the line's start
            // (a unary minus is written without a space: -x).
            bool enabledLine() {
                const Token& token = this->peek();
                if (token.kind == Tok::minus && (token.next == ' ' || token.next == '\t')) {
                    this->take();
                    return false;
                }
                return true;
            }

            // Where something starts; its span ends at the last token taken (on the same line).
            struct Mark {
                std::uint32_t line = 0;
                std::uint32_t column = 0;
            };
            Mark mark() const {
                return Mark{this->current.line, this->current.column};
            }
            SourceSpan spanFrom(Mark first) const {
                const std::uint32_t length =
                    this->lastLine == first.line && this->lastEnd > first.column ? this->lastEnd - first.column : 1;
                return SourceSpan{first.line, first.column, length};
            }

            Category category() {
                const Mark start = this->mark();
                this->take();
                Category result;
                result.name = this->expect(Tok::text, "the category's name in quotes").value;
                result.span = this->spanFrom(start);
                this->endOfLine();
                return result;
            }

            std::string variableName(std::string_view expected) {
                const Token& token = this->peek();
                if (token.kind != Tok::name || isKeyword(token.source) ||
                    token.source.find('.') != std::string_view::npos) {
                    this->unexpected(expected);
                }
                return std::string(this->take().source);
            }

            Variable variableDeclaration() {
                const Mark start = this->mark();
                this->take();
                Variable result;
                const Token& typeToken = this->peek();
                if (typeToken.kind != Tok::name) {
                    this->unexpected("a type");
                }
                const auto type = typeFromName(typeToken.source);
                if (!type) {
                    fail(ErrorKind::unknownType,
                         typeToken.line,
                         typeToken.column,
                         "unknown type '" + std::string(typeToken.source) + "'");
                }
                result.type = *type;
                this->take();
                result.name = this->variableName("the variable's name");
                if (this->peek().kind == Tok::lbracket) {
                    const Token& bracket = this->peek();
                    fail(ErrorKind::futureSyntax,
                         bracket.line,
                         bracket.column,
                         "arrays are not in format version " + std::to_string(formatVersion));
                }
                this->expect(Tok::assign, "'='");
                result.initial = this->expression();
                result.span = this->spanFrom(start);
                this->endOfLine();
                return result;
            }

            PredefinedInitial initial() {
                const Mark start = this->mark();
                this->take();
                PredefinedInitial result;
                result.variable = this->variableReference(this->variableName("a predefined variable"));
                this->expect(Tok::assign, "'='");
                result.value = this->expression();
                result.span = this->spanFrom(start);
                this->endOfLine();
                return result;
            }

            Trigger trigger() {
                Trigger result;
                result.span = SourceSpan{this->current.line, this->current.column, 7};
                this->take();
                result.name = this->expect(Tok::text, "the trigger's name in quotes").value;
                if (this->isWord("category")) {
                    this->take();
                    result.category = this->expect(Tok::text, "the category's name in quotes").value;
                }
                bool disabled = false, initiallyOff = false;
                while (this->isWord("disabled") || this->isWord("initially_off")) {
                    bool& flag = this->isWord("disabled") ? disabled : initiallyOff;
                    const Token token = this->take();
                    if (flag) {
                        fail(ErrorKind::duplicateFlag,
                             token.line,
                             token.column,
                             "'" + std::string(token.source) + "' is given twice");
                    }
                    flag = true;
                }
                result.enabled = !disabled;
                result.initiallyOn = !initiallyOff;
                this->expect(Tok::lbrace, "'{'");
                this->endOfLine();

                this->skipBlankLines();
                bool firstComment = true;
                while (this->peek().kind == Tok::comment) {
                    if (!firstComment) {
                        result.comment += '\n';
                    }
                    firstComment = false;
                    result.comment += this->take().value;
                    this->endOfLine();
                    this->skipBlankLines();
                }

                this->keyword("events");
                this->block([&] {
                    Event event;
                    const Mark start = this->mark();
                    event.enabled = this->enabledLine();
                    event.call = this->callStatement("an event");
                    event.span = this->spanFrom(start);
                    result.events.push_back(std::move(event));
                });
                this->skipBlankLines();
                if (this->isWord("conditions")) {
                    this->take();
                    this->block([&] {
                        Condition condition;
                        condition.enabled = this->enabledLine();
                        condition.test = this->expression();
                        result.conditions.push_back(std::move(condition));
                    });
                }
                this->skipBlankLines();
                this->keyword("actions");
                this->actionBlock(result.actions);
                this->endOfLine();
                this->skipBlankLines();
                this->expect(Tok::rbrace, "'}' closing the trigger");
                this->endOfLine();
                return result;
            }

            // "{", lines, "}" for events and conditions: each line is read by item.
            template<class Item>
            void block(Item item) {
                this->expect(Tok::lbrace, "'{'");
                this->endOfLine();
                for (;;) {
                    this->skipBlankLines();
                    const Token& token = this->peek();
                    if (token.kind == Tok::rbrace) {
                        this->take();
                        this->endOfLine();
                        return;
                    }
                    if (token.kind == Tok::comment) {
                        fail(ErrorKind::unexpectedToken,
                             token.line,
                             token.column,
                             "a comment is allowed only at the start of a trigger or among its actions");
                    }
                    if (token.kind == Tok::end) {
                        this->unexpected("'}'");
                    }
                    item();
                    this->endOfLine();
                }
            }

            // "{" actions "}"; the caller ends the line (an if's "}" may be followed by else).
            void actionBlock(std::vector<Action>& actions) {
                DepthGuard guard(*this);
                this->expect(Tok::lbrace, "'{'");
                this->endOfLine();
                for (;;) {
                    this->skipBlankLines();
                    const Token& token = this->peek();
                    if (token.kind == Tok::rbrace) {
                        this->take();
                        return;
                    }
                    if (token.kind == Tok::end) {
                        this->unexpected("'}'");
                    }
                    actions.push_back(this->action());
                    this->endOfLine();
                }
            }

            Action action() {
                const Mark start = this->mark();
                Action result;
                result.enabled = this->enabledLine();
                const Token& token = this->peek();
                if (token.kind == Tok::comment) {
                    result.node = Comment{this->take().value};
                } else if (this->isWord("set")) {
                    this->take();
                    SetVariable set;
                    set.variable = this->variableReference(this->variableName("a variable"));
                    this->expect(Tok::assign, "'='");
                    set.value = this->expression();
                    result.node = std::move(set);
                } else if (this->isWord("if")) {
                    this->take();
                    IfThenElse branch;
                    branch.condition = this->expression();
                    this->actionBlock(branch.then);
                    if (this->isWord("else")) {
                        this->take();
                        this->actionBlock(branch.otherwise);
                    }
                    result.node = std::move(branch);
                } else if (this->isWord("for") || this->isWord("while")) {
                    fail(ErrorKind::futureSyntax,
                         token.line,
                         token.column,
                         "loops are not in format version " + std::to_string(formatVersion));
                } else if (this->atCall()) {
                    result.node = ActionCall{this->callStatement("an action")};
                } else {
                    this->unexpected("an action (a call, set, if or a comment)");
                }
                result.span = this->spanFrom(start);
                return result;
            }

            // A function's name followed by "(": a call. A name that is a keyword is a call only when
            // the parenthesis follows right after it (trigger("Crisis")).
            bool atCall() const {
                const Token& token = this->peek();
                return token.kind == Tok::name && (!isKeyword(token.source) || token.next == '(');
            }

            // A call standing as a line (an event or an action).
            Call callStatement(std::string_view expected) {
                if (!this->atCall()) {
                    this->unexpected(expected);
                }
                const Token name = this->take();
                if (this->peek().kind != Tok::lparen) {
                    this->unexpected("'(' after the function's name");
                }
                return this->callArguments(name);
            }

            // name "(" args ")": the name is resolved in the function table now.
            Call callArguments(const Token& name) {
                Call result;
                const auto function = this->table.find(name.source);
                if (!function) {
                    if (name.source == "wait") {
                        fail(ErrorKind::futureSyntax,
                             name.line,
                             name.column,
                             "waits are not in format version " + std::to_string(formatVersion));
                    }
                    fail(ErrorKind::unknownFunction,
                         name.line,
                         name.column,
                         "unknown function '" + std::string(name.source) + "'");
                }
                result.function = *function;
                this->expect(Tok::lparen, "'('");
                if (this->peek().kind != Tok::rparen) {
                    for (;;) {
                        result.arguments.push_back(this->expression());
                        if (this->peek().kind != Tok::comma) {
                            break;
                        }
                        this->take();
                    }
                }
                this->expect(Tok::rparen, "',' or ')'");
                return result;
            }

            VariableRef variableReference(std::string name) {
                VariableRef result;
                result.name = std::move(name);
                if (this->peek().kind == Tok::lbracket) {
                    this->take();
                    for (;;) {
                        result.keys.push_back(this->expression());
                        if (this->peek().kind != Tok::comma) {
                            break;
                        }
                        this->take();
                    }
                    this->expect(Tok::rbracket, "',' or ']'");
                }
                return result;
            }

            // Precedence, low to high: or, and, not, comparison, + - &+ &-, * / % &*, unary -.
            Expression expression() {
                DepthGuard guard(*this);
                return this->orExpression();
            }

            Expression binaryNode(BinaryOp op, Expression left, Expression right) {
                const SourceSpan span{left.span.line,
                                      left.span.column,
                                      this->lastLine == left.span.line && this->lastEnd > left.span.column
                                          ? this->lastEnd - left.span.column
                                          : 1};
                Expression result = binary(op, std::move(left), std::move(right));
                result.span = span;
                return result;
            }

            Expression orExpression() {
                Expression left = this->andExpression();
                while (this->isWord("or")) {
                    this->take();
                    Expression right = this->andExpression();
                    left = this->binaryNode(BinaryOp::or_, std::move(left), std::move(right));
                }
                return left;
            }
            Expression andExpression() {
                Expression left = this->notExpression();
                while (this->isWord("and")) {
                    this->take();
                    Expression right = this->notExpression();
                    left = this->binaryNode(BinaryOp::and_, std::move(left), std::move(right));
                }
                return left;
            }
            Expression notExpression() {
                if (!this->isWord("not")) {
                    return this->comparison();
                }
                DepthGuard guard(*this);
                const Mark start = this->mark();
                this->take();
                Expression operand = this->notExpression();
                Expression result = unary(UnaryOp::not_, std::move(operand));
                result.span = this->spanFrom(start);
                return result;
            }
            Expression comparison() {
                Expression left = this->additive();
                if (!isComparison(this->peek().kind)) {
                    return left;
                }
                const BinaryOp op = binaryOp(this->take().kind);
                Expression right = this->additive();
                if (isComparison(this->peek().kind)) {
                    const Token& token = this->peek();
                    fail(ErrorKind::chainedComparison,
                         token.line,
                         token.column,
                         "comparisons cannot be chained; use parentheses");
                }
                return this->binaryNode(op, std::move(left), std::move(right));
            }
            Expression additive() {
                Expression left = this->multiplicative();
                for (;;) {
                    const Tok kind = this->peek().kind;
                    if (kind != Tok::plus && kind != Tok::minus && kind != Tok::wrappingPlus &&
                        kind != Tok::wrappingMinus) {
                        return left;
                    }
                    this->take();
                    Expression right = this->multiplicative();
                    left = this->binaryNode(binaryOp(kind), std::move(left), std::move(right));
                }
            }
            Expression multiplicative() {
                Expression left = this->negation();
                for (;;) {
                    const Tok kind = this->peek().kind;
                    if (kind != Tok::star && kind != Tok::slash && kind != Tok::percent && kind != Tok::wrappingStar) {
                        return left;
                    }
                    this->take();
                    Expression right = this->negation();
                    left = this->binaryNode(binaryOp(kind), std::move(left), std::move(right));
                }
            }
            // "-5" (the minus right before the digits) is a negative literal; "-x", "-(5)" negate.
            Expression negation() {
                if (this->peek().kind != Tok::minus) {
                    return this->primary();
                }
                DepthGuard guard(*this);
                const Mark start = this->mark();
                const Token minus = this->take();
                if (isDigit(minus.next)) {
                    const Token number = this->take();
                    constexpr std::uint64_t limit = std::uint64_t(1) << 31;
                    if (number.magnitude > limit) {
                        fail(ErrorKind::integerTooLarge,
                             minus.line,
                             minus.column,
                             "-" + std::string(number.source) + " does not fit a 32-bit integer");
                    }
                    Expression result =
                        integer(static_cast<std::int32_t>(-static_cast<std::int64_t>(number.magnitude)));
                    result.span = this->spanFrom(start);
                    return result;
                }
                Expression operand = this->negation();
                Expression result = unary(UnaryOp::neg, std::move(operand));
                result.span = this->spanFrom(start);
                return result;
            }
            Expression primary() {
                const Token& token = this->peek();
                const Mark start = this->mark();
                Expression result;
                switch (token.kind) {
                    case Tok::integer:
                        if (token.magnitude > static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max())) {
                            fail(ErrorKind::integerTooLarge,
                                 token.line,
                                 token.column,
                                 std::string(token.source) + " does not fit a 32-bit integer");
                        }
                        result = integer(static_cast<std::int32_t>(token.magnitude));
                        this->take();
                        break;
                    case Tok::text:
                        result = text(this->take().value);
                        break;
                    case Tok::lparen: {
                        this->take();
                        result = this->expression();
                        this->expect(Tok::rparen, "')'");
                        return result;  // the span of what is inside
                    }
                    case Tok::name: {
                        if (this->isWord("true") || this->isWord("false")) {
                            result = boolean(token.source == "true");
                            this->take();
                            break;
                        }
                        if (isKeyword(token.source) && !this->atCall()) {
                            this->unexpected("an expression");
                        }
                        const Token name = this->take();
                        if (this->peek().kind == Tok::lparen) {
                            result.node = this->callArguments(name);
                        } else if (name.source.find('.') != std::string_view::npos) {
                            this->unexpected("'(' after the function's name");
                        } else {
                            result.node = this->variableReference(std::string(name.source));
                        }
                        break;
                    }
                    default:
                        this->unexpected("an expression");
                }
                result.span = this->spanFrom(start);
                return result;
            }
        };

        template<class T, class Read>
        Parsed<T> run(std::string_view text, const FunctionTable& table, Read read) {
            try {
                Parser parser(text, table);
                return read(parser);
            } catch (Failure& failure) {
                return std::move(failure.error);
            }
        }
    }

    bool isKeyword(std::string_view word) {
        for (const std::string_view keyword: keywords) {
            if (keyword == word) {
                return true;
            }
        }
        return false;
    }

    bool isVariableName(std::string_view name) {
        if (name.empty() || !isNameStart(name.front()) || isKeyword(name)) {
            return false;
        }
        for (const char c: name) {
            if (!isNameChar(c)) {
                return false;
            }
        }
        return true;
    }

    Parsed<TriggerMap> parseFile(std::string_view text, const FunctionTable& table) {
        return run<TriggerMap>(text, table, [](Parser& parser) {
            return parser.file();
        });
    }
    Parsed<Trigger> parseTrigger(std::string_view text, const FunctionTable& table) {
        return run<Trigger>(text, table, [](Parser& parser) {
            return parser.singleTrigger();
        });
    }
    Parsed<Expression> parseExpression(std::string_view text, const FunctionTable& table) {
        return run<Expression>(text, table, [](Parser& parser) {
            return parser.singleExpression();
        });
    }
}
