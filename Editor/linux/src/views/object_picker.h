#pragma once

#include "model/editor_model.h"

#include <gtkmm/box.h>
#include <gtkmm/filterlistmodel.h>
#include <gtkmm/listview.h>
#include <gtkmm/popover.h>
#include <gtkmm/searchentry.h>
#include <gtkmm/singleselection.h>
#include <gtkmm/stringfilter.h>
#include <gtkmm/stringlist.h>
#include <gtkmm/stringobject.h>

#include <cstddef>

namespace end_editor::client {

    // The object picker: the object templates with search (name or side), opened while the store says so (a right
    // click with no object chosen, or placement.pick). Choosing one sends placement.template; closing it sends
    // placement.cancel.
    class ObjectPicker : public Gtk::Popover {
      public:
        explicit ObjectPicker(EditorModel& editorModel);

        // Fills the list again when the templates changed.
        void fill();

        // Opens or closes it as the store says.
        void showOpen(bool open);

        Gtk::SearchEntry& searchEntry();

        // How many templates the list shows (after the search).
        guint shownCount() const;

        // Chooses the template the list shows at a position (a click on its row, Enter in the search: the first).
        void choose(guint position);

      private:
        EditorModel& editorModel;
        Gtk::Box box{Gtk::Orientation::VERTICAL, 6};
        Gtk::SearchEntry search;
        Glib::RefPtr<Gtk::StringList> names;
        Glib::RefPtr<Gtk::StringFilter> filter;
        Glib::RefPtr<Gtk::FilterListModel> filtered;
        Glib::RefPtr<Gtk::SingleSelection> selection;
        Gtk::ListView list;
        std::size_t filledCount = std::size_t(-1);
        bool closing = false;
    };
}
