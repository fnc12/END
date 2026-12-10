#include "views/polygon_trigger_panel.h"

#include "core/command_text.h"
#include "views/commit_entry.h"
#include "views/help_mark.h"

#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/gestureclick.h>

#include <algorithm>
#include <cctype>

namespace end_editor::client {

    namespace {
        std::string kindTitle(std::string_view kind) {
            if (kind == "water") {
                return "Water area";
            }
            if (kind == "river") {
                return "River";
            }
            return "Area";
        }

        bool containsWithoutCase(std::string_view text, std::string_view part) {
            const auto found =
                std::search(text.begin(), text.end(), part.begin(), part.end(), [](char left, char right) {
                    return std::tolower(static_cast<unsigned char>(left)) ==
                           std::tolower(static_cast<unsigned char>(right));
                });
            return part.empty() || found != text.end();
        }

        // Purple: added or changed in this session, like the other clients.
        void purple(Gtk::Widget& widget, bool changed) {
            if (changed) {
                widget.add_css_class("changed-in-session");
            }
        }
    }

    PolygonTriggerPanel::PolygonTriggerPanel(EditorModel& editorModel, Frame frame) :
        Gtk::Box(Gtk::Orientation::VERTICAL, 6), editorModel(editorModel), frame(std::move(frame)) {
        this->set_name("polygons");
        this->set_margin(10);
        this->header.add_css_class("heading");
        this->title.append(this->header);
        this->title.append(this->help);
        this->count.set_hexpand(true);
        this->count.set_xalign(1);
        this->count.add_css_class("dim-label");
        this->count.set_name("polygons.count");
        this->title.append(this->count);
        this->append(this->title);
        this->search.set_placeholder_text("Search polygon triggers");
        this->search.set_name("polygons.search");
        this->search.signal_search_changed().connect(sigc::mem_fun(*this, &PolygonTriggerPanel::fillList));
        this->append(this->search);
        this->rows.set_name("polygons.list");
        this->rows.signal_row_selected().connect([this](Gtk::ListBoxRow* row) {
            if (this->filling) {
                return;
            }
            std::optional<std::int64_t> id;
            if (row) {
                id = std::stoll(std::string(row->get_name()).substr(std::string("polygons.row.").size()));
            }
            const auto& editorRow = this->editorModel.mapEditorRow;
            const std::optional<std::int64_t> selected =
                editorRow.polygonSelected ? std::optional<std::int64_t>(editorRow.polygon) : std::nullopt;
            if (id != selected) {
                this->editorModel.send(id ? "polygon.select\t" + std::to_string(*id) : std::string("polygon.select"));
            }
        });
        this->rows.signal_row_activated().connect([this](Gtk::ListBoxRow* row) {
            const auto id = std::stoll(std::string(row->get_name()).substr(std::string("polygons.row.").size()));
            for (const auto& polygonTrigger: this->editorModel.mapScene.polygonTriggers) {
                if (polygonTrigger.mapPolygonRow.triggerId == id) {
                    this->frame(polygonTrigger);
                }
            }
        });
        this->listScroll.set_child(this->rows);
        this->listScroll.set_size_request(-1, 220);
        this->append(this->listScroll);
        this->append(this->detail);
    }

    Gtk::ListBox& PolygonTriggerPanel::list() {
        return this->rows;
    }

    Gtk::Widget& PolygonTriggerPanel::helpMark(std::string_view term) {
        if (const auto* found = this->editorModel.polygonTriggerTerm(term)) {
            return *Gtk::make_managed<HelpMark>(found->title, found->help);
        }
        return *Gtk::make_managed<Gtk::Box>();
    }

    bool PolygonTriggerPanel::waterOnly() const {
        const auto& row = this->editorModel.mapEditorRow;
        return !row.polygonsVisible && row.waterAreasVisible;
    }

    void PolygonTriggerPanel::fillList() {
        const std::string search = this->search.get_text();
        const bool water = this->waterOnly();
        this->header.set_text(water ? "Water areas" : "Polygon triggers");
        this->filling = true;
        while (auto* child = this->rows.get_first_child()) {
            this->rows.remove(*child);
        }
        int listed = 0;
        const auto& editorRow = this->editorModel.mapEditorRow;
        for (const auto& polygonTrigger: this->editorModel.mapScene.polygonTriggers) {
            const auto& row = polygonTrigger.mapPolygonRow;
            if (water && !row.water) {
                continue;
            }
            ++listed;
            if (!containsWithoutCase(row.name, search)) {
                continue;
            }
            auto* line = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            auto* name = Gtk::make_managed<Gtk::Label>(row.name.empty() ? "(no name)" : row.name);
            name->set_hexpand(true);
            name->set_xalign(0);
            name->set_ellipsize(Pango::EllipsizeMode::END);
            purple(*name, row.changed);
            line->append(*name);
            auto* kind = Gtk::make_managed<Gtk::Label>(kindTitle(row.kind));
            kind->add_css_class("dim-label");
            kind->add_css_class("caption");
            line->append(*kind);
            auto* points = Gtk::make_managed<Gtk::Label>(std::to_string(polygonTrigger.points.size()));
            points->add_css_class("dim-label");
            points->add_css_class("caption");
            line->append(*points);
            auto* listRow = Gtk::make_managed<Gtk::ListBoxRow>();
            listRow->set_child(*line);
            listRow->set_name("polygons.row." + std::to_string(row.triggerId));
            this->rows.append(*listRow);
            if (editorRow.polygonSelected && editorRow.polygon == row.triggerId) {
                this->rows.select_row(*listRow);
            }
        }
        this->filling = false;
        this->count.set_text(std::to_string(listed));
    }

    void PolygonTriggerPanel::refresh(const ChangeSet& changeSet) {
        if (!changeSet.any({Change::polygons, Change::map, Change::editor})) {
            return;
        }
        if (this->termCount != this->editorModel.polygonTriggerTerms.size()) {
            this->termCount = this->editorModel.polygonTriggerTerms.size();
            while (auto* child = this->help.get_first_child()) {
                this->help.remove(*child);
            }
            this->help.append(this->helpMark("polygon_trigger"));
        }
        const auto& editorRow = this->editorModel.mapEditorRow;
        const std::optional<std::int64_t> selected =
            editorRow.polygonSelected ? std::optional<std::int64_t>(editorRow.polygon) : std::nullopt;
        const bool listChanged = this->shownRevision != this->editorModel.mapScene.polygonRevision ||
                                 changeSet.has(Change::map) || this->shownWaterOnly != this->waterOnly();
        if (listChanged || this->shownSelected != selected) {
            this->shownRevision = this->editorModel.mapScene.polygonRevision;
            this->shownWaterOnly = this->waterOnly();
            this->fillList();
        }
        if (listChanged || this->shownSelected != selected || this->shownPoint != editorRow.polygonPoint) {
            this->shownSelected = selected;
            this->shownPoint = editorRow.polygonPoint;
            this->buildDetail();
        }
    }

    void PolygonTriggerPanel::buildDetail() {
        while (auto* child = this->detail.get_first_child()) {
            this->detail.remove(*child);
        }
        const auto& editorRow = this->editorModel.mapEditorRow;
        const MapPolygonTrigger* found = nullptr;
        for (const auto& polygonTrigger: this->editorModel.mapScene.polygonTriggers) {
            if (editorRow.polygonSelected && polygonTrigger.mapPolygonRow.triggerId == editorRow.polygon) {
                found = &polygonTrigger;
            }
        }
        if (found == nullptr) {
            auto* text = Gtk::make_managed<Gtk::Label>(
                "Select one in the list or click it on the map. The Polygon Trigger tool of "
                "the bar draws a new one: right-click its points, then its first point.");
            text->set_wrap(true);
            text->set_xalign(0);
            text->add_css_class("dim-label");
            this->detail.append(*text);
            return;
        }
        const auto polygonTrigger = *found;
        const auto& row = polygonTrigger.mapPolygonRow;
        const auto triggerId = row.triggerId;
        const auto line = [this](std::initializer_list<Gtk::Widget*> widgets) {
            auto* box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            for (auto* widget: widgets) {
                box->append(*widget);
            }
            this->detail.append(*box);
        };
        auto* nameLabel = Gtk::make_managed<Gtk::Label>("Name");
        nameLabel->set_size_request(60, -1);
        nameLabel->set_xalign(0);
        purple(*nameLabel, row.changed);
        auto* name = Gtk::make_managed<CommitEntry>(row.name, [this, triggerId](std::string_view text) {
            this->editorModel.send(CommandText("polygon.rename").integer(triggerId).argument(text).text());
        });
        name->set_name("polygons.name");
        name->set_hexpand(true);
        line({nameLabel, name});
        auto* kindLabel = Gtk::make_managed<Gtk::Label>("Kind");
        auto* kind = Gtk::make_managed<Gtk::Label>(kindTitle(row.kind));
        kind->set_name("polygons.kind");
        kind->add_css_class("dim-label");
        line({kindLabel, kind, &this->helpMark(row.kind)});
        auto* water = Gtk::make_managed<Gtk::CheckButton>("Water");
        water->set_active(row.water);
        water->set_sensitive(false);
        water->set_name("polygons.water");
        auto* river = Gtk::make_managed<Gtk::CheckButton>("River");
        river->set_active(row.river);
        river->set_sensitive(false);
        river->set_name("polygons.river");
        line({water, &this->helpMark("water"), river, &this->helpMark("river")});
        if (row.river) {
            auto* start = Gtk::make_managed<Gtk::Label>("River start: point " + std::to_string(row.riverStart));
            start->add_css_class("dim-label");
            line({start, &this->helpMark("river_start")});
        } else if (row.water) {
            // The water's height on every point (water.height); Enter sets it.
            auto* heightLabel = Gtk::make_managed<Gtk::Label>("Height");
            heightLabel->set_size_request(60, -1);
            heightLabel->set_xalign(0);
            purple(*heightLabel, row.changed);
            const std::string polygonName = row.name;
            auto* height = Gtk::make_managed<CommitEntry>(
                std::to_string(polygonTrigger.points.empty() ? 0 : polygonTrigger.points.front().z),
                [this, polygonName](std::string_view text) {
                    this->editorModel.send(CommandText("water.height").argument(polygonName).argument(text).text());
                },
                6);
            height->set_name("polygons.waterHeight");
            line({heightLabel, height, &this->helpMark("water_height")});
        }
        auto* layer = Gtk::make_managed<Gtk::Label>("Layer: " + (row.layer.empty() ? std::string("none") : row.layer));
        layer->add_css_class("dim-label");
        auto* id = Gtk::make_managed<Gtk::Label>("Id " + std::to_string(triggerId));
        id->add_css_class("dim-label");
        id->set_name("polygons.id");
        id->set_margin_start(14);
        line({layer, &this->helpMark("layer"), id, &this->helpMark("id")});
        auto* state = Gtk::make_managed<Gtk::Label>(
            row.added ? "Added in this session" : (row.changed ? "Changed in this session" : "As the map has it"));
        state->set_xalign(0);
        state->add_css_class("caption");
        if (!row.changed) {
            state->add_css_class("dim-label");
        }
        purple(*state, row.changed);
        this->detail.append(*state);
        auto* pointsTitle = Gtk::make_managed<Gtk::Label>("Points (x, y, height)");
        pointsTitle->set_xalign(0);
        pointsTitle->add_css_class("caption");
        purple(*pointsTitle, row.changed);
        this->detail.append(*pointsTitle);
        auto* points = Gtk::make_managed<Gtk::ListBox>();
        points->set_name("polygons.points");
        for (std::size_t index = 0; index < polygonTrigger.points.size(); ++index) {
            const auto& point = polygonTrigger.points.at(index);
            auto* text = Gtk::make_managed<Gtk::Label>(std::to_string(index) + ":  " + std::to_string(point.x) + ", " +
                                                       std::to_string(point.y) + ", " + std::to_string(point.z));
            text->set_xalign(0);
            text->add_css_class("caption");
            points->append(*text);
            if (int(index) == editorRow.polygonPoint) {
                points->select_row(*points->get_row_at_index(int(index)));
            }
        }
        points->signal_row_selected().connect([this, triggerId](Gtk::ListBoxRow* pointRow) {
            if (pointRow && pointRow->get_index() != this->editorModel.mapEditorRow.polygonPoint) {
                this->editorModel.send("polygon.select\t" + std::to_string(triggerId) + "\t" +
                                       std::to_string(pointRow->get_index()));
            }
        });
        auto* pointsScroll = Gtk::make_managed<Gtk::ScrolledWindow>();
        pointsScroll->set_child(*points);
        pointsScroll->set_max_content_height(160);
        pointsScroll->set_propagate_natural_height(true);
        this->detail.append(*pointsScroll);
        auto* hint = Gtk::make_managed<Gtk::Label>(
            "On the map: drag a point to move it, drag an edge to add a point there, drag "
            "inside to move it all; Delete removes the point clicked last, else the polygon "
            "trigger.");
        hint->set_wrap(true);
        hint->set_xalign(0);
        hint->add_css_class("dim-label");
        hint->add_css_class("caption");
        this->detail.append(*hint);
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        buttons->set_margin_top(6);
        auto* frameButton = Gtk::make_managed<Gtk::Button>("Frame");
        frameButton->set_name("polygons.frame");
        frameButton->signal_clicked().connect([this, polygonTrigger] {
            this->frame(polygonTrigger);
        });
        buttons->append(*frameButton);
        auto* spacer = Gtk::make_managed<Gtk::Box>();
        spacer->set_hexpand(true);
        buttons->append(*spacer);
        auto* remove = Gtk::make_managed<Gtk::Button>("Delete");
        remove->set_name("polygons.delete");
        remove->add_css_class("destructive-action");
        remove->signal_clicked().connect([this, triggerId] {
            this->editorModel.send("polygon.delete\t" + std::to_string(triggerId));
        });
        buttons->append(*remove);
        this->detail.append(*buttons);
    }
}
