#pragma once

#include "end_triggers/action.h"
#include "end_triggers/condition.h"
#include "end_triggers/event.h"
#include "end_triggers/expression.h"
#include "end_triggers/function_table.h"

#include <string>
#include <vector>

namespace end_editor {

    // The "?" help of a line (map_trigger_lines.help): the help of every engine term the line uses
    // (object.did_die, KindOf, ObjectStatus, DeathType, the kill scored; FunctionEntry::help), in the
    // order they are written, each once, as "<function id>: <help>" paragraphs. "" for a line without
    // one. An if's line is its condition: the actions inside it are lines of their own.
    class EngineTermHelp {
      public:
        explicit EngineTermHelp(const etg::FunctionTable& functionTable);

        std::string of(const etg::Event& event) const;

        std::string of(const etg::Condition& condition) const;

        std::string of(const etg::Action& action) const;

      private:
        void collect(const etg::Call& call, std::vector<etg::FunctionId>& functionIds) const;

        void collect(const etg::Expression& expression, std::vector<etg::FunctionId>& functionIds) const;

        std::string join(const std::vector<etg::FunctionId>& functionIds) const;

        const etg::FunctionTable& functionTable;
    };
}
