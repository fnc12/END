#pragma once

// The function table (END-TRIGGERS-DESIGN.md, 11): what WC3's TriggerData.txt and
// TriggerStrings.txt are together, compiled into the library. The predefined variables (8) are in
// the same table. The engine pairs each entry with its implementation by FunctionId (a later
// phase); the editor reads the table from here.

#include "function_entry.h"
#include "function_id.h"
#include "predefined_variable_entry.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace etg {

    class FunctionTable {
      public:
        constexpr FunctionTable(std::span<const FunctionEntry> functionEntries,
                                std::span<const PredefinedVariableEntry> predefinedVariableEntries) :
            functionEntries(functionEntries), predefinedVariableEntries(predefinedVariableEntries) {}

        // FunctionId = the index.
        std::span<const FunctionEntry> functions() const;

        std::span<const PredefinedVariableEntry> predefinedVariables() const;

        // The function of the id; throws std::out_of_range for an id the table does not have.
        const FunctionEntry& at(FunctionId functionId) const;

        std::optional<FunctionId> findFunction(std::string_view id) const;

        // Null when the table has no such variable.
        const PredefinedVariableEntry* findPredefinedVariable(std::string_view name) const;

        // The predefined variable of that index; throws std::out_of_range for one the table does not
        // have.
        const PredefinedVariableEntry& predefinedVariableAt(std::size_t predefinedVariableIndex) const;

      private:
        std::span<const FunctionEntry> functionEntries;
        std::span<const PredefinedVariableEntry> predefinedVariableEntries;
    };

    // The built-in table: the first map's set (Strait of Hormuz, END-TRIGGERS-DESIGN.md 13).
    const FunctionTable& builtInFunctionTable();
}
