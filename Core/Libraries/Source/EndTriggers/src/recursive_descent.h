#pragma once

#include "lexer.h"
#include "token.h"

#include "end_triggers/action.h"
#include "end_triggers/category.h"
#include "end_triggers/comment.h"
#include "end_triggers/condition.h"
#include "end_triggers/event.h"
#include "end_triggers/expression.h"
#include "end_triggers/function_table.h"
#include "end_triggers/predefined_initial_value.h"
#include "end_triggers/spanned.h"
#include "end_triggers/trigger.h"
#include "end_triggers/trigger_map.h"
#include "end_triggers/variable.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace etg {

    // One parse of one text: a recursive descent with one token of lookahead over the lexer, which
    // builds each node as a Spanned with its position, its children too. The grammar is line based: every statement
    // (category, variable, initial value, event, condition, action) ends at the end of its line or
    // at a ';' that another statement follows, so an expression never continues on the next line.
    // The first error throws a ParseFailure (parse_failure.h).
    class RecursiveDescent {
      public:
        RecursiveDescent(std::string_view text, const FunctionTable& functionTable);

        Spanned<TriggerMap> wholeTriggerMap();

        Spanned<Trigger> wholeTrigger();

        Spanned<Expression> wholeExpression();

      private:
        Lexer lexer;
        const FunctionTable& functionTable;
        Token currentToken;
        std::uint32_t lastLine = 1;
        std::uint32_t lastEnd = 1;  // the column after the last token taken
        int depth = 0;

        const Token& peek() const;

        // Takes the current token and returns it; the next one becomes current.
        Token take();

        bool isWord(std::string_view word) const;

        [[noreturn]] void unexpected(std::string_view expected) const;

        Token expect(TokenKind tokenKind, std::string_view expected);

        void keyword(std::string_view word);

        // The end of the line (or of the text) after something that must end it.
        void endOfLine();

        // After a statement: the end of its line, or ';' and either the end of the line or another
        // statement. Returns whether another statement follows on this line.
        bool endOfStatement();

        void skipBlankLines();

        // A comment where none can be kept (between the blocks of a trigger).
        void refuseComment() const;

        // Where the current token starts, for spanFrom.
        SourceSpan mark() const;

        // The current token's own span.
        SourceSpan currentSpan() const;

        // From the mark to the end of the last token taken; length 1 when that is on another line.
        SourceSpan spanFrom(SourceSpan startSourceSpan) const;

        // Runs the parse of a nested part (parentheses, unary operators, if blocks), refusing more
        // nesting than the limit: the text may come from other players.
        template<class ParsePart>
        auto nested(ParsePart parsePart);

        Spanned<Comment> comment();

        Spanned<Category> category();

        std::string variableName(std::string_view expected);

        Spanned<Variable> variableDeclaration();

        Spanned<PredefinedInitialValue> predefinedInitialValue();

        Spanned<Trigger> trigger();

        Spanned<Event> event();

        Spanned<Condition> condition();

        // "{", lines, "}" of events or conditions: each line is a comment or an item.
        template<class Entry, class ParseItem>
        void block(std::vector<Entry>& entries, ParseItem parseItem);

        // "{" actions "}"; the caller ends the line (an if's "}" may be followed by else).
        std::vector<Spanned<Action>> actionBlock();

        Spanned<Action> action();

        // A function's name followed by "(": a call. A name that is a keyword is a call only when
        // the parenthesis follows right after it (trigger("Crisis")).
        bool atCall() const;

        // A call standing as a line (an event or an action).
        Spanned<Call> callStatement(std::string_view expected);

        // name "(" arguments ")": the name is resolved in the function table now.
        Spanned<Call> callArguments(const Token& nameToken, SourceSpan startSourceSpan);

        Spanned<VariableReference> variableReference(std::string name, SourceSpan startSourceSpan);

        // Precedence, low to high: or, and, not, comparison, + - &+ &-, * / % &*, unary -.
        Spanned<Expression> expression();

        Spanned<Expression> binaryNode(BinaryOperator binaryOperator,
                                       Spanned<Expression> leftExpression,
                                       Spanned<Expression> rightExpression) const;

        Spanned<Expression> orExpression();

        Spanned<Expression> andExpression();

        Spanned<Expression> notExpression();

        Spanned<Expression> comparison();

        Spanned<Expression> additive();

        Spanned<Expression> multiplicative();

        // "-5" (the minus right before the digits) is a negative literal; "-x", "-(5)" negate.
        Spanned<Expression> negation();

        Spanned<Expression> primary();

        // A decimal literal (a fixed number) from its token's digits, with the minus before it or not: its digits
        // are read into Q16.16 here (FixedDecimal), never through a float. More than 4 decimals or a number outside
        // the fixed numbers is a parse error at startToken.
        Expression decimalLiteral(const Token& numberToken, const Token& startToken, bool negative) const;
    };
}
