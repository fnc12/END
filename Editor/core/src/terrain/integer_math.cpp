#include "terrain/integer_math.h"

#include <cmath>

namespace end_editor {

    std::int64_t floorDivide(std::int64_t numerator, std::int64_t denominator) {
        auto quotient = numerator / denominator;
        if ((numerator % denominator != 0) && (numerator < 0)) {
            --quotient;
        }
        return quotient;
    }

    std::int64_t integerSquareRoot(std::int64_t value) {
        if (value <= 0) {
            return 0;
        }
        // A first guess from the double, then corrected by whole steps.
        auto root = std::int64_t(std::sqrt(double(value)));
        while (root > 0 && root * root > value) {
            --root;
        }
        while ((root + 1) * (root + 1) <= value) {
            ++root;
        }
        return root;
    }

    std::int64_t sixteenths(double worldUnits) {
        return std::llround(worldUnits * 16.0);
    }
}
