#pragma once

#include "model/editor_model.h"
#include "views/button_choice_dialog.h"
#include "views/name_prompt.h"
#include "views/object_choice_dialog.h"

#include <gtkmm/box.h>
#include <gtkmm/window.h>

#include <array>
#include <optional>
#include <string>
#include <string_view>

namespace end_editor::client {

    // The Objects mode's "This map" section for the selected object: what the open map makes of it (its map.ini,
    // README "Map objects"). Every change is a mapobj.* command; the store's objects row, command_sets, layer_weapons
    // and layer_notes say what it is now; what this map changes is purple. Without a map, or for a game object, the
    // game's values read-only. The client decides nothing.
    class MapObjectPanel : public Gtk::Box {
      public:
        MapObjectPanel(EditorModel& editorModel, Gtk::Window& window);

        // Builds the section for an object.
        void build(const ObjectRow& objectRow);

        // The map's map.ini as it will be written, with the notes about the file (shown with a map open).
        Gtk::Widget& fileView();

        // The dialogs it opened, for the checks (nothing when none is open).
        NamePrompt* namePrompt();

        ObjectChoiceDialog* objectChoice();

        ButtonChoiceDialog* buttonChoice();

      private:
        void header(std::string_view text, bool changed = false);

        void field(std::string_view label, Gtk::Widget& widget, bool changed = false);

        void wrapped(std::string_view text, std::string_view cssClass = "dim-label");

        void gameValues(const ObjectRow& objectRow);

        Gtk::Widget& commandGrid(const ObjectRow& objectRow, bool readOnly);

        Gtk::Widget& tintEditor(const ObjectRow& objectRow);

        Gtk::Widget&
        numberField(std::string_view value, std::function<void(double)> commit, std::string_view name, int width = 9);

        void askName(std::string_view title,
                     std::string_view question,
                     std::string_view value,
                     NamePrompt::Accepted accepted);

        void askObject(std::string_view title, bool withButtons, ObjectChoiceDialog::Chosen chosen);

        void askButton(std::string_view title, ButtonChoiceDialog::Chosen chosen);

        EditorModel& editorModel;
        Gtk::Window& window;
        std::optional<NamePrompt> namePromptDialog;
        std::optional<ObjectChoiceDialog> objectChoiceDialog;
        std::optional<ButtonChoiceDialog> buttonChoiceDialog;
    };
}
