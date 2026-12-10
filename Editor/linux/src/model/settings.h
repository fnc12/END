#pragma once

#include <filesystem>
#include <string>

namespace end_editor::client {

    // What the client remembers between launches ($XDG_CONFIG_HOME/END Editor/settings.ini).
    class Settings {
      public:
        std::string lastGameDirectory;
        std::string baseGameDirectory;
        // "Maps" or "Objects".
        std::string mode = "Maps";
        int windowWidth = 1400;
        int windowHeight = 900;

        // The file it is kept in; another one for checks that must not touch the user's settings.
        explicit Settings(std::filesystem::path file);

        // Reads the file; a missing or damaged one leaves the defaults.
        void load();

        void save() const;

        // The user's settings file.
        static std::filesystem::path defaultFile();

      private:
        std::filesystem::path file;
    };
}
