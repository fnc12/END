#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"
#include "views/object_picker.h"
#include "views/segmented_choice.h"
#include "views/texture_palette.h"

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/label.h>

#include <functional>
#include <string>
#include <string_view>

namespace end_editor::client {

    // The placement tool (object, waypoint, road, bridge, polygon trigger, water, heights, textures) with what it
    // places; undo, redo, Save As and the core's note. Two rows like the macOS bar: the tools with the note,
    // then the tool's options with the actions. Every control sends a command; the core keeps the settings.
    class PlacementBar : public Gtk::Box {
      public:
        PlacementBar(EditorModel& editorModel, std::function<void()> saveAs);

        ~PlacementBar() override;

        void refresh(const ChangeSet& changeSet);

        // A press on the map: the pop-ups close.
        void pressedElsewhere();

        SegmentedChoice& tools();

        ObjectPicker& picker();

        TexturePalette& palette();

        // How many times the tool's options were built.
        int optionBuilds = 0;

      private:
        void buildToolOptions();

        void buildHeightToolOptions();

        void buildTextureToolOptions();

        void help(std::string_view key);

        void helpOfPolygonTerm(std::string_view term);

        void label(std::string_view text);

        void hint(std::string_view text);

        // Where a widget of the bar is, in the bar (what its pop-ups point to).
        Gdk::Rectangle boundsOf(Gtk::Widget& widget);

        // The settings the options show: another one builds them again.
        std::string optionsKey() const;

        EditorModel& editorModel;
        Gtk::Box toolRow{Gtk::Orientation::HORIZONTAL, 8};
        SegmentedChoice toolChoice;
        Gtk::Label note;
        Gtk::Box actions{Gtk::Orientation::HORIZONTAL, 4};
        Gtk::Button undoButton{"Undo"};
        Gtk::Button redoButton{"Redo"};
        Gtk::Button saveAsButton{"Save As…"};
        Gtk::Label edited{"Edited"};
        Gtk::Box options{Gtk::Orientation::HORIZONTAL, 4};
        // The second row: the tool's options, then undo, redo and Save As at its end (like the macOS bar), so the window
        // can be as narrow as the other clients' (1024 points).
        Gtk::Box optionsRow{Gtk::Orientation::HORIZONTAL, 8};
        ObjectPicker objectPicker;
        TexturePalette texturePalette;
        Gtk::Button* templateButton = nullptr;
        Gtk::Button* textureButton = nullptr;
        std::string builtOptions;
        std::string shownTool;
    };
}
