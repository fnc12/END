#include "end_triggers/printer.h"

#include "canonical_writer.h"

namespace etg {

    Printer::Printer(const FunctionTable& functionTable) : functionTable(functionTable) {}

    std::string Printer::print(const TriggerMap& triggerMap) const {
        std::string out;
        CanonicalWriter(out, this->functionTable).write(triggerMap);
        return out;
    }

    std::string Printer::print(const Trigger& trigger) const {
        std::string out;
        CanonicalWriter(out, this->functionTable).write(trigger);
        return out;
    }

    std::string Printer::print(const Expression& expression) const {
        std::string out;
        CanonicalWriter(out, this->functionTable).write(expression);
        return out;
    }

    std::string Printer::print(const Call& call) const {
        std::string out;
        CanonicalWriter(out, this->functionTable).write(call);
        return out;
    }

    std::string Printer::print(const VariableReference& variableReference) const {
        std::string out;
        CanonicalWriter(out, this->functionTable).write(variableReference);
        return out;
    }

    std::string Printer::print(const Comment& comment) const {
        std::string out;
        CanonicalWriter(out, this->functionTable).write(comment);
        return out;
    }
}
