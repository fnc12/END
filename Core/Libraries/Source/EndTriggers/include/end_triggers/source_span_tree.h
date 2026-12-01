#pragma once

#include "source_span.h"

#include <cstddef>
#include <vector>

namespace etg {

    // The positions of a parsed node and of its parts, in the shape of the node: sourceSpan is
    // where the node is written, parts.at(i) the tree of its i-th part. The parts of each node:
    // - Expression: a VariableReference its keys, a Call its arguments, a UnaryOperation
    //   [operand], a BinaryOperation [left, right], a literal none. A parenthesized expression
    //   spans what is inside the parentheses.
    // - Comment, Category: none; the span is the line.
    // - Variable: [initial expression]. PredefinedInitialValue: [variable reference, expression].
    // - Event: the tree of its call. Condition: the tree of its expression.
    // - Action: a Call its tree; SetVariable [variable reference, expression]; IfThenElse
    //   [condition, then block, else block]; Comment none.
    // - Trigger: the span of the keyword "trigger"; parts [comments, events, conditions, actions].
    // - TriggerMap: the span of "etg"; parts [categories, variables, predefined initial values,
    //   triggers].
    // A block (one of the lists) has the span of its keyword, or none, and one part per entry,
    // comments included.
    struct SourceSpanTree {
        SourceSpan sourceSpan;
        std::vector<SourceSpanTree> parts;

        // The tree of the part, or an empty tree when there is none: a tree built in code has no
        // positions, and the checker reports position 0 for it.
        const SourceSpanTree& part(std::size_t index) const;

        bool operator==(const SourceSpanTree&) const = default;
    };

    inline const SourceSpanTree& SourceSpanTree::part(std::size_t index) const {
        static const SourceSpanTree noPositions;
        if (index < this->parts.size()) {
            return this->parts.at(index);
        }
        return noPositions;
    }
}
