#pragma once

#include "views/trigger_text_highlighter.h"

#include "model/change_set.h"
#include "model/editor_model.h"
#include "model/map_trigger_line.h"
#include "views/argument_dialog.h"
#include "views/new_line_dialog.h"
#include "views/trigger_name_dialog.h"
#include "views/variables_dialog.h"

#include <gtkmm/box.h>
#include <gtkmm/label.h>
#include <gtkmm/listbox.h>
#include <gtkmm/paned.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/textview.h>

#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>

namespace end_editor::client {

    // The open map's END triggers, Warcraft III style (END-TRIGGERS-DESIGN.md 12.1, the other clients' Triggers pane):
    // the tree of categories and triggers in their run order on the left; the selected trigger on the right: its name,
    // category, run order, flags and comment, its events, conditions and actions as phrases with the arguments as links
    // (a click opens the argument dialog), lines dragged by their handle (≡) onto another row, turned off and on,
    // written again, deleted; a text view with Apply and the errors at their line and column; the variables dialog; the
    // last test play's runtime errors. Purple: what differs from its default. Every engine term has a "?" with the
    // core's help. The core decides (triggers.* commands); this pane draws the store.
    class TriggersPanel : public Gtk::Paned {
      public:
        explicit TriggersPanel(EditorModel& editorModel);

        void refresh();

        // The trigger shown on the right ("" none).
        const std::string& selectedTrigger() const;

        void select(std::string_view triggerName);

        // Lines or text.
        void showText(bool text);

        Gtk::ListBox& tree();

        // A category of the tree folded (its triggers hidden) or unfolded, as a click on its row does.
        void toggleCategory(std::string_view categoryName);

        bool categoryCollapsed(std::string_view categoryName) const;

        // The dialogs it opened and still shows, for the checks (nothing when none is shown).
        ArgumentDialog* argumentDialogShown();

        NewLineDialog* newLineDialogShown();

        VariablesDialog* variablesDialogShown();

      private:
        const MapTriggerRow* selected() const;

        void fillTree();

        void fillRunErrors();

        void fillDetail();

        void fillLines(const MapTriggerRow& trigger);

        void fillText(const MapTriggerRow& trigger);

        Gtk::Widget& lineRow(const MapTriggerRow& trigger, const MapTriggerLine& line);

        Gtk::Window& window();

        template<class Dialog, class... Arguments>
        void open(std::optional<Dialog>& dialog, Arguments&&... arguments) {
            // One of a kind at a time; a closed one is only hidden until the next one replaces it.
            dialog.reset();
            dialog.emplace(std::forward<Arguments>(arguments)...);
            dialog->set_hide_on_close(true);
            dialog->present();
        }

        EditorModel& editorModel;
        Gtk::Box left{Gtk::Orientation::VERTICAL, 6};
        Gtk::Label counts;
        Gtk::Box runErrors{Gtk::Orientation::VERTICAL, 2};
        Gtk::ScrolledWindow treeScroll;
        Gtk::ListBox rows;
        Gtk::ScrolledWindow detailScroll;
        Gtk::Box detail{Gtk::Orientation::VERTICAL, 6};
        std::string selectedName;
        // The tree's folded categories (kept while the editor runs, by name).
        std::set<std::string, std::less<>> collapsedCategories;
        bool textShown = false;
        // The text view's draft: what was typed, of which trigger and text, on which map; the Apply answered.
        std::string draft;
        std::string draftOf;
        std::string draftMap;
        std::int64_t appliedSerial = -1;
        Gtk::TextView* textView = nullptr;
        // Colors the text view by the core's tokens.
        std::optional<TriggerTextHighlighter> highlighter;
        // The line a click on a test play error (or on the line) chose: marked.
        std::string focusedLine;
        bool filling = false;
        std::optional<TriggerNameDialog> nameDialog;
        std::optional<NewLineDialog> newLineDialog;
        std::optional<ArgumentDialog> argumentDialog;
        std::optional<VariablesDialog> variablesDialog;
    };
}
