#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"
#include "views/inspector.h"
#include "views/map_view.h"
#include "views/placement_bar.h"
#include "views/polygon_trigger_panel.h"
#include "views/scripts_panel.h"
#include "views/segmented_choice.h"
#include "views/triggers_panel.h"

#include <gtkmm/box.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/label.h>
#include <gtkmm/listbox.h>
#include <gtkmm/overlay.h>
#include <gtkmm/paned.h>
#include <gtkmm/progressbar.h>
#include <gtkmm/scrolledwindow.h>
#include <gtkmm/searchentry.h>
#include <gtkmm/stack.h>

#include <functional>
#include <string>
#include <vector>

namespace end_editor::client {

    // The Maps mode: the map list with search on the left; the map (or its triggers or legacy scripts) with its
    // placement bar, display toggles and the selection's inspector on the right.
    class MapScreen : public Gtk::Paned {
      public:
        MapScreen(EditorModel& editorModel, std::function<void()> saveAs);

        void refresh(const ChangeSet& changeSet);

        MapView& mapView();

        PlacementBar& placementBar();

        Gtk::ListBox& mapList();

        Gtk::SearchEntry& search();

        // "map", "triggers" or "scripts".
        void setPane(std::string_view pane);

        // The center's stack: the panes the triggers and scripts views are added to.
        Gtk::Stack& panes();

        PolygonTriggerPanel& polygonTriggerPanel();

        // The view's switches (the checks toggle them as a user does).
        Gtk::CheckButton& polygonsSwitch();

        Gtk::CheckButton& passabilitySwitch();

        Inspector& inspectorView();

        ScriptsPanel& scriptsPanel();
        TriggersPanel& triggersPanel();

      private:
        void fillList();

        void showPane();

        // The side filter's drop-down: All sides, then the sides offered; it shows the store's side_shown.
        void refreshSideFilter();

        EditorModel& editorModel;
        Gtk::Box left{Gtk::Orientation::VERTICAL, 6};
        Gtk::SearchEntry searchEntry;
        // Why END's official maps are missing (no END next to the editor, no EndMaps.big next to the game Play starts).
        Gtk::Label endMapsNote;
        Gtk::ScrolledWindow listScroll;
        Gtk::ListBox list;
        Gtk::Paned rightPaned{Gtk::Orientation::HORIZONTAL};
        Gtk::Box center{Gtk::Orientation::VERTICAL, 0};
        Gtk::Box paneRow{Gtk::Orientation::HORIZONTAL, 8};
        SegmentedChoice paneChoice;
        Gtk::Label paneNote;
        Gtk::Stack stack;
        Gtk::Overlay mapOverlay;
        MapView view;
        Gtk::Box stateBox{Gtk::Orientation::VERTICAL, 8};
        Gtk::Label stateText;
        Gtk::ProgressBar loadingProgress;
        Gtk::Label loadingText;
        PlacementBar bar;
        Gtk::Box toggles{Gtk::Orientation::HORIZONTAL, 8};
        Gtk::CheckButton showModels{"Models"};
        Gtk::CheckButton showMarkers{"Markers"};
        Gtk::CheckButton showWater{"Water"};
        Gtk::CheckButton showPassability{"Passability"};
        Gtk::Box passabilityHelp{Gtk::Orientation::HORIZONTAL, 0};
        Gtk::CheckButton showPolygons{"Polygon triggers"};
        Gtk::Box polygonsHelp{Gtk::Orientation::HORIZONTAL, 0};
        // The core's side filter (view.side): its drop-down, made again when the side shown or the sides offered
        // change.
        Gtk::Box sideFilter{Gtk::Orientation::HORIZONTAL, 4};
        std::vector<std::string> sideFilterShows;
        Gtk::ProgressBar modelProgress;
        Gtk::Label modelText;
        Gtk::Label mapMessage;
        Gtk::Label hint;
        Gtk::ScrolledWindow inspectorScroll;
        Inspector inspector;
        // The polygon triggers' list and the selected one, in the inspector's column while no object is selected and
        // the layer is shown (or one is selected, or the water tool shows the water areas).
        PolygonTriggerPanel polygons;
        // The map's scripts, read-only: the "Legacy scripts" pane.
        ScriptsPanel scripts;
        // The open map's END triggers: the "triggers" pane.
        TriggersPanel triggers;
        std::string pane = "map";
        bool filling = false;
        bool showingToggles = false;
        std::size_t helpTerms = std::size_t(-1);
    };
}
