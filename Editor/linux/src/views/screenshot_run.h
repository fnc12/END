#pragma once

#include "model/editor_model.h"
#include "views/main_window.h"

#include <glibmm/main.h>
#include <gtkmm/application.h>

#include <array>
#include <chrono>
#include <optional>
#include <string>

namespace end_editor::client {

    // `--screenshot <zh> <base> <map path> <out.png>`: opens the game and the map in the real window, waits for the
    // map, every model and a drawn frame, then writes the whole window into the PNG and quits (exit code 0, else 1).
    // What the checks of a machine nobody watches use (the container's Xvfb).
    class ScreenshotRun {
      public:
        ScreenshotRun(EditorModel& editorModel,
                      MainWindow& mainWindow,
                      Glib::RefPtr<Gtk::Application> application,
                      std::string mapPath,
                      std::string output);

        // `--look <x> <y> <distance> <yaw°> <pitch°>`: the camera looks at that ground point instead of framing the map.
        std::optional<std::array<float, 5>> look;

        // `--pane <map|triggers|triggers-text|scripts>`: the pane shown; `--trigger <name>`: the trigger the Triggers
        // pane shows; `--script <name>`: the first script of that name selected in the scripts pane;
        // `--dialog <new-map|map-properties>`: that dialog opened, and the PNG is of its window.
        std::string pane = "map";
        std::string trigger;
        std::string script;
        std::string dialog;
        // `--object <name>`: the Objects mode with that object selected, its model in the preview.
        std::string object;

        void start();

        int exitCode = 1;

      private:
        bool tick();

        EditorModel& editorModel;
        MainWindow& mainWindow;
        Glib::RefPtr<Gtk::Application> application;
        std::string mapPath;
        std::string output;
        bool mapRequested = false;
        int framesAtReady = -1;
        // Ticks to wait after the pane or the dialog was set up (a hidden map view draws no frames).
        int settleTicks = 0;
        bool objectSelected = false;
        // Ticks the window failed to draw into the PNG in a row (it is drawn again and tried on the next tick).
        int failedShots = 0;
        std::chrono::steady_clock::time_point started;
    };
}
