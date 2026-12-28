#pragma once

#include "constness.h"
#include "expression_facts.h"

#include "end_triggers/arithmetic.h"
#include "end_triggers/check_options.h"
#include "end_triggers/error.h"
#include "end_triggers/printer.h"
#include "end_triggers/source_span.h"
#include "end_triggers/spanned.h"
#include "end_triggers/trigger_map.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace etg {

    // One check of one trigger set: walks the tree and collects the errors in file order. An error
    // is reported at the span of the Spanned node it is about.
    class CheckPass {
      public:
        CheckPass(const TriggerMap& triggerMap, const CheckOptions& checkOptions);

        std::vector<Error> run();

      private:
        // The folded values of a builtin's arguments (min, max, clamp).
        using FoldedArguments = std::array<std::int32_t, 3>;

        const TriggerMap& triggerMap;
        const FunctionTable& functionTable;
        Game game;
        const MapNames& mapNames;
        Printer printer;
        Arithmetic arithmetic;
        std::vector<Error> errors;
        std::optional<std::size_t> currentTriggerIndex;
        Responses providedResponses = Responses::none;

        void report(ErrorKind errorKind, SourceSpan sourceSpan, std::string message);

        const Variable* findUserVariable(std::string_view name) const;

        bool hasTrigger(std::string_view name) const;

        bool hasCategory(std::string_view name) const;

        void checkCategories();

        void checkVariables();

        void checkPredefinedInitialValues();

        void checkTrigger(const Spanned<Trigger>& trigger);

        // The event responses every event gives (none without events).
        Responses responsesOfEvents(const Trigger& trigger) const;

        void checkActions(const std::vector<Spanned<Action>>& actions);

        // set Variable = value, or a predefined variable's initial value (constant keys): returns
        // the facts of the value. Errors about the variable are at the statement.
        ExpressionFacts checkWrite(const VariableReference& variableReference,
                                   const Spanned<Expression>& expression,
                                   SourceSpan statementSourceSpan,
                                   bool userVariableAllowed,
                                   bool constantKeys);

        void checkPredefinedKeys(const PredefinedVariableEntry& predefinedVariableEntry,
                                 const VariableReference& variableReference,
                                 SourceSpan sourceSpan,
                                 bool constantKeys);

        // A call standing as a line (an event or an action), written at callSourceSpan.
        void checkStatementCall(const Call& call, SourceSpan callSourceSpan, FunctionKind functionKind);

        // Checks the arguments; returns the weakest constness of them (folded when there are none)
        // and the folded values of the first ones.
        Constness checkArguments(const FunctionEntry& functionEntry,
                                 const Call& call,
                                 SourceSpan callSourceSpan,
                                 FoldedArguments* foldedArguments);

        // A name argument: a text in quotes that names something that exists.
        void checkName(NameKind nameKind, const Spanned<Expression>& argumentExpression);

        // object_type(""): a call of a function whose object type name parameter gets "".
        bool isEveryType(const FunctionEntry& functionEntry, const Call& call) const;

        ExpressionFacts checkExpression(const Spanned<Expression>& expression, bool everyTypeAllowed = false);

        // An expression whose span is its holder's (a condition line).
        ExpressionFacts
        checkExpression(const Expression& expression, SourceSpan sourceSpan, bool everyTypeAllowed = false);

        // An integer literal written where a fixed number is expected is read as one (END-SANDWORM-PLAN.md 5.5): 2
        // is 2.0; the other facts are given back as they are. A literal outside fixedIntegerRange is an error (the
        // facts then have no type).
        ExpressionFacts
        readAs(const Spanned<Expression>& expression, const ExpressionFacts& expressionFacts, ValueType expectedType);

        ExpressionFacts checkNode(const IntegerLiteral& integerLiteral, const Expression&, SourceSpan, bool);

        ExpressionFacts
        checkNode(const FixedLiteral& fixedLiteral, const Expression& expression, SourceSpan sourceSpan, bool);

        ExpressionFacts checkNode(const BooleanLiteral& booleanLiteral, const Expression&, SourceSpan, bool);

        ExpressionFacts checkNode(const TextLiteral& textLiteral, const Expression&, SourceSpan, bool);

        ExpressionFacts checkNode(const VariableReference& variableReference,
                                  const Expression& expression,
                                  SourceSpan sourceSpan,
                                  bool);

        ExpressionFacts
        checkNode(const Call& call, const Expression& expression, SourceSpan sourceSpan, bool everyTypeAllowed);

        ExpressionFacts
        checkNode(const UnaryOperation& unaryOperation, const Expression& expression, SourceSpan sourceSpan, bool);

        ExpressionFacts
        checkNode(const BinaryOperation& binaryOperation, const Expression& expression, SourceSpan sourceSpan, bool);

        // A builtin of folded integer arguments.
        std::int32_t fold(Builtin builtin, const FoldedArguments& foldedArguments) const;
    };
}
