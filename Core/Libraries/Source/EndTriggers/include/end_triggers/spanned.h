#pragma once

#include "source_span_tree.h"

namespace etg {

    // A node of the document together with where its text was: what the parser returns. A
    // position is not part of a node (two trees are equal when they say the same, wherever they
    // were written), so it lives beside the node. Two Spanned are equal when the nodes and the
    // positions are; compare spanned.node to leave the positions out.
    template<class T>
    struct Spanned {
        SourceSpanTree sourceSpanTree;
        T node;

        bool operator==(const Spanned&) const = default;
    };
}
