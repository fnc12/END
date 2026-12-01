#include "parse_failure.h"

namespace etg {

    void failParse(ErrorKind errorKind, std::uint32_t line, std::uint32_t column, std::string message) {
        throw ParseFailure{Error{errorKind, SourceSpan{line, column, 1}, std::move(message), std::nullopt}};
    }
}
