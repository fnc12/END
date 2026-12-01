#pragma once

#include "source_span.h"

namespace etg {

    // A node of the document together with where its text was. A position is not part of a node
    // (the node holds only what it means), so every child that is written somewhere in the text is
    // a Spanned of its node: an operand, an argument, a key, a line of a block, an item of the set.
    // == compares everything, the positions of this node and of every node below included;
    // compareNodes leaves all the positions out: whether two trees say the same, wherever they
    // were written. A tree built in code has empty spans.
    template<class T>
    struct Spanned {
        SourceSpan sourceSpan;
        T node;

        bool operator==(const Spanned&) const = default;

        // Defined in node_comparator.h, with the comparison of every kind of node.
        bool compareNodes(const Spanned& spanned) const;
    };
}
