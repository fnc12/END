#include "line_printer.h"

#include "overloaded.h"

#include "end_triggers/printer.h"

namespace end_editor {

    LinePrinter::LinePrinter(const etg::FunctionTable& functionTable) : functionTable(functionTable) {}

    std::string LinePrinter::print(const etg::Event& event) const {
        return etg::Printer(this->functionTable).print(event.call);
    }

    std::string LinePrinter::print(const etg::Condition& condition) const {
        return etg::Printer(this->functionTable).print(condition.expression);
    }

    std::string LinePrinter::print(const etg::Action& action) const {
        const etg::Printer printer(this->functionTable);
        return std::visit(Overloaded{[&](const etg::Call& call) {
                                         return printer.print(call);
                                     },
                                     [&](const etg::SetVariable& setVariable) {
                                         return "set " + printer.print(setVariable.variableReference.node) + " = " +
                                                printer.print(setVariable.expression.node);
                                     },
                                     [&](const etg::IfThenElse& ifThenElse) {
                                         return "if " + printer.print(ifThenElse.conditionExpression.node);
                                     },
                                     [&](const etg::Comment& comment) {
                                         return printer.print(comment);
                                     }},
                          action.node);
    }

    std::string LinePrinter::print(const etg::Comment& comment) const {
        return etg::Printer(this->functionTable).print(comment);
    }

    std::string LinePrinter::print(const TriggerLine& triggerLine) const {
        return std::visit(
            [this](const auto& node) {
                return this->print(node);
            },
            triggerLine.node);
    }
}
