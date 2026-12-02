#pragma once

#include "end_triggers/run_nesting.h"

namespace etg {

    // One run in progress: the nesting is one deeper while it lives (also when the run ends with an
    // exception).
    class NestedRun {
      public:
        explicit NestedRun(RunNesting& runNesting);

        ~NestedRun();

        NestedRun(const NestedRun&) = delete;

        NestedRun& operator=(const NestedRun&) = delete;

      private:
        RunNesting& runNesting;
    };
}
