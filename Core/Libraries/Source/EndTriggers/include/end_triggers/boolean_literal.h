#pragma once

namespace etg {

    // true or false.
    struct BooleanLiteral {
        bool value = false;

        bool operator==(const BooleanLiteral&) const = default;
    };
}
