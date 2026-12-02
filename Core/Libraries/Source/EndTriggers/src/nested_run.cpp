#include "nested_run.h"

namespace etg {

    NestedRun::NestedRun(RunNesting& runNesting) : runNesting(runNesting) {
        ++this->runNesting.depth;
    }

    NestedRun::~NestedRun() {
        --this->runNesting.depth;
    }
}
