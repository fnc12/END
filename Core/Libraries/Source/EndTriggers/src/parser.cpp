#include "end_triggers/parser.h"

#include "parse_failure.h"
#include "recursive_descent.h"

#include <utility>

namespace etg {

    namespace {
        // Runs one parse; the first error, thrown inside, becomes the result.
        template<class T, class ParseWhole>
        ParseResult<T> run(std::string_view text, const FunctionTable& functionTable, ParseWhole parseWhole) {
            try {
                RecursiveDescent recursiveDescent(text, functionTable);
                return parseWhole(recursiveDescent);
            } catch (ParseFailure& parseFailure) {
                return std::move(parseFailure.error);
            }
        }
    }

    Parser::Parser(const FunctionTable& functionTable) : functionTable(functionTable) {}

    ParseResult<TriggerMap> Parser::parseTriggerMap(std::string_view text) const {
        return run<TriggerMap>(text, this->functionTable, [](RecursiveDescent& recursiveDescent) {
            return recursiveDescent.wholeTriggerMap();
        });
    }

    ParseResult<Trigger> Parser::parseTrigger(std::string_view text) const {
        return run<Trigger>(text, this->functionTable, [](RecursiveDescent& recursiveDescent) {
            return recursiveDescent.wholeTrigger();
        });
    }

    ParseResult<Expression> Parser::parseExpression(std::string_view text) const {
        return run<Expression>(text, this->functionTable, [](RecursiveDescent& recursiveDescent) {
            return recursiveDescent.wholeExpression();
        });
    }
}
