/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/CommandLineParser.h"

#include "Common/CommandLineArguments.h"
#include "Common/CommandLineFlags.h"

#include <format>
#include <ostream>
#include <string>

CommandLineParser::CommandLineParser(std::span<char* const> arguments,
                                     BoolVector& parsedArguments,
                                     std::ostream& errorStream) :
    arguments(arguments), parsedArguments(parsedArguments), errorStream(errorStream) {}

void CommandLineParser::parse(std::initializer_list<std::reference_wrapper<CommandLineFlags>> flagGroups) {
    const int argumentCount = static_cast<int>(this->arguments.size());

    // Preserve arguments recorded by the earlier parsing phase.
    this->parsedArguments.resize(argumentCount, FALSE);

#ifdef DEBUG_LOGGING
    DEBUG_LOG(("Command-line args:"));
    int debugFlags = DebugGetFlags();
    DebugSetFlags(debugFlags & ~DEBUG_FLAG_PREPEND_TIME);  // turn off timestamps
    for (const char* argument: this->arguments) {
        DEBUG_LOG((" %s", argument));
    }
    DEBUG_LOG_RAW(("\n"));
    DebugSetFlags(debugFlags);  // turn timestamps back on iff they were on before
#endif  // DEBUG_LOGGING

    // Match complete option names without case sensitivity. Each handler reads
    // the arguments it consumes after the option.
    for (int consumedCount = 1, argumentIndex = 0; argumentIndex < argumentCount; argumentIndex += consumedCount) {
        consumedCount = 1;
        // Skip when already parsed by another pass.
        if (this->parsedArguments.at(argumentIndex)) {
            continue;
        }

        // Accept GNU-style "--flag" aliases for existing "-flag" command line options.
        const char* flag = this->arguments[argumentIndex];
        if (flag != nullptr && flag[0] == '-' && flag[1] == '-') {
            flag += 1;
        }

        for (CommandLineFlags& flagGroup: flagGroups) {
            CommandLineArguments flagArguments(this->arguments, argumentIndex);
            if (!flagGroup.parse(flag, flagArguments)) {
                continue;
            }

            consumedCount = static_cast<int>(flagArguments.consumedCount());
            for (const std::string& error: flagArguments.errors()) {
                this->errorStream << std::format("COMMAND_LINE error: {}\n", error);
            }
            for (int offset = 0; offset < consumedCount && argumentIndex + offset < argumentCount; ++offset) {
                this->parsedArguments.at(argumentIndex + offset) = TRUE;
            }
            break;
        }
    }
}
