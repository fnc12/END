#include "end_triggers/compiler.h"

#include "compile_pass.h"

namespace etg {

    Compiler::Compiler(const FunctionTable& functionTable) : functionTable(functionTable) {}

    Program Compiler::compile(const TriggerMap& triggerMap) const {
        return CompilePass(triggerMap, this->functionTable).run();
    }
}
