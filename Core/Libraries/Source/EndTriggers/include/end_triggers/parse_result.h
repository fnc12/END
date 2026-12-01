#pragma once

#include "error.h"
#include "spanned.h"

#include <variant>

namespace etg {

    // What the parser returns: the node with where it was written, or the first error.
    template<class T>
    using ParseResult = std::variant<Spanned<T>, Error>;
}
