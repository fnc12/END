#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"
#include "views/map_object_panel.h"
#include "views/model_preview.h"
#include "views/object_list_item.h"

#include <giomm/liststore.h>
#include <gtkmm/box.h>
#include <gtkmm/columnview.h>
#include <gtkmm/filter.h>
#include <gtkmm/sorter.h>
#include <gtkmm/filterlistmodel.h>
#include <gtkmm/label.h>
#include <gtkmm/listbox.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/searchentry.h>
#include <gtkmm/singleselection.h>
#include <gtkmm/sortlistmodel.h>
#include <gtkmm/window.h>

#include <deque>
#include <functional>
#include <optional>
#include <string>

namespace end_editor::client {

    // The Objects mode: the sides on the left ("All objects", "This map: <map>", each side), the object table with
    // search (name, model or KindOf) and sortable columns, the selected object's model preview, what the open map
    // makes of it (MapObjectPanel) and its definition. The map's own objects are purple.
    class ObjectsScreen : public Gtk::Box {
      public:
        ObjectsScreen(EditorModel& editorModel, Gtk::Window& window);

        void refresh(const ChangeSet& changeSet);

        // Selects an object of the table by name (the search is cleared first when it hides it); false when there is
        // none.
        bool select(std::string_view name);

        // The selected object, nothing when none is.
        std::optional<ObjectRow> selected() const;

        ModelPreview& preview();

        MapObjectPanel& mapObjectPanel();

        Gtk::SearchEntry& search();

        // Whether an object passes the side and the search (the table's filter).
        bool showsRow(const ObjectRow& objectRow) const;

        Gtk::ListBox& sides();

      private:
        void fillSides();

        void fillTable();

        void showSelected();

        void addColumn(const char* title, std::function<std::string(const ObjectRow&)> text, int width, bool numeric);

        // Scrolls the table to a row (gtkmm 4.10 has no ColumnView::scroll_to): by the rows' average height.
        void scrollTo(guint position);

        EditorModel& editorModel;
        Gtk::ScrolledWindow sidesScroll;
        Gtk::ListBox sideList;
        Gtk::Box center{Gtk::Orientation::VERTICAL, 6};
        Gtk::SearchEntry searchEntry;
        Gtk::ScrolledWindow tableScroll;
        Gtk::ColumnView table;
        Glib::RefPtr<Gio::ListStore<ObjectListItem>> store;
        // gtkmm 4.10 (Ubuntu 24.04) has no CustomFilter or CustomSorter: GTK's own, wrapped. Their callbacks reach these.
        Glib::RefPtr<Gtk::Filter> filter;
        std::deque<std::function<int(const ObjectRow&, const ObjectRow&)>> comparers;
        Glib::RefPtr<Gtk::FilterListModel> filtered;
        Glib::RefPtr<Gtk::SortListModel> sorted;
        Glib::RefPtr<Gtk::SingleSelection> selection;
        Gtk::Box right{Gtk::Orientation::VERTICAL, 6};
        ModelPreview modelPreview;
        Gtk::ScrolledWindow detailsScroll;
        Gtk::Box details{Gtk::Orientation::VERTICAL, 4};
        Gtk::Label title;
        MapObjectPanel panel;
        Gtk::Box definition{Gtk::Orientation::VERTICAL, 4};
        Gtk::Label note;
        // The side shown: nothing all objects, "\x01map" the open map's own objects, else a Side.
        std::optional<std::string> side;
        std::string shownDetails;
        bool fillingSides = false;
    };
}
