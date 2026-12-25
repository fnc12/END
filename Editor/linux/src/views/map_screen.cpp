#include "views/map_screen.h"

#include "core/command_text.h"
#include "views/choice_drop_down.h"
#include "views/help_mark.h"

#include <algorithm>
#include <cctype>

namespace end_editor::client {

    namespace {
        bool containsWithoutCase(std::string_view text, std::string_view part) {
            if (part.empty()) {
                return true;
            }
            const auto found =
                std::search(text.begin(), text.end(), part.begin(), part.end(), [](char left, char right) {
                    return std::tolower(static_cast<unsigned char>(left)) ==
                           std::tolower(static_cast<unsigned char>(right));
                });
            return found != text.end();
        }
    }

    MapScreen::MapScreen(EditorModel& editorModel, std::function<void()> saveAs) :
        Gtk::Paned(Gtk::Orientation::HORIZONTAL), editorModel(editorModel),
        paneChoice({{"Map", "map"}, {"Triggers", "triggers"}, {"Legacy scripts", "scripts"}},
                   "map",
                   [this](std::string_view chosen) {
                       this->setPane(chosen);
                   }),
        view(editorModel), bar(editorModel, std::move(saveAs)), inspector(editorModel),
        polygons(editorModel,
                 [this](const MapPolygonTrigger& mapPolygonTrigger) {
                     this->view.renderer().mapCamera.frame(mapPolygonTrigger, this->editorModel.mapScene);
                     this->view.glArea().queue_render();
                 }),
        scripts(editorModel), triggers(editorModel) {
        // The map list.
        this->searchEntry.set_placeholder_text("Map name");
        this->searchEntry.set_name("maps.search");
        this->searchEntry.signal_search_changed().connect(sigc::mem_fun(*this, &MapScreen::fillList));
        this->left.set_margin(6);
        this->left.append(this->searchEntry);
        this->endMapsNote.set_name("maps.endMapsNote");
        this->endMapsNote.set_wrap(true);
        this->endMapsNote.set_xalign(0);
        this->endMapsNote.add_css_class("warning");
        this->endMapsNote.set_visible(false);
        this->left.append(this->endMapsNote);
        this->list.set_name("maps.list");
        this->list.set_selection_mode(Gtk::SelectionMode::SINGLE);
        this->list.signal_row_selected().connect([this](Gtk::ListBoxRow* row) {
            if (this->filling || row == nullptr) {
                return;
            }
            const std::string path = row->get_name();
            this->editorModel.openMap(path);
        });
        this->listScroll.set_child(this->list);
        this->listScroll.set_vexpand(true);
        this->left.append(this->listScroll);
        this->left.set_size_request(220, -1);
        this->set_start_child(this->left);
        this->set_resize_start_child(false);
        this->set_shrink_start_child(false);
        this->set_position(230);

        // The map, its triggers or its legacy scripts.
        this->paneChoice.set_name("map.pane");
        this->paneRow.set_margin_start(10);
        this->paneRow.set_margin_end(10);
        this->paneRow.set_margin_top(6);
        this->paneRow.set_margin_bottom(4);
        this->paneRow.append(this->paneChoice);
        this->paneNote.add_css_class("dim-label");
        this->paneRow.append(this->paneNote);
        this->center.append(this->paneRow);

        this->mapOverlay.set_child(this->view);
        // What shows over the view while there is nothing to draw: "Choose a map", an error, or the map being opened
        // with its progress (the UI stays usable meanwhile: another map can be chosen, the newest one wins).
        this->stateBox.set_halign(Gtk::Align::CENTER);
        this->stateBox.set_valign(Gtk::Align::CENTER);
        this->stateText.set_name("map.state");
        this->stateText.add_css_class("title-4");
        this->stateText.set_wrap(true);
        this->stateText.set_max_width_chars(60);
        this->stateBox.append(this->stateText);
        this->loadingProgress.set_name("map.progress");
        this->loadingProgress.set_size_request(260, -1);
        this->stateBox.append(this->loadingProgress);
        this->loadingText.add_css_class("dim-label");
        this->stateBox.append(this->loadingText);
        this->stateBox.set_can_target(false);
        this->mapOverlay.add_overlay(this->stateBox);
        this->stack.add(this->mapOverlay, "map");
        this->stack.add(this->scripts, "scripts");
        this->stack.add(this->triggers, "triggers");
        this->stack.set_vexpand(true);
        // Sized by the pane shown (the triggers and scripts panes are wider than the map's least width).
        this->stack.set_hhomogeneous(false);
        this->stack.set_vhomogeneous(false);
        this->stack.set_hexpand(true);
        this->center.append(this->stack);
        this->center.append(this->bar);

        this->toggles.set_margin_start(10);
        this->toggles.set_margin_end(10);
        this->toggles.set_margin_top(4);
        this->toggles.set_margin_bottom(2);
        this->showModels.set_active(true);
        this->showModels.set_name("map.showModels");
        this->showModels.signal_toggled().connect([this] {
            this->view.renderer().showModels = this->showModels.get_active();
            this->view.glArea().queue_render();
        });
        this->showMarkers.set_active(true);
        this->showMarkers.set_name("map.showMarkers");
        this->showMarkers.set_tooltip_text(
            "Waypoints and their links, roads, sounds and objects whose model is missing");
        this->showMarkers.signal_toggled().connect([this] {
            this->view.renderer().showMarkers = this->showMarkers.get_active();
            this->view.glArea().queue_render();
        });
        this->showWater.set_active(true);
        this->showWater.set_name("map.showWater");
        this->showWater.signal_toggled().connect([this] {
            this->view.renderer().showWater = this->showWater.get_active();
            this->view.glArea().queue_render();
        });
        // The passability overlay and the polygon trigger layer are the core's: the boxes show what the store says.
        this->showPassability.set_name("map.showPassability");
        this->showPassability.set_tooltip_text("The impassable cells in red: what the game's pathfinder reads");
        this->showPassability.signal_toggled().connect([this] {
            if (!this->showingToggles &&
                this->showPassability.get_active() != this->editorModel.mapEditorRow.passabilityShown) {
                this->editorModel.send(std::string("terrain.passability_overlay\t") +
                                       (this->showPassability.get_active() ? "1" : "0"));
            }
        });
        this->showPolygons.set_name("map.showPolygons");
        this->showPolygons.signal_toggled().connect([this] {
            if (!this->showingToggles &&
                this->showPolygons.get_active() != this->editorModel.mapEditorRow.polygonsShown) {
                this->editorModel.send(std::string("polygon.show\t") + (this->showPolygons.get_active() ? "1" : "0"));
            }
        });
        this->toggles.append(this->showModels);
        this->toggles.append(this->showMarkers);
        this->toggles.append(this->showWater);
        this->toggles.append(this->showPassability);
        this->toggles.append(this->passabilityHelp);
        this->toggles.append(this->showPolygons);
        this->toggles.append(this->polygonsHelp);
        this->toggles.append(this->sideFilter);
        // Small, and its text cut: while the models load the row must not need more than the window's least width (a
        // GTK window never gets narrower again by itself).
        this->modelProgress.set_size_request(60, -1);
        this->modelText.set_ellipsize(Pango::EllipsizeMode::END);
        this->modelText.set_max_width_chars(14);
        this->modelProgress.set_valign(Gtk::Align::CENTER);
        this->modelProgress.set_margin_start(8);
        this->toggles.append(this->modelProgress);
        this->toggles.append(this->modelText);
        this->mapMessage.set_name("map.message");
        this->mapMessage.add_css_class("dim-label");
        this->mapMessage.set_hexpand(true);
        this->mapMessage.set_xalign(1);
        this->mapMessage.set_ellipsize(Pango::EllipsizeMode::END);
        this->toggles.append(this->mapMessage);
        this->center.append(this->toggles);
        this->hint.set_text(
            "Drag to pan, Alt-drag or the middle button to turn, the wheel zooms at the cursor, click to select, "
            "Shift-click or Shift-drag to add. Right-click places, drag the selection to move it, [ ] turn it, "
            "Delete removes it, Ctrl+C Ctrl+V Ctrl+D copy, paste, duplicate, Ctrl+Z undoes. \"Start N\" marks "
            "start positions");
        this->hint.add_css_class("dim-label");
        this->hint.add_css_class("caption");
        this->hint.set_wrap(true);
        this->hint.set_xalign(0);
        this->hint.set_margin_start(10);
        this->hint.set_margin_end(10);
        this->hint.set_margin_bottom(4);
        this->center.append(this->hint);
        this->view.pressed.connect([this] {
            this->bar.pressedElsewhere();
        });

        this->rightPaned.set_start_child(this->center);
        this->rightPaned.set_resize_start_child(true);
        this->rightPaned.set_shrink_start_child(false);
        this->inspectorScroll.set_child(this->inspector);
        this->inspectorScroll.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
        this->inspectorScroll.set_size_request(340, -1);
        this->rightPaned.set_end_child(this->inspectorScroll);
        this->rightPaned.set_resize_end_child(false);
        this->rightPaned.set_shrink_end_child(false);
        this->set_end_child(this->rightPaned);
        this->set_resize_end_child(true);
        this->set_shrink_end_child(false);
        this->refresh(
            ChangeSet{Change::maps, Change::map, Change::mapEdit, Change::editor, Change::polygons, Change::selection});
    }

    MapView& MapScreen::mapView() {
        return this->view;
    }

    PlacementBar& MapScreen::placementBar() {
        return this->bar;
    }

    Gtk::ListBox& MapScreen::mapList() {
        return this->list;
    }

    Gtk::SearchEntry& MapScreen::search() {
        return this->searchEntry;
    }

    Gtk::Stack& MapScreen::panes() {
        return this->stack;
    }

    ScriptsPanel& MapScreen::scriptsPanel() {
        return this->scripts;
    }

    TriggersPanel& MapScreen::triggersPanel() {
        return this->triggers;
    }

    PolygonTriggerPanel& MapScreen::polygonTriggerPanel() {
        return this->polygons;
    }

    Gtk::CheckButton& MapScreen::polygonsSwitch() {
        return this->showPolygons;
    }

    Gtk::CheckButton& MapScreen::passabilitySwitch() {
        return this->showPassability;
    }

    Inspector& MapScreen::inspectorView() {
        return this->inspector;
    }

    void MapScreen::fillList() {
        const auto& note = this->editorModel.statusRow.endMapsNote;
        this->endMapsNote.set_text(note);
        this->endMapsNote.set_visible(!note.empty());
        const std::string search = this->searchEntry.get_text();
        std::string selected;
        if (auto* row = this->list.get_selected_row()) {
            selected = row->get_name();
        }
        this->filling = true;
        while (auto* child = this->list.get_first_child()) {
            this->list.remove(*child);
        }
        for (const auto& mapListRow: this->editorModel.maps) {
            if (!containsWithoutCase(mapListRow.name, search)) {
                continue;
            }
            auto* box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
            box->set_margin_top(2);
            box->set_margin_bottom(2);
            auto* name = Gtk::make_managed<Gtk::Label>(mapListRow.name);
            name->set_xalign(0);
            name->set_ellipsize(Pango::EllipsizeMode::END);
            box->append(*name);
            auto* source = Gtk::make_managed<Gtk::Label>(mapListRow.source);
            source->set_xalign(0);
            source->add_css_class("dim-label");
            source->add_css_class("caption");
            source->set_ellipsize(Pango::EllipsizeMode::START);
            box->append(*source);
            auto* row = Gtk::make_managed<Gtk::ListBoxRow>();
            row->set_child(*box);
            row->set_name(mapListRow.path);
            row->set_tooltip_text(mapListRow.name);
            this->list.append(*row);
            // The open map stays selected without opening it again.
            if (mapListRow.path == selected) {
                this->list.select_row(*row);
            }
        }
        this->filling = false;
    }

    void MapScreen::setPane(std::string_view chosen) {
        this->pane = chosen;
        this->paneChoice.select(chosen);
        this->showPane();
    }

    void MapScreen::refreshSideFilter() {
        const auto& sideShown = this->editorModel.mapEditorRow.sideShown;
        auto sides = this->editorModel.sideChoices();
        if (!sideShown.empty() && std::find(sides.begin(), sides.end(), sideShown) == sides.end()) {
            sides.push_back(sideShown);
        }
        auto shows = sides;
        shows.push_back(sideShown);
        if (shows == this->sideFilterShows) {
            return;
        }
        this->sideFilterShows = std::move(shows);
        while (auto* child = this->sideFilter.get_first_child()) {
            this->sideFilter.remove(*child);
        }
        std::vector<std::pair<std::string, std::string>> choices{{"All sides", ""}};
        for (const auto& side: sides) {
            choices.emplace_back(side, side);
        }
        this->sideFilter.append(*Gtk::make_managed<Gtk::Label>("Side"));
        auto* dropDown = Gtk::make_managed<ChoiceDropDown>(choices, sideShown, [this](std::string_view side) {
            this->editorModel.send(CommandText("view.side").argument(side).text());
        });
        dropDown->set_name("map.sideShown");
        dropDown->set_tooltip_text(
            "Show only the objects for one side (their For side) and the objects for every side");
        this->sideFilter.append(*dropDown);
    }

    void MapScreen::showPane() {
        const bool ready = this->editorModel.mapState == "ready";
        // Another pane than the map only once there is a map (the map's place says why there is none).
        const std::string shown = ready ? this->pane : std::string("map");
        if (this->stack.get_child_by_name(shown)) {
            this->stack.set_visible_child(shown);
        }
        const bool mapPane = this->pane == "map";
        this->bar.set_visible(mapPane);
        this->toggles.set_visible(mapPane);
        this->hint.set_visible(mapPane);
        this->paneNote.set_text(this->pane == "scripts" ? this->scripts.paneNote() : "");
        this->scripts.set_visible(ready);
        const auto& editorRow = this->editorModel.mapEditorRow;
        const bool side = this->editorModel.selection.empty() &&
                          (editorRow.polygonsVisible || editorRow.waterAreasVisible || editorRow.polygonSelected) &&
                          ready;
        Gtk::Widget* content =
            side ? static_cast<Gtk::Widget*>(&this->polygons) : static_cast<Gtk::Widget*>(&this->inspector);
        if (this->inspectorScroll.get_child() != content) {
            this->inspectorScroll.set_child(*content);
        }
        this->inspectorScroll.set_visible(mapPane && ready && (!this->editorModel.selection.empty() || side));
    }

    void MapScreen::refresh(const ChangeSet& changeSet) {
        if (changeSet.has(Change::maps)) {
            this->fillList();
        }
        this->view.refresh(changeSet);
        if (changeSet.any({Change::map, Change::mapModels, Change::mapEdit})) {
            const auto& state = this->editorModel.mapState;
            if (state == "loading") {
                this->stateText.set_text("Opening " + this->editorModel.mapLoadingName + "…");
            } else if (state == "error") {
                this->stateText.set_text(this->editorModel.mapMessage);
            } else if (state == "ready") {
                this->stateText.set_text("");
            } else {
                this->stateText.set_text("Choose a map");
            }
            this->stateBox.set_visible(state != "ready");
            const bool opening = state == "loading";
            this->loadingProgress.set_visible(opening);
            this->loadingProgress.set_fraction(std::clamp(this->editorModel.mapProgress, 0.0, 1.0));
            this->loadingText.set_visible(opening);
            this->loadingText.set_text(opening ? this->editorModel.mapMessage : "");
            this->view.glArea().set_opacity(state == "ready" ? 1 : 0);
            const bool loading = this->editorModel.mapModelCount > 0 &&
                                 this->editorModel.mapModelsLoaded < this->editorModel.mapModelCount;
            this->modelProgress.set_visible(loading);
            this->modelProgress.set_fraction(this->editorModel.mapModelCount > 0
                                                 ? double(this->editorModel.mapModelsLoaded) /
                                                       this->editorModel.mapModelCount
                                                 : 0);
            this->modelText.set_text(loading ? "Models " + std::to_string(this->editorModel.mapModelsLoaded) + "/" +
                                                   std::to_string(this->editorModel.mapModelCount)
                                             : "");
            this->mapMessage.set_text(this->editorModel.mapMessage);
            std::string tooltip;
            for (const auto& warning: this->editorModel.mapWarnings) {
                tooltip += (tooltip.empty() ? "" : "\n") + warning;
            }
            this->mapMessage.set_tooltip_text(tooltip.empty() ? this->editorModel.mapMessage : tooltip);
            this->showPane();
        }
        this->bar.refresh(changeSet);
        this->scripts.refresh(changeSet);
        if (changeSet.any({Change::triggers, Change::map})) {
            this->triggers.refresh();
        }
        if (changeSet.any({Change::selection, Change::mapObjects, Change::map, Change::mapModels, Change::mapEdit})) {
            this->showPane();
            this->inspector.refresh(changeSet);
        }
        if (changeSet.any({Change::editor, Change::map, Change::mapObjects})) {
            this->refreshSideFilter();
        }
        if (changeSet.any({Change::editor, Change::map, Change::properties, Change::polygons})) {
            this->showingToggles = true;
            this->showPassability.set_active(this->editorModel.mapEditorRow.passabilityShown);
            this->showPolygons.set_active(this->editorModel.mapEditorRow.polygonsShown);
            this->showingToggles = false;
            const auto terms =
                this->editorModel.editorTerms.size() * 1000 + this->editorModel.polygonTriggerTerms.size();
            if (terms != this->helpTerms) {
                this->helpTerms = terms;
                while (auto* child = this->passabilityHelp.get_first_child()) {
                    this->passabilityHelp.remove(*child);
                }
                if (const auto* term = this->editorModel.editorTerm("terrain/passability_overlay")) {
                    this->passabilityHelp.append(*Gtk::make_managed<HelpMark>(term->title, term->help));
                }
                while (auto* child = this->polygonsHelp.get_first_child()) {
                    this->polygonsHelp.remove(*child);
                }
                if (const auto* term = this->editorModel.polygonTriggerTerm("polygon_trigger")) {
                    this->polygonsHelp.append(*Gtk::make_managed<HelpMark>(term->title, term->help));
                }
            }
            this->showPane();
            this->polygons.refresh(changeSet);
        }
    }
}
