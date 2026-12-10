#pragma once

#include "model/editor_model.h"
#include "views/main_window.h"
#include "views/ui_check_step.h"

#include <glibmm/main.h>
#include <gtkmm/application.h>

#include <chrono>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace end_editor::client {

    // `--ui-check <zh> <base> <map path> <out.txt>`: walks the editor's features in the real window the way a user
    // does: the controls are clicked and toggled (their own signals), the map view gets presses, drags and right
    // clicks at the view points where the objects and the ground show, the menu's actions are activated. Each check
    // waits for what the store and the view must show. The other clients' --ui-check, for a machine nobody watches
    // (the container's Xvfb). Writes one line per check ("ok" or "FAIL"); the exit code is the number of failures.
    class UiCheck {
      public:
        UiCheck(EditorModel& editorModel,
                MainWindow& mainWindow,
                Glib::RefPtr<Gtk::Application> application,
                std::string mapPath,
                std::string output);

        void start();

        int failures = 0;

      private:
        void build();

        bool tick();

        void add(std::string name,
                 std::function<void()> act,
                 std::function<bool()> done,
                 int timeoutMilliseconds = 30000,
                 std::function<std::string()> detail = {});

        void report(bool passed, const std::string& line);

        glm::vec2 viewPointOf(glm::vec3 world);

        glm::vec2 viewCenter();

        void stroke(glm::vec2 from, glm::vec2 to);

        // A widget of the window by its name (what the views set_name), nothing when there is none.
        Gtk::Widget* find(Gtk::Widget& root, std::string_view name);

        // The first widget whose name starts with the text.
        Gtk::Widget* findStarting(Gtk::Widget& root, std::string_view start);

        const MapObjectRow* object(std::int64_t id) const;

        // A button's click as its own signal (also one in a closed menu, which is not drawn).
        void click(Gtk::Widget* widget);

        // A trigger's text, "" when the map has no trigger of that name.
        std::string triggerText(std::string_view name) const;

        // The open map's own object of that name, nothing when there is none.
        const ObjectRow* objectRow(std::string_view name) const;

        EditorModel& editorModel;
        MainWindow& mainWindow;
        Glib::RefPtr<Gtk::Application> application;
        std::string mapPath;
        std::ofstream output;
        std::vector<UiCheckStep> steps;
        std::size_t current = 0;
        bool acted = false;
        std::chrono::steady_clock::time_point stepStarted;
        // What earlier steps found, for the later ones.
        std::int64_t startObject = 0;
        glm::vec3 startPosition{0, 0, 0};
        int undoBefore = 0;
        float groundBefore = 0;
        glm::vec2 strokePoint{0, 0};
        glm::vec2 strokeGround{0, 0};
        std::size_t objectCount = 0;
        std::string chosenTexture;
        std::int64_t playRuns = 0;
        std::string fakeGame;
        std::string savedName = "LinuxUiCheck";
        std::int64_t noteSerial = 0;
        std::size_t treeRows = 0;
        std::string slotsBefore;
    };
}
