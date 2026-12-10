#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"
#include "model/map_polygon_trigger.h"

#include <gtkmm/box.h>
#include <gtkmm/label.h>
#include <gtkmm/listbox.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/searchentry.h>

#include <cstdint>
#include <functional>
#include <optional>

namespace end_editor::client {

    // The open map's polygon triggers (the engine's PolygonTrigger: what scripts call a trigger area and END triggers
    // area("Name"), and the water areas and rivers), in the inspector column while the layer is shown: a search
    // field and the list (name, kind, points; purple when added or changed in this session), and the selected one's
    // name (Enter renames it), kind, the water and river flags, layer, id and points, Frame and Delete. Every engine
    // term has a "?" with the core's help. The core decides (polygon.* commands).
    class PolygonTriggerPanel : public Gtk::Box {
      public:
        using Frame = std::function<void(const MapPolygonTrigger&)>;

        PolygonTriggerPanel(EditorModel& editorModel, Frame frame);

        void refresh(const ChangeSet& changeSet);

        Gtk::ListBox& list();

      private:
        // With only the water areas drawn (the water tool): those, else every polygon trigger.
        bool waterOnly() const;

        void fillList();

        void buildDetail();

        Gtk::Widget& helpMark(std::string_view term);

        EditorModel& editorModel;
        Frame frame;
        Gtk::Box title{Gtk::Orientation::HORIZONTAL, 6};
        Gtk::Label header;
        Gtk::Box help{Gtk::Orientation::HORIZONTAL, 0};
        Gtk::Label count;
        Gtk::SearchEntry search;
        Gtk::ScrolledWindow listScroll;
        Gtk::ListBox rows;
        Gtk::Box detail{Gtk::Orientation::VERTICAL, 4};
        bool filling = false;
        std::int64_t shownRevision = -2;
        std::optional<std::int64_t> shownSelected = -2;
        int shownPoint = -2;
        std::size_t termCount = std::size_t(-1);
        bool shownWaterOnly = false;
    };
}
