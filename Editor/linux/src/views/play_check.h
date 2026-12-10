#pragma once

#include "model/editor_model.h"
#include "views/main_window.h"

#include <gtkmm/application.h>

#include <chrono>
#include <cstdint>
#include <string>

namespace end_editor::client {

    // `--play-check <zh> <base> <map path> <out.txt>`: opens the map and presses Play as a user does, with the game app
    // the editor has (in the Flatpak: the END Flatpak on the host), waits until the game runs or has run, and writes
    // what the core started and the start of the game's output. Exit code 0 when the game was started and wrote output.
    class PlayCheck {
      public:
        PlayCheck(EditorModel& editorModel,
                  MainWindow& mainWindow,
                  Glib::RefPtr<Gtk::Application> application,
                  std::string mapPath,
                  std::string output);

        void start();

        int exitCode = 1;

      private:
        bool tick();

        void finish(const std::string& verdict);

        EditorModel& editorModel;
        MainWindow& mainWindow;
        Glib::RefPtr<Gtk::Application> application;
        std::string mapPath;
        std::string output;
        bool mapRequested = false;
        bool played = false;
        std::int64_t runsBefore = 0;
        std::chrono::steady_clock::time_point started;
        std::chrono::steady_clock::time_point playedAt;
    };
}
