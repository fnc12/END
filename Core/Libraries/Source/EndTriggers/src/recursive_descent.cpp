#include "recursive_descent.h"

#include "characters.h"
#include "parse_failure.h"

#include "end_triggers/expression_helpers.h"
#include "end_triggers/format_version.h"
#include "end_triggers/keywords.h"
#include "end_triggers/value_type.h"

#include <limits>
#include <optional>
#include <utility>

namespace etg {

    namespace {
        // Nesting of parentheses, unary operators and if blocks.
        constexpr int maximumDepth = 200;

        // How a token is named in "expected ..., found ..."; empty: by its text.
        std::string_view describe(TokenKind tokenKind) {
            switch (tokenKind) {
                case TokenKind::end:
                    return "the end of the text";
                case TokenKind::newline:
                    return "the end of the line";
                case TokenKind::integer:
                    return "an integer";
                case TokenKind::text:
                    return "a text";
                case TokenKind::comment:
                    return "a comment";
                default:
                    return {};
            }
        }

        bool isComparison(TokenKind tokenKind) {
            return tokenKind >= TokenKind::equal && tokenKind <= TokenKind::greaterOrEqual;
        }

        bool isAdditive(TokenKind tokenKind) {
            return tokenKind == TokenKind::plus || tokenKind == TokenKind::minus ||
                   tokenKind == TokenKind::wrappingPlus || tokenKind == TokenKind::wrappingMinus;
        }

        bool isMultiplicative(TokenKind tokenKind) {
            return tokenKind == TokenKind::star || tokenKind == TokenKind::slash || tokenKind == TokenKind::percent ||
                   tokenKind == TokenKind::wrappingStar;
        }

        // The operator of an operator token (+ - * & forms, / %, comparisons).
        BinaryOperator binaryOperatorOf(TokenKind tokenKind) {
            switch (tokenKind) {
                case TokenKind::plus:
                    return BinaryOperator::add;
                case TokenKind::minus:
                    return BinaryOperator::subtract;
                case TokenKind::star:
                    return BinaryOperator::multiply;
                case TokenKind::wrappingPlus:
                    return BinaryOperator::wrappingAdd;
                case TokenKind::wrappingMinus:
                    return BinaryOperator::wrappingSubtract;
                case TokenKind::wrappingStar:
                    return BinaryOperator::wrappingMultiply;
                case TokenKind::slash:
                    return BinaryOperator::divide;
                case TokenKind::percent:
                    return BinaryOperator::remainder;
                case TokenKind::equal:
                    return BinaryOperator::equal;
                case TokenKind::notEqual:
                    return BinaryOperator::notEqual;
                case TokenKind::less:
                    return BinaryOperator::less;
                case TokenKind::lessOrEqual:
                    return BinaryOperator::lessOrEqual;
                case TokenKind::greater:
                    return BinaryOperator::greater;
                default:
                    return BinaryOperator::greaterOrEqual;
            }
        }

        // Moves a parsed item into its list and its positions into the list's tree.
        template<class Entry, class Item>
        void append(Spanned<Item> spannedItem, std::vector<Entry>& entries, SourceSpanTree& blockTree) {
            entries.emplace_back(std::move(spannedItem.node));
            blockTree.parts.push_back(std::move(spannedItem.sourceSpanTree));
        }

        // The top-level comments read so far go to the group of the item after them.
        template<class Entry>
        void appendComments(std::vector<Spanned<Comment>>& pendingComments,
                            std::vector<Entry>& entries,
                            SourceSpanTree& blockTree) {
            for (Spanned<Comment>& spannedComment: pendingComments) {
                append(std::move(spannedComment), entries, blockTree);
            }
            pendingComments.clear();
        }
    }

    template<class ParsePart>
    auto RecursiveDescent::nested(ParsePart parsePart) {
        if (++this->depth > maximumDepth) {
            const Token& token = this->peek();
            failParse(ErrorKind::tooDeep,
                      token.line,
                      token.column,
                      "nested deeper than " + std::to_string(maximumDepth) + " levels");
        }
        auto result = parsePart();
        --this->depth;
        return result;
    }

    template<class Entry, class ParseItem>
    void RecursiveDescent::block(std::vector<Entry>& entries, SourceSpanTree& blockTree, ParseItem parseItem) {
        this->expect(TokenKind::leftBrace, "'{'");
        this->endOfLine();
        bool statementFollows = false;
        for (;;) {
            this->skipBlankLines();
            const TokenKind tokenKind = this->peek().tokenKind;
            if (!statementFollows && tokenKind == TokenKind::rightBrace) {
                this->take();
                this->endOfLine();
                return;
            }
            if (tokenKind == TokenKind::end) {
                this->unexpected("'}'");
            }
            if (tokenKind == TokenKind::comment) {
                append(this->comment(), entries, blockTree);
                this->endOfLine();
                continue;
            }
            append(parseItem(), entries, blockTree);
            statementFollows = this->endOfStatement();
        }
    }

    RecursiveDescent::RecursiveDescent(std::string_view text, const FunctionTable& functionTable) :
        lexer(text), functionTable(functionTable) {
        this->lexer.read(this->currentToken);
    }

    Spanned<TriggerMap> RecursiveDescent::wholeTriggerMap() {
        Spanned<TriggerMap> result;
        TriggerMap& triggerMap = result.node;
        SourceSpanTree& tree = result.sourceSpanTree;
        tree.parts.resize(4);
        this->skipBlankLines();
        const SourceSpan start = this->mark();
        this->keyword("etg");
        const Token& version = this->peek();
        if (version.tokenKind != TokenKind::integer) {
            this->unexpected("the format version");
        }
        if (version.magnitude != formatVersion) {
            failParse(ErrorKind::unsupportedVersion,
                      version.line,
                      version.column,
                      "format version " + std::string(version.source) + " is not supported (this build reads " +
                          std::to_string(formatVersion) + ")");
        }
        triggerMap.formatVersion = formatVersion;
        this->take();
        tree.sourceSpan = this->spanFrom(start);
        this->endOfStatement();
        std::vector<Spanned<Comment>> pendingComments;
        for (;;) {
            this->skipBlankLines();
            const TokenKind tokenKind = this->peek().tokenKind;
            if (tokenKind == TokenKind::end) {
                appendComments(pendingComments, triggerMap.triggers, tree.parts.at(3));
                return result;
            }
            if (tokenKind == TokenKind::comment) {
                pendingComments.push_back(this->comment());
                this->endOfLine();
                continue;
            }
            if (this->isWord("category")) {
                appendComments(pendingComments, triggerMap.categories, tree.parts.at(0));
                append(this->category(), triggerMap.categories, tree.parts.at(0));
            } else if (this->isWord("variable")) {
                appendComments(pendingComments, triggerMap.variables, tree.parts.at(1));
                append(this->variableDeclaration(), triggerMap.variables, tree.parts.at(1));
            } else if (this->isWord("initial")) {
                appendComments(pendingComments, triggerMap.predefinedInitialValues, tree.parts.at(2));
                append(this->predefinedInitialValue(), triggerMap.predefinedInitialValues, tree.parts.at(2));
            } else if (this->isWord("trigger")) {
                appendComments(pendingComments, triggerMap.triggers, tree.parts.at(3));
                append(this->trigger(), triggerMap.triggers, tree.parts.at(3));
            } else {
                this->unexpected("category, variable, initial or trigger");
            }
            this->endOfStatement();
        }
    }

    Spanned<Trigger> RecursiveDescent::wholeTrigger() {
        this->skipBlankLines();
        if (!this->isWord("trigger")) {
            this->unexpected("trigger");
        }
        Spanned<Trigger> result = this->trigger();
        this->endOfLine();
        this->skipBlankLines();
        if (this->peek().tokenKind != TokenKind::end) {
            this->unexpected("the end of the text");
        }
        return result;
    }

    Spanned<Expression> RecursiveDescent::wholeExpression() {
        Spanned<Expression> result = this->expression();
        if (this->peek().tokenKind != TokenKind::end) {
            this->unexpected("the end of the expression");
        }
        return result;
    }

    const Token& RecursiveDescent::peek() const {
        return this->currentToken;
    }

    Token RecursiveDescent::take() {
        Token taken = std::move(this->currentToken);
        this->lastLine = taken.line;
        this->lastEnd = taken.column + static_cast<std::uint32_t>(taken.source.size());
        this->currentToken = Token{};
        this->lexer.read(this->currentToken);
        return taken;
    }

    bool RecursiveDescent::isWord(std::string_view word) const {
        return this->currentToken.tokenKind == TokenKind::name && this->currentToken.source == word;
    }

    void RecursiveDescent::unexpected(std::string_view expected) const {
        const Token& token = this->peek();
        std::string message = "expected " + std::string(expected) + ", found ";
        const std::string_view description = describe(token.tokenKind);
        if (!description.empty()) {
            message += description;
        } else if (token.tokenKind == TokenKind::name && isKeyword(token.source)) {
            message += "keyword '" + std::string(token.source) + "'";
        } else {
            message += "'" + std::string(token.source) + "'";
        }
        failParse(ErrorKind::unexpectedToken, token.line, token.column, std::move(message));
    }

    Token RecursiveDescent::expect(TokenKind tokenKind, std::string_view expected) {
        if (this->peek().tokenKind != tokenKind) {
            this->unexpected(expected);
        }
        return this->take();
    }

    void RecursiveDescent::keyword(std::string_view word) {
        if (!this->isWord(word)) {
            this->unexpected(word);
        }
        this->take();
    }

    void RecursiveDescent::endOfLine() {
        const Token& token = this->peek();
        if (token.tokenKind == TokenKind::newline) {
            this->take();
            return;
        }
        if (token.tokenKind == TokenKind::comment) {
            failParse(ErrorKind::unexpectedToken, token.line, token.column, "a comment must be on a line of its own");
        }
        if (token.tokenKind != TokenKind::end) {
            this->unexpected("the end of the line");
        }
    }

    bool RecursiveDescent::endOfStatement() {
        if (this->peek().tokenKind != TokenKind::semicolon) {
            this->endOfLine();
            return false;
        }
        this->take();
        const TokenKind tokenKind = this->peek().tokenKind;
        if (tokenKind == TokenKind::newline || tokenKind == TokenKind::end || tokenKind == TokenKind::comment) {
            this->endOfLine();
            return false;
        }
        return true;
    }

    void RecursiveDescent::skipBlankLines() {
        while (this->peek().tokenKind == TokenKind::newline) {
            this->take();
        }
    }

    void RecursiveDescent::refuseComment() const {
        const Token& token = this->peek();
        if (token.tokenKind == TokenKind::comment) {
            failParse(ErrorKind::unexpectedToken,
                      token.line,
                      token.column,
                      "a comment can be at the top level, at the start of a trigger and inside its blocks, not "
                      "between them");
        }
    }

    SourceSpan RecursiveDescent::mark() const {
        return SourceSpan{this->currentToken.line, this->currentToken.column, 0};
    }

    SourceSpan RecursiveDescent::currentSpan() const {
        return SourceSpan{this->currentToken.line,
                          this->currentToken.column,
                          static_cast<std::uint32_t>(this->currentToken.source.size())};
    }

    SourceSpan RecursiveDescent::spanFrom(SourceSpan startSourceSpan) const {
        std::uint32_t length = 1;
        if (this->lastLine == startSourceSpan.line && this->lastEnd > startSourceSpan.column) {
            length = this->lastEnd - startSourceSpan.column;
        }
        return SourceSpan{startSourceSpan.line, startSourceSpan.column, length};
    }

    Spanned<Comment> RecursiveDescent::comment() {
        const SourceSpan start = this->mark();
        Spanned<Comment> result;
        result.node.text = this->take().value;
        result.sourceSpanTree.sourceSpan = this->spanFrom(start);
        return result;
    }

    Spanned<Category> RecursiveDescent::category() {
        const SourceSpan start = this->mark();
        this->take();
        Spanned<Category> result;
        result.node.name = this->expect(TokenKind::text, "the category's name in quotes").value;
        result.sourceSpanTree.sourceSpan = this->spanFrom(start);
        return result;
    }

    std::string RecursiveDescent::variableName(std::string_view expected) {
        const Token& token = this->peek();
        if (token.tokenKind != TokenKind::name || isKeyword(token.source) ||
            token.source.find('.') != std::string_view::npos) {
            this->unexpected(expected);
        }
        return std::string(this->take().source);
    }

    Spanned<Variable> RecursiveDescent::variableDeclaration() {
        const SourceSpan start = this->mark();
        this->take();
        Spanned<Variable> result;
        const Token& typeToken = this->peek();
        if (typeToken.tokenKind != TokenKind::name) {
            this->unexpected("a type");
        }
        const std::optional<ValueType> valueType = valueTypeFromName(typeToken.source);
        if (!valueType) {
            failParse(ErrorKind::unknownType,
                      typeToken.line,
                      typeToken.column,
                      "unknown type '" + std::string(typeToken.source) + "'");
        }
        result.node.valueType = *valueType;
        this->take();
        result.node.name = this->variableName("the variable's name");
        if (this->peek().tokenKind == TokenKind::leftBracket) {
            const Token& bracket = this->peek();
            failParse(ErrorKind::futureSyntax,
                      bracket.line,
                      bracket.column,
                      "arrays are not in format version " + std::to_string(formatVersion));
        }
        this->expect(TokenKind::assign, "'='");
        Spanned<Expression> initialExpression = this->expression();
        result.node.initialExpression = std::move(initialExpression.node);
        result.sourceSpanTree.parts.push_back(std::move(initialExpression.sourceSpanTree));
        result.sourceSpanTree.sourceSpan = this->spanFrom(start);
        return result;
    }

    Spanned<PredefinedInitialValue> RecursiveDescent::predefinedInitialValue() {
        const SourceSpan start = this->mark();
        this->take();
        Spanned<PredefinedInitialValue> result;
        const SourceSpan nameStart = this->mark();
        Spanned<VariableReference> reference =
            this->variableReference(this->variableName("a predefined variable"), nameStart);
        this->expect(TokenKind::assign, "'='");
        Spanned<Expression> expression = this->expression();
        result.node.variableReference = std::move(reference.node);
        result.node.expression = std::move(expression.node);
        result.sourceSpanTree.parts.push_back(std::move(reference.sourceSpanTree));
        result.sourceSpanTree.parts.push_back(std::move(expression.sourceSpanTree));
        result.sourceSpanTree.sourceSpan = this->spanFrom(start);
        return result;
    }

    Spanned<Trigger> RecursiveDescent::trigger() {
        Spanned<Trigger> result;
        Trigger& trigger = result.node;
        SourceSpanTree& tree = result.sourceSpanTree;
        tree.sourceSpan = this->currentSpan();
        tree.parts.resize(4);
        this->take();
        trigger.name = this->expect(TokenKind::text, "the trigger's name in quotes").value;
        if (this->isWord("category")) {
            this->take();
            trigger.categoryName = this->expect(TokenKind::text, "the category's name in quotes").value;
        }
        bool disabled = false;
        bool initiallyOff = false;
        while (this->isWord("disabled") || this->isWord("initially_off")) {
            bool& flag = this->isWord("disabled") ? disabled : initiallyOff;
            const Token token = this->take();
            if (flag) {
                failParse(ErrorKind::duplicateFlag,
                          token.line,
                          token.column,
                          "'" + std::string(token.source) + "' is given twice");
            }
            flag = true;
        }
        trigger.enabled = !disabled;
        trigger.initiallyOn = !initiallyOff;
        this->expect(TokenKind::leftBrace, "'{'");
        this->endOfLine();

        // The trigger's own comment: the comment lines before its events.
        this->skipBlankLines();
        while (this->peek().tokenKind == TokenKind::comment) {
            append(this->comment(), trigger.comments, tree.parts.at(0));
            this->endOfLine();
            this->skipBlankLines();
        }

        tree.parts.at(1).sourceSpan = this->currentSpan();
        this->keyword("events");
        this->block(trigger.events, tree.parts.at(1), [this] {
            return this->event();
        });
        this->skipBlankLines();
        this->refuseComment();
        if (this->isWord("conditions")) {
            tree.parts.at(2).sourceSpan = this->currentSpan();
            this->take();
            this->block(trigger.conditions, tree.parts.at(2), [this] {
                return this->condition();
            });
        }
        this->skipBlankLines();
        this->refuseComment();
        const SourceSpan actionsSpan = this->currentSpan();
        this->keyword("actions");
        Spanned<std::vector<Action>> actions = this->actionBlock();
        trigger.actions = std::move(actions.node);
        tree.parts.at(3) = std::move(actions.sourceSpanTree);
        tree.parts.at(3).sourceSpan = actionsSpan;
        this->endOfLine();
        this->skipBlankLines();
        this->refuseComment();
        this->expect(TokenKind::rightBrace, "'}' closing the trigger");
        return result;
    }

    Spanned<Event> RecursiveDescent::event() {
        Spanned<Call> call = this->callStatement("an event");
        return Spanned<Event>{std::move(call.sourceSpanTree), Event{std::move(call.node)}};
    }

    Spanned<Condition> RecursiveDescent::condition() {
        Spanned<Expression> expression = this->expression();
        return Spanned<Condition>{std::move(expression.sourceSpanTree), Condition{std::move(expression.node)}};
    }

    Spanned<std::vector<Action>> RecursiveDescent::actionBlock() {
        return this->nested([this] {
            Spanned<std::vector<Action>> result;
            result.sourceSpanTree.sourceSpan = this->currentSpan();
            this->expect(TokenKind::leftBrace, "'{'");
            this->endOfLine();
            bool statementFollows = false;
            for (;;) {
                this->skipBlankLines();
                const TokenKind tokenKind = this->peek().tokenKind;
                if (!statementFollows && tokenKind == TokenKind::rightBrace) {
                    this->take();
                    return result;
                }
                if (tokenKind == TokenKind::end) {
                    this->unexpected("'}'");
                }
                if (tokenKind == TokenKind::comment) {
                    Spanned<Comment> comment = this->comment();
                    result.node.push_back(Action{std::move(comment.node)});
                    result.sourceSpanTree.parts.push_back(std::move(comment.sourceSpanTree));
                    this->endOfLine();
                    continue;
                }
                append(this->action(), result.node, result.sourceSpanTree);
                statementFollows = this->endOfStatement();
            }
        });
    }

    Spanned<Action> RecursiveDescent::action() {
        const SourceSpan start = this->mark();
        const Token& token = this->peek();
        if (this->isWord("set")) {
            this->take();
            const SourceSpan nameStart = this->mark();
            Spanned<VariableReference> reference = this->variableReference(this->variableName("a variable"), nameStart);
            this->expect(TokenKind::assign, "'='");
            Spanned<Expression> expression = this->expression();
            Spanned<Action> result;
            result.node.node = SetVariable{std::move(reference.node), std::move(expression.node)};
            result.sourceSpanTree.parts.push_back(std::move(reference.sourceSpanTree));
            result.sourceSpanTree.parts.push_back(std::move(expression.sourceSpanTree));
            result.sourceSpanTree.sourceSpan = this->spanFrom(start);
            return result;
        }
        if (this->isWord("if")) {
            this->take();
            Spanned<Expression> conditionExpression = this->expression();
            const SourceSpan header = this->spanFrom(start);
            Spanned<std::vector<Action>> thenActions = this->actionBlock();
            Spanned<std::vector<Action>> elseActions;
            if (this->isWord("else")) {
                this->take();
                elseActions = this->actionBlock();
            }
            Spanned<Action> result;
            result.node.node = IfThenElse{std::move(conditionExpression.node),
                                          std::move(thenActions.node),
                                          std::move(elseActions.node)};
            result.sourceSpanTree.sourceSpan = header;
            result.sourceSpanTree.parts.push_back(std::move(conditionExpression.sourceSpanTree));
            result.sourceSpanTree.parts.push_back(std::move(thenActions.sourceSpanTree));
            result.sourceSpanTree.parts.push_back(std::move(elseActions.sourceSpanTree));
            return result;
        }
        if (this->isWord("for") || this->isWord("while")) {
            failParse(ErrorKind::futureSyntax,
                      token.line,
                      token.column,
                      "loops are not in format version " + std::to_string(formatVersion));
        }
        if (!this->atCall()) {
            this->unexpected("an action (a call, set or if)");
        }
        Spanned<Call> call = this->callStatement("an action");
        return Spanned<Action>{std::move(call.sourceSpanTree), Action{std::move(call.node)}};
    }

    bool RecursiveDescent::atCall() const {
        const Token& token = this->peek();
        return token.tokenKind == TokenKind::name && (!isKeyword(token.source) || token.next == '(');
    }

    Spanned<Call> RecursiveDescent::callStatement(std::string_view expected) {
        if (!this->atCall()) {
            this->unexpected(expected);
        }
        const SourceSpan start = this->mark();
        const Token name = this->take();
        if (this->peek().tokenKind != TokenKind::leftParenthesis) {
            this->unexpected("'(' after the function's name");
        }
        return this->callArguments(name, start);
    }

    Spanned<Call> RecursiveDescent::callArguments(const Token& nameToken, SourceSpan startSourceSpan) {
        const std::optional<FunctionId> functionId = this->functionTable.findFunction(nameToken.source);
        if (!functionId) {
            if (nameToken.source == "wait") {
                failParse(ErrorKind::futureSyntax,
                          nameToken.line,
                          nameToken.column,
                          "waits are not in format version " + std::to_string(formatVersion));
            }
            failParse(ErrorKind::unknownFunction,
                      nameToken.line,
                      nameToken.column,
                      "unknown function '" + std::string(nameToken.source) + "'");
        }
        Spanned<Call> result;
        result.node.functionId = *functionId;
        this->expect(TokenKind::leftParenthesis, "'('");
        if (this->peek().tokenKind != TokenKind::rightParenthesis) {
            for (;;) {
                append(this->expression(), result.node.arguments, result.sourceSpanTree);
                if (this->peek().tokenKind != TokenKind::comma) {
                    break;
                }
                this->take();
            }
        }
        this->expect(TokenKind::rightParenthesis, "',' or ')'");
        result.sourceSpanTree.sourceSpan = this->spanFrom(startSourceSpan);
        return result;
    }

    Spanned<VariableReference> RecursiveDescent::variableReference(std::string name, SourceSpan startSourceSpan) {
        Spanned<VariableReference> result;
        result.node.name = std::move(name);
        if (this->peek().tokenKind == TokenKind::leftBracket) {
            this->take();
            for (;;) {
                append(this->expression(), result.node.keys, result.sourceSpanTree);
                if (this->peek().tokenKind != TokenKind::comma) {
                    break;
                }
                this->take();
            }
            this->expect(TokenKind::rightBracket, "',' or ']'");
        }
        result.sourceSpanTree.sourceSpan = this->spanFrom(startSourceSpan);
        return result;
    }

    Spanned<Expression> RecursiveDescent::expression() {
        return this->nested([this] {
            return this->orExpression();
        });
    }

    Spanned<Expression> RecursiveDescent::binaryNode(BinaryOperator binaryOperator,
                                                     Spanned<Expression> leftExpression,
                                                     Spanned<Expression> rightExpression) const {
        Spanned<Expression> result;
        result.sourceSpanTree.sourceSpan = this->spanFrom(leftExpression.sourceSpanTree.sourceSpan);
        result.node = binaryOperation(binaryOperator, std::move(leftExpression.node), std::move(rightExpression.node));
        result.sourceSpanTree.parts.push_back(std::move(leftExpression.sourceSpanTree));
        result.sourceSpanTree.parts.push_back(std::move(rightExpression.sourceSpanTree));
        return result;
    }

    Spanned<Expression> RecursiveDescent::orExpression() {
        Spanned<Expression> leftExpression = this->andExpression();
        while (this->isWord("or")) {
            this->take();
            Spanned<Expression> rightExpression = this->andExpression();
            leftExpression =
                this->binaryNode(BinaryOperator::logicalOr, std::move(leftExpression), std::move(rightExpression));
        }
        return leftExpression;
    }

    Spanned<Expression> RecursiveDescent::andExpression() {
        Spanned<Expression> leftExpression = this->notExpression();
        while (this->isWord("and")) {
            this->take();
            Spanned<Expression> rightExpression = this->notExpression();
            leftExpression =
                this->binaryNode(BinaryOperator::logicalAnd, std::move(leftExpression), std::move(rightExpression));
        }
        return leftExpression;
    }

    Spanned<Expression> RecursiveDescent::notExpression() {
        if (!this->isWord("not")) {
            return this->comparison();
        }
        return this->nested([this] {
            const SourceSpan start = this->mark();
            this->take();
            Spanned<Expression> operand = this->notExpression();
            Spanned<Expression> result;
            result.node = unaryOperation(UnaryOperator::logicalNot, std::move(operand.node));
            result.sourceSpanTree.parts.push_back(std::move(operand.sourceSpanTree));
            result.sourceSpanTree.sourceSpan = this->spanFrom(start);
            return result;
        });
    }

    Spanned<Expression> RecursiveDescent::comparison() {
        Spanned<Expression> leftExpression = this->additive();
        if (!isComparison(this->peek().tokenKind)) {
            return leftExpression;
        }
        const BinaryOperator binaryOperator = binaryOperatorOf(this->take().tokenKind);
        Spanned<Expression> rightExpression = this->additive();
        if (isComparison(this->peek().tokenKind)) {
            const Token& token = this->peek();
            failParse(ErrorKind::chainedComparison,
                      token.line,
                      token.column,
                      "comparisons cannot be chained; use parentheses");
        }
        return this->binaryNode(binaryOperator, std::move(leftExpression), std::move(rightExpression));
    }

    Spanned<Expression> RecursiveDescent::additive() {
        Spanned<Expression> leftExpression = this->multiplicative();
        while (isAdditive(this->peek().tokenKind)) {
            const BinaryOperator binaryOperator = binaryOperatorOf(this->take().tokenKind);
            Spanned<Expression> rightExpression = this->multiplicative();
            leftExpression = this->binaryNode(binaryOperator, std::move(leftExpression), std::move(rightExpression));
        }
        return leftExpression;
    }

    Spanned<Expression> RecursiveDescent::multiplicative() {
        Spanned<Expression> leftExpression = this->negation();
        while (isMultiplicative(this->peek().tokenKind)) {
            const BinaryOperator binaryOperator = binaryOperatorOf(this->take().tokenKind);
            Spanned<Expression> rightExpression = this->negation();
            leftExpression = this->binaryNode(binaryOperator, std::move(leftExpression), std::move(rightExpression));
        }
        return leftExpression;
    }

    Spanned<Expression> RecursiveDescent::negation() {
        if (this->peek().tokenKind != TokenKind::minus) {
            return this->primary();
        }
        return this->nested([this] {
            const SourceSpan start = this->mark();
            const Token minus = this->take();
            Spanned<Expression> result;
            if (isDigit(minus.next)) {
                const Token number = this->take();
                constexpr std::uint64_t limit = std::uint64_t(1) << 31;
                if (number.magnitude > limit) {
                    failParse(ErrorKind::integerTooLarge,
                              minus.line,
                              minus.column,
                              "-" + std::string(number.source) + " does not fit a 32-bit integer");
                }
                result.node = integerLiteral(static_cast<std::int32_t>(-static_cast<std::int64_t>(number.magnitude)));
                result.sourceSpanTree.sourceSpan = this->spanFrom(start);
                return result;
            }
            Spanned<Expression> operand = this->negation();
            result.node = unaryOperation(UnaryOperator::negate, std::move(operand.node));
            result.sourceSpanTree.parts.push_back(std::move(operand.sourceSpanTree));
            result.sourceSpanTree.sourceSpan = this->spanFrom(start);
            return result;
        });
    }

    Spanned<Expression> RecursiveDescent::primary() {
        const Token& token = this->peek();
        const SourceSpan start = this->mark();
        Spanned<Expression> result;
        switch (token.tokenKind) {
            case TokenKind::integer:
                if (token.magnitude > static_cast<std::uint64_t>(std::numeric_limits<std::int32_t>::max())) {
                    failParse(ErrorKind::integerTooLarge,
                              token.line,
                              token.column,
                              std::string(token.source) + " does not fit a 32-bit integer");
                }
                result.node = integerLiteral(static_cast<std::int32_t>(token.magnitude));
                this->take();
                break;
            case TokenKind::text:
                result.node = textLiteral(this->take().value);
                break;
            case TokenKind::leftParenthesis: {
                this->take();
                result = this->expression();
                this->expect(TokenKind::rightParenthesis, "')'");
                return result;  // the span of what is inside
            }
            case TokenKind::name: {
                if (this->isWord("true") || this->isWord("false")) {
                    result.node = booleanLiteral(token.source == "true");
                    this->take();
                    break;
                }
                if (isKeyword(token.source) && !this->atCall()) {
                    this->unexpected("an expression");
                }
                const Token name = this->take();
                if (this->peek().tokenKind == TokenKind::leftParenthesis) {
                    Spanned<Call> call = this->callArguments(name, start);
                    return Spanned<Expression>{std::move(call.sourceSpanTree), Expression{std::move(call.node)}};
                }
                if (name.source.find('.') != std::string_view::npos) {
                    this->unexpected("'(' after the function's name");
                }
                Spanned<VariableReference> reference = this->variableReference(std::string(name.source), start);
                return Spanned<Expression>{std::move(reference.sourceSpanTree), Expression{std::move(reference.node)}};
            }
            default:
                this->unexpected("an expression");
        }
        result.sourceSpanTree.sourceSpan = this->spanFrom(start);
        return result;
    }
}
