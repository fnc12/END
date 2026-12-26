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
    const int argc = static_cast<int>(this->arguments.size());
    char* const* argv = this->arguments.data();

    // Preserve arguments recorded by the earlier parsing phase.
    this->parsedArguments.resize(argc, FALSE);

#ifdef DEBUG_LOGGING
    DEBUG_LOG(("Command-line args:"));
    int debugFlags = DebugGetFlags();
    DebugSetFlags(debugFlags & ~DEBUG_FLAG_PREPEND_TIME);  // turn off timestamps
    for (int debugArg = 0; debugArg < argc; ++debugArg) {
        DEBUG_LOG((" %s", argv[debugArg]));
    }
    DEBUG_LOG_RAW(("\n"));
    DebugSetFlags(debugFlags);  // turn timestamps back on iff they were on before
#endif  // DEBUG_LOGGING

    // Match complete option names without case sensitivity. Each handler reads
    // the arguments it consumes after the option.
    for (int parsedArgCount, arg = 0; arg < argc; arg += parsedArgCount) {
        parsedArgCount = 1;
        // Skip when already parsed by another pass.
        // .at() instead of [] (the vector holds argc entries).
        if (this->parsedArguments.at(arg)) {
            continue;
        }

        // Accept GNU-style "--flag" aliases for existing "-flag" command line options.
        const char* normalizedArg = argv[arg];
        if (normalizedArg != nullptr && normalizedArg[0] == '-' && normalizedArg[1] == '-') {
            normalizedArg += 1;
        }

        for (CommandLineFlags& flags: flagGroups) {
            CommandLineArguments arguments(this->arguments, arg);
            if (!flags.parse(normalizedArg, arguments)) {
                continue;
            }

            parsedArgCount = static_cast<int>(arguments.consumedCount());
            for (const std::string& error: arguments.errors()) {
                this->errorStream << std::format("COMMAND_LINE error: {}\n", error);
            }
            for (int i = 0; i < parsedArgCount && arg + i < argc; ++i) {
                this->parsedArguments.at(arg + i) = TRUE;
            }
            break;
        }
    }
}
