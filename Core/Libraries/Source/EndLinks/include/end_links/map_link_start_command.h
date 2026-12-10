#pragma once

#include "end_links/game_start.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_links {

    // The command that opens endrts:// links (Windows' HKCU\Software\Classes\endrts\shell\open\command). A link that
    // starts the game must start it the way the player starts it, or it runs with other settings: a launcher (a .cmd,
    // a shortcut, the END Editor's way) may choose the user data folder (Options.ini, maps, saves) and the game's data
    // with variables or arguments, and a bare "<exe>" "%1" lost them (the owner's 2560x1440 game opened by a link read
    // an old Options.ini of the Documents folder, 1920x1440, and showed 4:3 with black bars).
    //
    // So the game writes the command on each start of a player's game, with the folders that start used, as
    // arguments: the variables become -userDataDir, -assetPath and -generalsAssetPath (the game turns them back into
    // the variables, CommandLine.cpp), and the start's own settings (display, mod, server, -nologo, -quickstart, ...)
    // are kept. A start with any other argument is a tool's or a test's (-testMap from the END Editor, -replay,
    // -headless, -noaudio, ...): it does not write the command, or every test run would point links at its throwaway
    // folder (the game writes the bare command then only when there is none yet, as before).
    class MapLinkStartCommand {
      public:
        // The variables a launcher chooses folders with, the ones arguments() reads.
        std::vector<std::string_view> environmentVariables() const;

        // The arguments a start by a link gets (before the link itself), or nothing when gameStart is not a player's
        // start and the command must stay as it is. A link among the start's arguments is left out.
        std::optional<std::vector<std::string>> arguments(const GameStart& gameStart) const;

        // "<executable>" <arguments> "%1", each quoted as the C runtime reads a command line back.
        std::string windowsCommand(std::string_view executable, const std::vector<std::string>& arguments) const;

        // One argument as the C runtime (CommandLineToArgvW) reads it back: as it is when it has no space, tab or
        // quote, else in quotes with the backslashes before a quote and at the end doubled.
        std::string windowsQuoted(std::string_view argument) const;
    };

}
