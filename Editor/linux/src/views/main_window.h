#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"
#include "views/map_properties_dialog.h"
#include "views/map_screen.h"
#include "views/new_map_dialog.h"
#include "views/objects_screen.h"
#include "views/play_settings_view.h"
#include "views/save_map_dialog.h"
#include "views/segmented_choice.h"

#include <gtkmm/applicationwindow.h>
#include <gtkmm/button.h>
#include <gtkmm/headerbar.h>
#include <gtkmm/label.h>
#include <gtkmm/menubutton.h>
#include <gtkmm/popover.h>
#include <gtkmm/stack.h>

#include <optional>
#include <string>

namespace end_editor::client {

    // The window: the header bar (the menu, the mode, the status, Play and its settings) and the Objects or Maps
    // screen. The menu's items are the window's actions with the other clients' shortcuts (Ctrl for ⌘).
    class MainWindow : public Gtk::ApplicationWindow {
      public:
        explicit MainWindow(EditorModel& editorModel);

        ~MainWindow() override;

        void setMode(std::string_view mode);

        const std::string& mode() const;

        MapScreen& mapScreen();

        ObjectsScreen& objectsScreen();

        // The shortcuts of the window's actions, for the application.
        static std::vector<std::pair<std::string, std::vector<Glib::ustring>>> accelerators();

        void chooseGameFolder();

        // A first start without the game found: the same folder picker, asking where Zero Hour is.
        void askForGameFolder();

        void chooseBaseGameFolder();

        void chooseMapFile();

        // Ctrl+S: over the END map it was saved to or opened from, else Save As.
        void saveMap();

        void saveMapAs();

        void saveToOtherLocation();

        SaveMapDialog* saveDialog();

        // File > New Map… (Ctrl+N), once a game is open; the window shows the new map in the Maps mode.
        void showNewMap();

        // Map > Map Properties…: the map's name in the map list and its strings (not modal).
        void showMapProperties();

        NewMapDialog* newMapDialog();

        MapPropertiesDialog* mapPropertiesDialog();

      private:
        void chooseGameFolderWithTitle(const Glib::ustring& title);

        void refresh(const ChangeSet& changeSet);

        void addActions();

        EditorModel& editorModel;
        Gtk::HeaderBar header;
        Gtk::MenuButton menu;
        SegmentedChoice modeChoice;
        Gtk::Label status;
        Gtk::Button play{"▶ Play"};
        Gtk::MenuButton playSettings;
        Gtk::Popover playSettingsPopover;
        PlaySettingsView playSettingsView;
        Gtk::Stack content;
        ObjectsScreen objects;
        MapScreen maps;
        std::optional<SaveMapDialog> saveSheet;
        std::optional<NewMapDialog> newMapSheet;
        std::optional<MapPropertiesDialog> propertiesSheet;
        std::string currentMode = "Maps";
    };
}
