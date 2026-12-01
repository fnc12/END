#include "end_triggers/checker.h"

#include "check_pass.h"

namespace etg {

    std::vector<Error> Checker::check(const TriggerMap& triggerMap, const CheckOptions& checkOptions) const {
        return CheckPass(triggerMap, checkOptions).run();
    }
}
