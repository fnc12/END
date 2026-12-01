#include "end_triggers/checker.h"

#include "check_pass.h"

namespace etg {

    std::vector<Error> Checker::check(const Spanned<TriggerMap>& spannedTriggerMap,
                                      const CheckOptions& checkOptions) const {
        return CheckPass(spannedTriggerMap.node, spannedTriggerMap.sourceSpanTree, checkOptions).run();
    }

    std::vector<Error> Checker::check(const TriggerMap& triggerMap, const CheckOptions& checkOptions) const {
        const SourceSpanTree noPositions;
        return CheckPass(triggerMap, noPositions, checkOptions).run();
    }
}
