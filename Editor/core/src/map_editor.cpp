#include "map_editor.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace end_editor {

    namespace {
        constexpr double pi = 3.14159265358979323846;
        // How far "Duplicate" puts the copy from the original (world units, two cells).
        constexpr float duplicateOffset = 20;

        std::string count(std::size_t n, const char* what) {
            return std::to_string(n) + " " + what + (n == 1 ? "" : "s");
        }
    }

    bool MapEditor::State::polygonTriggersVisible() const {
        return this->polygonTriggerState.shown || this->tool == "polygon";
    }

    bool MapEditor::State::heightTool() const {
        return this->tool == "raise" || this->tool == "lower" || this->tool == "plateau" || this->tool == "smooth" ||
               this->tool == "ramp";
    }

    bool MapEditor::State::textureTool() const {
        return this->tool == "paint" || this->tool == "fill" || this->tool == "eyedropper" || this->tool == "blend" ||
               this->tool == "cliff_texture";
    }

    bool MapEditor::State::passabilityVisible() const {
        return this->passabilityToolState.shown || this->tool == "passability";
    }

    bool MapEditor::State::waterAreasVisible() const {
        return this->polygonTriggersVisible() || this->tool == "water";
    }

    bool MapEditor::State::showsObjectFor(std::string_view objectForSide) const {
        return this->sideShown.empty() || objectForSide.empty() || objectForSide == this->sideShown;
    }

    void MapEditor::setNote(const std::string& text, const std::string& kind) {
        this->current.note = text;
        this->current.noteKind = text.empty() ? "" : kind;
        ++this->current.noteSerial;
        this->noteSet = true;
    }

    void MapEditor::setTexturePalette(TexturePalette texturePalette, const std::string& defaultTexture) {
        this->palette = std::move(texturePalette);
        if (this->current.textureToolState.texture.empty()) {
            this->current.textureToolState.texture = defaultTexture;
        }
    }

    void MapEditor::open(MapDocument* opened,
                         std::vector<std::string> mapTeams,
                         const std::string& defaultTeam,
                         Point mapCenter) {
        this->document = opened;
        this->teams = std::move(mapTeams);
        this->center = mapCenter;
        auto& state = this->current;
        if (!state.selection.empty()) {
            state.selection.clear();
            ++state.selectionRevision;
        }
        state.pending.reset();
        state.roadStart.reset();
        state.picker = false;
        state.gesture.clear();
        state.drag = {};
        state.rampStart.reset();
        this->heightStroke.reset();
        this->textureStroke.reset();
        this->passabilityStroke.reset();
        // The layer stays as the user left it; the selection and the drawing were of the map before.
        state.polygonTriggerState.selected.reset();
        state.polygonTriggerState.point = -1;
        state.polygonTriggerState.draft.clear();
        this->pressHits.clear();
        if (std::find(this->teams.begin(), this->teams.end(), state.team) == this->teams.end()) {
            state.team = defaultTeam;
        }
    }

    void MapEditor::setTeams(std::vector<std::string> mapTeams, const std::string& defaultTeam) {
        this->teams = std::move(mapTeams);
        if (std::find(this->teams.begin(), this->teams.end(), this->current.team) == this->teams.end()) {
            this->current.team = defaultTeam;
        }
    }

    void MapEditor::select(Ids chosen) {
        Ids shown;
        for (const auto id: chosen) {
            if (this->document && this->document->find(id) && this->shownForSide(id) &&
                std::find(shown.begin(), shown.end(), id) == shown.end()) {
                shown.push_back(id);
            }
        }
        if (!shown.empty() && shown != this->current.selection) {
            // Objects and a polygon trigger are not selected together (Delete takes one or the other).
            this->current.polygonTriggerState.selected.reset();
            this->current.polygonTriggerState.point = -1;
        }
        if (shown != this->current.selection) {
            this->current.selection = std::move(shown);
            ++this->current.selectionRevision;
        }
    }

    bool MapEditor::selected(std::int64_t id) const {
        const auto& selection = this->current.selection;
        return std::find(selection.begin(), selection.end(), id) != selection.end();
    }

    bool MapEditor::shownForSide(std::int64_t id) const {
        return this->current.showsObjectFor(this->document ? this->document->objectForSide(id) : std::string());
    }

    void MapEditor::prune() {
        this->select(this->current.selection);
    }

    MapEditor::Point MapEditor::middle(const Ids& chosen) const {
        Point sum;
        int n = 0;
        for (const auto id: chosen) {
            if (const auto* entry = this->document->find(id)) {
                sum.x += entry->object.x;
                sum.y += entry->object.y;
                ++n;
            }
        }
        return n > 0 ? Point{sum.x / float(n), sum.y / float(n)} : this->center;
    }

    bool MapEditor::placeAt(Point at) {
        const auto& state = this->current;
        const auto id =
            this->document->place(state.templateName, at.x, at.y, float(state.angle * pi / 180), state.team);
        this->select({id});
        return true;
    }

    bool MapEditor::apply(const commands::RightClick& edit) {
        const auto& at = edit.at;
        const auto& hits = edit.hits;
        auto& state = this->current;
        if (!at) {
            this->setNote("Right-click on the map's ground to place", "error");
            return false;
        }
        if (state.tool == "water" && state.waterToolState.waterToolMode == WaterToolMode::fill) {
            const auto before = state.polygonTriggerState.selected;
            const bool done = this->noted(
                this->waterEditor.fillAt(*this->document, state.polygonTriggerState, state.waterToolState, *at));
            if (state.polygonTriggerState.selected && state.polygonTriggerState.selected != before) {
                this->select({});  // the water area just made is the selection
            }
            return done;
        }
        if (state.tool == "polygon" || state.tool == "water") {
            const auto before = state.polygonTriggerState.selected;
            const bool done = this->noted(this->polygonTriggerEditor.addDraftPoint(*this->document,
                                                                                   state.polygonTriggerState,
                                                                                   *at,
                                                                                   edit.pickRadius));
            if (state.polygonTriggerState.selected && state.polygonTriggerState.selected != before) {
                this->select({});  // the polygon trigger just made is the selection
            }
            return done;
        }
        if (state.tool == "object") {
            if (state.templateName.empty()) {
                // Placed as soon as an object is chosen.
                state.pending = at;
                state.picker = true;
                this->setNote("Choose the object to place there");
                return true;
            }
            return this->placeAt(*at);
        }
        if (state.tool == "waypoint") {
            std::int64_t hit = 0;
            for (const auto id: hits) {
                if (this->document->waypointId(id) != 0) {
                    hit = id;
                    break;
                }
            }
            const std::int64_t from = state.selection.size() == 1 && this->document->waypointId(state.selection[0]) != 0
                                          ? state.selection[0]
                                          : 0;
            if (hit != 0 && from != 0 && hit != from) {
                const MapDocument::Link link{this->document->waypointId(from), this->document->waypointId(hit)};
                const auto& links = this->document->links();
                const bool linked = std::find(links.begin(), links.end(), link) != links.end();
                this->document->toggleLink(from, hit);
                this->select({hit});
                this->setNote(linked ? "Link removed" : "Linked");
                return true;
            }
            if (hit != 0) {
                this->select({hit});
                this->setNote("Right-click the ground for the next waypoint of the path, or a waypoint to link it");
                return true;
            }
            this->document->begin();
            const auto id = this->document->placeWaypoint(at->x, at->y);
            if (from != 0) {
                this->document->toggleLink(from, id);
            }
            this->document->commit();
            this->select({id});
            return true;
        }
        // Roads and bridges: two right clicks, the start and the end.
        const bool bridge = state.tool == "bridge";
        if (state.roadType.empty()) {
            this->setNote(bridge ? "Choose a bridge type" : "Choose a road type", "error");
            return false;
        }
        if (!state.roadStart) {
            state.roadStart = at;
            this->setNote(bridge ? "Right-click where the bridge ends" : "Right-click where the road ends");
            return true;
        }
        const auto start = *state.roadStart;
        if (std::hypot(at->x - start.x, at->y - start.y) < 1) {
            this->setNote("The end is where the start is: right-click somewhere else", "error");
            return false;
        }
        state.roadStart.reset();
        const auto first = this->document->placeRoad(state.roadType, bridge, start.x, start.y, at->x, at->y);
        this->select({first, first + 1});
        return true;
    }

    bool MapEditor::apply(const commands::Press& edit) {
        const auto& keys = edit.modifiers;
        this->pressAt = edit.at;
        this->pressHits.clear();
        for (const auto id: edit.hits) {
            if (this->document->find(id) && this->shownForSide(id)) {
                this->pressHits.push_back(id);
            }
        }
        auto& state = this->current;
        state.drag = {};
        if (state.heightTool() && !keys.alt && !keys.cmd) {
            // A height tool: the press starts its stroke (one undo step until the release) or its ramp.
            if (state.tool == "ramp") {
                state.gesture = "ramp";
                state.rampStart = edit.at;
                state.rampEnd = edit.at.value_or(Point{});
                return true;
            }
            state.gesture = "brush";
            const auto heightTool = state.tool == "raise"     ? HeightTool::raise
                                    : state.tool == "lower"   ? HeightTool::lower
                                    : state.tool == "plateau" ? HeightTool::plateau
                                                              : HeightTool::smooth;
            this->document->begin();
            this->heightStroke.emplace();
            this->heightEditor.beginStroke(*this->document, heightTool, *this->heightStroke);
            if (edit.at) {
                this->heightEditor.applyBrush(*this->document,
                                              state.heightToolState,
                                              *this->heightStroke,
                                              *edit.at,
                                              this->game.milliseconds ? std::optional(this->game.milliseconds())
                                                                      : std::nullopt);
            }
            return true;
        }
        if (state.textureTool() && !keys.alt && !keys.cmd) {
            return this->pressTextureTool(edit.at);
        }
        if (state.tool == "passability" && !keys.alt && !keys.cmd) {
            // The Passability brush: the press starts its stroke (one undo step until the release).
            state.gesture = "passability";
            this->document->begin();
            this->passabilityStroke.emplace();
            this->passabilityEditor.beginStroke(state.passabilityToolState, *this->passabilityStroke);
            if (edit.at) {
                this->passabilityEditor.applyBrush(*this->document,
                                                   state.heightToolState,
                                                   *this->passabilityStroke,
                                                   *edit.at);
            }
            return true;
        }
        auto grab = PolygonTriggerGrab::none;
        if (edit.at && !keys.alt && !keys.cmd && !keys.shift && this->pressHits.empty()) {
            grab =
                this->polygonTriggerEditor.grab(*this->document, state.polygonTriggerState, *edit.at, edit.pickRadius);
        } else if (edit.at && !keys.alt && !keys.cmd && !keys.shift && state.polygonTriggerState.selected) {
            // An object in front of the selected polygon trigger's point still lets the point be taken.
            auto polygonTriggerState = state.polygonTriggerState;
            if (this->polygonTriggerEditor.grab(*this->document, polygonTriggerState, *edit.at, edit.pickRadius) ==
                PolygonTriggerGrab::point) {
                state.polygonTriggerState = polygonTriggerState;
                grab = PolygonTriggerGrab::point;
            }
        }
        if (grab == PolygonTriggerGrab::point) {
            state.gesture = "press_polygon_point";
        } else if (grab == PolygonTriggerGrab::insert) {
            state.gesture = "press_polygon_insert";
        } else if (grab == PolygonTriggerGrab::move) {
            state.gesture = "press_polygon_move";
        } else if ((keys.alt || keys.cmd) && !keys.shift) {
            state.gesture = "press_orbit";  // turns the camera
        } else if (keys.shift) {
            state.gesture = "press_band";  // a click adds or removes, a drag selects a rectangle
        } else if (std::any_of(this->pressHits.begin(), this->pressHits.end(), [&](auto id) {
                       return this->selected(id);
                   })) {
            state.gesture = "press_move";  // on the selection (also behind another object): a drag moves it
        } else {
            state.gesture = "press_pan";  // a click selects, a drag pans
        }
        return true;
    }

    bool MapEditor::apply(const commands::Drag& edit) {
        const auto& at = edit.at;
        auto& state = this->current;
        if (state.gesture == "brush") {
            if (at && this->heightStroke) {
                return this->heightEditor.applyBrush(*this->document,
                                                     state.heightToolState,
                                                     *this->heightStroke,
                                                     *at,
                                                     this->game.milliseconds ? std::optional(this->game.milliseconds())
                                                                             : std::nullopt);
            }
            return false;
        }
        if (state.gesture == "paint") {
            if (at && this->textureStroke) {
                return this->textureEditor.applyBrush(*this->document,
                                                      state.heightToolState,
                                                      *this->textureStroke,
                                                      *at);
            }
            return false;
        }
        if (state.gesture == "texture") {
            return false;
        }
        if (state.gesture == "passability") {
            if (at && this->passabilityStroke) {
                return this->passabilityEditor.applyBrush(*this->document,
                                                          state.heightToolState,
                                                          *this->passabilityStroke,
                                                          *at);
            }
            return false;
        }
        if (state.gesture == "ramp") {
            if (at) {
                if (!state.rampStart) {
                    state.rampStart = at;
                }
                state.rampEnd = *at;
            }
            return true;
        }
        if (state.gesture == "press_orbit") {
            state.gesture = "orbit";
        } else if (state.gesture == "press_band") {
            state.gesture = "band";
        } else if (state.gesture == "press_pan") {
            state.gesture = "pan";
        } else if (state.gesture == "press_move") {
            state.gesture = "move";
        } else if (state.gesture.starts_with("press_polygon_")) {
            state.gesture = state.gesture.substr(6);
        }
        if ((state.gesture == "move" || state.gesture.starts_with("polygon_")) && at && this->pressAt) {
            state.drag = {at->x - this->pressAt->x, at->y - this->pressAt->y};
        }
        return true;
    }

    bool MapEditor::apply(const commands::Release& edit) {
        const auto& band = edit.band;
        auto& state = this->current;
        const auto gesture = state.gesture;
        const auto drag = state.drag;
        state.gesture.clear();
        state.drag = {};
        if (gesture == "brush" || gesture == "ramp") {
            return this->releaseHeightTool(gesture);
        }
        if (gesture == "paint") {
            return this->releaseTextureTool();
        }
        if (gesture == "texture") {
            return false;
        }
        if (gesture == "passability") {
            return this->releasePassabilityTool();
        }
        const auto nearest = this->pressHits.empty() ? 0 : this->pressHits.front();
        if (gesture.starts_with("press_polygon_") || gesture.starts_with("polygon_")) {
            const auto kind = gesture.substr(gesture.rfind('_') + 1);
            const auto grab = kind == "point"    ? PolygonTriggerGrab::point
                              : kind == "insert" ? PolygonTriggerGrab::insert
                                                 : PolygonTriggerGrab::move;
            return this->noted(this->polygonTriggerEditor.release(*this->document,
                                                                  state.polygonTriggerState,
                                                                  grab,
                                                                  Point{drag.x, drag.y}));
        }
        if (gesture == "press_pan" || gesture == "press_move") {
            // A click: the object under the cursor (the nearest), nothing when there is none. On the
            // ground with the polygon triggers drawn (the layer or the polygon tool): the polygon trigger
            // there; with only the water areas drawn (the water tool): the water area there.
            this->select(nearest != 0 ? Ids{nearest} : Ids{});
            if (nearest == 0) {
                auto& polygonTriggerState = state.polygonTriggerState;
                polygonTriggerState.point = -1;
                polygonTriggerState.selected.reset();
                if (state.waterAreasVisible() && this->pressAt) {
                    polygonTriggerState.selected =
                        this->polygonTriggerEditor.polygonAt(*this->document,
                                                             *this->pressAt,
                                                             !state.polygonTriggersVisible());
                }
            }
            return true;
        }
        if (gesture == "press_band") {
            auto selection = state.selection;
            if (nearest != 0) {
                if (this->selected(nearest)) {
                    std::erase(selection, nearest);
                } else {
                    selection.push_back(nearest);
                }
            }
            this->select(selection);
            return true;
        }
        if (gesture == "band") {
            auto selection = state.selection;
            selection.insert(selection.end(), band.begin(), band.end());
            this->select(selection);
            return true;
        }
        if (gesture == "move" && (drag.x != 0 || drag.y != 0) && !state.selection.empty()) {
            this->document->begin();
            for (const auto id: state.selection) {
                const auto* entry = this->document->find(id);
                this->document->move(id, entry->object.x + drag.x, entry->object.y + drag.y);
            }
            this->document->commit();
            return true;
        }
        return false;
    }

    bool MapEditor::releaseHeightTool(std::string_view gesture) {
        auto& state = this->current;
        if (gesture == "ramp") {
            const auto rampStart = state.rampStart;
            state.rampStart.reset();
            if (!rampStart) {
                return false;
            }
            const auto heightOutcome =
                this->heightEditor.ramp(*this->document, state.heightToolState, *rampStart, state.rampEnd);
            this->setNote(heightOutcome.note, heightOutcome.error ? "error" : "info");
            return heightOutcome.done;
        }
        if (!this->heightStroke) {
            return false;
        }
        const auto heightOutcome = this->heightEditor.endStroke(*this->document, *this->heightStroke);
        this->heightStroke.reset();
        this->document->commit();
        if (!heightOutcome.note.empty()) {
            this->setNote(heightOutcome.note, heightOutcome.error ? "error" : "info");
        }
        return heightOutcome.done;
    }

    bool MapEditor::apply(const HeightEdit& edit) {
        auto& state = this->current;
        if (const auto* useHeightTool = std::get_if<UseHeightTool>(&edit)) {
            static constexpr std::array<const char*, 5> names{"raise", "lower", "plateau", "smooth", "ramp"};
            state.tool = names.at(std::size_t(useHeightTool->heightTool));
            state.picker = false;
            state.pending.reset();
            state.roadStart.reset();
            this->setNote(useHeightTool->heightTool == HeightTool::ramp
                              ? "Press at one end of the ramp and release at the other"
                              : "Press and drag on the ground; the whole stroke is one undo step");
            return true;
        }
        if (this->heightEditor.configure(edit, state.heightToolState)) {
            return true;
        }
        if (this->heightStroke || this->textureStroke || this->passabilityStroke) {
            this->setNote("Finish the stroke first", "error");
            return false;
        }
        const auto heightOutcome = this->heightEditor.run(edit, *this->document, state.heightToolState);
        if (!heightOutcome.note.empty()) {
            this->setNote(heightOutcome.note, heightOutcome.error ? "error" : "info");
        }
        return heightOutcome.done;
    }

    bool MapEditor::noted(const TextureOutcome& textureOutcome) {
        if (!textureOutcome.note.empty()) {
            this->setNote(textureOutcome.note, textureOutcome.error ? "error" : "info");
        }
        return textureOutcome.done;
    }

    bool MapEditor::pressTextureTool(const std::optional<Point>& at) {
        auto& state = this->current;
        if (state.tool == "paint") {
            this->document->begin();
            this->textureStroke.emplace();
            const auto textureOutcome = this->textureEditor.beginStroke(*this->document,
                                                                        state.textureToolState,
                                                                        this->palette,
                                                                        *this->textureStroke);
            if (textureOutcome.error) {
                this->textureStroke.reset();
                this->document->commit();
                return this->noted(textureOutcome);
            }
            state.gesture = "paint";
            if (at) {
                this->textureEditor.applyBrush(*this->document, state.heightToolState, *this->textureStroke, *at);
            }
            return true;
        }
        state.gesture = "texture";
        if (!at) {
            this->setNote("Click on the map's ground", "error");
            return false;
        }
        if (state.tool == "eyedropper") {
            // WorldBuilder's EyedropperTool: the texture under the cursor becomes the one to paint with.
            const auto texture = this->textureEditor.textureAt(*this->document, *at);
            if (!texture) {
                this->setNote("No texture class there", "error");
                return false;
            }
            state.textureToolState.texture = *texture;
            this->setNote("Paint and Fill use " + *texture + " now");
            return true;
        }
        if (state.tool == "fill") {
            return this->noted(this->textureEditor.fill(*this->document,
                                                        PolygonPoint{at->x, at->y},
                                                        state.textureToolState.texture,
                                                        false,
                                                        this->palette));
        }
        if (state.tool == "cliff_texture") {
            return this->noted(this->textureEditor.cliffTexture(*this->document, PolygonPoint{at->x, at->y}));
        }
        return this->noted(this->textureEditor.blend(*this->document, PolygonPoint{at->x, at->y}, this->palette));
    }

    bool MapEditor::releaseTextureTool() {
        if (!this->textureStroke) {
            return false;
        }
        const auto textureOutcome = this->textureEditor.endStroke(*this->document, *this->textureStroke, this->palette);
        this->textureStroke.reset();
        this->document->commit();
        return this->noted(textureOutcome);
    }

    bool MapEditor::apply(const TextureEdit& edit) {
        auto& state = this->current;
        if (const auto* useTextureTool = std::get_if<UseTextureTool>(&edit)) {
            static constexpr std::array<const char*, 5> names{"paint", "fill", "eyedropper", "blend", "cliff_texture"};
            static constexpr std::array<const char*, 5> notes{
                "Press and drag on the ground to paint; the edges are blended when you release (one undo step)",
                "Click a region of one texture: it takes the texture to paint with",
                "Click the ground: its texture becomes the one to paint with",
                "Click a region of one texture: its edges are blended outward",
                "Click a cliff: its texture is stretched along the slope over the steep cells of that texture"};
            const auto index = std::size_t(useTextureTool->textureTool);
            state.tool = names.at(index);
            state.picker = false;
            state.pending.reset();
            state.roadStart.reset();
            this->setNote(notes.at(index));
            return true;
        }
        if (this->textureEditor.configure(edit, state.textureToolState)) {
            return true;
        }
        if (this->textureStroke || this->heightStroke || this->passabilityStroke) {
            this->setNote("Finish the stroke first", "error");
            return false;
        }
        return this->noted(this->textureEditor.run(edit, *this->document, state.textureToolState, this->palette));
    }

    bool MapEditor::releasePassabilityTool() {
        if (!this->passabilityStroke) {
            return false;
        }
        const auto passabilityOutcome = this->passabilityEditor.endStroke(*this->passabilityStroke);
        this->passabilityStroke.reset();
        this->document->commit();
        this->setNote(passabilityOutcome.note, passabilityOutcome.error ? "error" : "info");
        return passabilityOutcome.done;
    }

    bool MapEditor::apply(const PassabilityEdit& edit) {
        auto& state = this->current;
        if (std::holds_alternative<UsePassabilityTool>(edit)) {
            state.tool = "passability";
            state.picker = false;
            state.pending.reset();
            state.roadStart.reset();
            this->setNote("Press and drag on the ground: the cells under the brush become " +
                          std::string(state.passabilityToolState.passabilityMode == PassabilityMode::passable
                                          ? "passable"
                                          : "impassable") +
                          " (one undo step); red cells are impassable");
            return true;
        }
        if (this->passabilityEditor.configure(edit, state.passabilityToolState)) {
            return true;
        }
        if (this->textureStroke || this->heightStroke || this->passabilityStroke) {
            this->setNote("Finish the stroke first", "error");
            return false;
        }
        const auto passabilityOutcome = this->passabilityEditor.run(edit, *this->document, state.passabilityToolState);
        if (!passabilityOutcome.note.empty()) {
            this->setNote(passabilityOutcome.note, passabilityOutcome.error ? "error" : "info");
        }
        return passabilityOutcome.done;
    }

    bool MapEditor::apply(const commands::DeleteSelection&) {
        auto& state = this->current;
        if (state.roadStart) {
            state.roadStart.reset();
            this->setNote(state.tool == "bridge" ? "Bridge cancelled" : "Road cancelled");
            return true;
        }
        if (!state.polygonTriggerState.draft.empty()) {
            state.polygonTriggerState.draft.pop_back();
            this->setNote("Removed the last point of the polygon trigger being drawn");
            return true;
        }
        if (state.polygonTriggerState.selected) {
            return this->noted(this->polygonTriggerEditor.deleteSelected(*this->document, state.polygonTriggerState));
        }
        if (state.selection.empty()) {
            this->setNote("Nothing selected to delete");
            return false;
        }
        this->document->begin();
        for (const auto id: state.selection) {
            this->document->remove(id);  // a road point may have gone with its partner already
        }
        this->document->commit();
        return true;
    }

    bool MapEditor::apply(const commands::RotateSelection& edit) {
        const auto& selection = this->current.selection;
        if (selection.empty()) {
            this->setNote("Nothing selected to turn");
            return false;
        }
        // Several objects turn together about their middle, each by the same angle.
        const auto turn = float(edit.degrees * pi / 180);
        const auto c = std::cos(turn), s = std::sin(turn);
        const auto pivot = this->middle(selection);
        this->document->begin();
        for (const auto id: selection) {
            const auto object = this->document->find(id)->object;
            if (selection.size() > 1) {
                const float dx = object.x - pivot.x, dy = object.y - pivot.y;
                this->document->move(id, pivot.x + c * dx - s * dy, pivot.y + s * dx + c * dy);
            }
            this->document->rotate(id, object.angle + turn);
        }
        this->document->commit();
        return true;
    }

    std::vector<MapEditor::Clip> MapEditor::copy(const Ids& chosen, std::size_t& skipped) const {
        // Like WorldBuilder: both ends of a road segment when one is chosen, no waypoints (their
        // ids and links are the map's).
        Ids taken;
        skipped = 0;
        for (const auto& entry: this->document->objects()) {
            if (entry.id == 0 || entry.removed) {
                continue;
            }
            const auto partner = this->document->roadPartner(entry.id);
            const bool chosenHere = std::find(chosen.begin(), chosen.end(), entry.id) != chosen.end();
            const bool chosenPartner = partner != 0 && std::find(chosen.begin(), chosen.end(), partner) != chosen.end();
            if (!chosenHere && !chosenPartner) {
                continue;
            }
            if (this->document->waypointId(entry.id) != 0) {
                ++skipped;
                continue;
            }
            taken.push_back(entry.id);
        }
        const auto pivot = this->middle(taken);
        std::vector<Clip> clips;
        for (const auto id: taken) {
            const auto& object = this->document->find(id)->object;
            clips.push_back(Clip{object, object.x - pivot.x, object.y - pivot.y});
        }
        return clips;
    }

    bool MapEditor::paste(const std::vector<Clip>& clips, Point at, const char* what) {
        if (clips.empty()) {
            this->setNote("Nothing to paste: copy objects first");
            return false;
        }
        Ids placed;
        this->document->begin();
        for (const auto& clip: clips) {
            const auto& object = clip.object;
            placed.push_back(this->document->place(object.templateName,
                                                   at.x + clip.dx,
                                                   at.y + clip.dy,
                                                   object.angle,
                                                   "",
                                                   object.flags,
                                                   object.z,
                                                   &object.properties));
        }
        this->document->commit();
        this->select(placed);
        this->setNote(std::string(what) + " " + count(placed.size(), "object"));
        return true;
    }

    bool MapEditor::forSelection(const char* what, const std::function<bool(std::int64_t)>& edit) {
        if (this->current.selection.empty()) {
            this->setNote(std::string("Nothing selected to ") + what, "error");
            return false;
        }
        bool any = false;
        this->document->begin();
        for (const auto id: this->current.selection) {
            any = edit(id) || any;
        }
        this->document->commit();
        return any;
    }

    bool MapEditor::apply(const commands::PlaceObject& edit) {
        // What scripts and checks use: the angle in radians, any team.
        this->select({this->document->place(edit.templateName, edit.x, edit.y, edit.angle, edit.team)});
        return true;
    }

    bool MapEditor::apply(const commands::MoveObject& edit) {
        if (!this->document->move(edit.id, edit.x, edit.y)) {
            this->setNote("No such object", "error");
            return false;
        }
        return true;
    }

    bool MapEditor::apply(const commands::RotateObject& edit) {
        if (!this->document->rotate(edit.id, edit.angle)) {
            this->setNote("No such object", "error");
            return false;
        }
        return true;
    }

    bool MapEditor::apply(const commands::DeleteObject& edit) {
        if (!this->document->remove(edit.id)) {
            this->setNote("No such object", "error");
            return false;
        }
        return true;
    }

    bool MapEditor::undoOrRedo(bool undo) {
        if (!(undo ? this->document->undo() : this->document->redo())) {
            this->setNote(undo ? "Nothing to undo" : "Nothing to redo");
            return false;
        }
        // What the step changed becomes the selection (nothing after undoing a placement).
        Ids changed;
        for (const auto id: this->document->lastChanged()) {
            if (this->document->find(id)) {
                changed.push_back(id);
            }
        }
        this->select(changed.empty() ? this->current.selection : changed);
        auto& polygonTriggerState = this->current.polygonTriggerState;
        if (changed.empty() && this->document->lastChangedPolygons() && this->document->lastPolygonId() != 0) {
            polygonTriggerState.selected = this->document->lastPolygonId();
            polygonTriggerState.point = -1;
        }
        this->polygonTriggerEditor.prune(*this->document, polygonTriggerState);
        return true;
    }

    bool MapEditor::apply(const commands::Undo&) {
        return this->undoOrRedo(true);
    }

    bool MapEditor::apply(const commands::Redo&) {
        return this->undoOrRedo(false);
    }

    bool MapEditor::apply(const commands::Copy&) {
        std::size_t skipped = 0;
        auto clips = this->copy(this->current.selection, skipped);
        if (clips.empty()) {
            this->setNote(skipped > 0 ? "Waypoints are not copied" : "Nothing selected to copy", "error");
            return false;
        }
        this->clipboard = std::move(clips);
        this->setNote("Copied " + count(this->clipboard.size(), "object") +
                      (skipped > 0 ? " (waypoints are not copied)" : ""));
        return true;
    }

    bool MapEditor::apply(const commands::Paste& edit) {
        return this->paste(this->clipboard, edit.at.value_or(this->center), "Pasted");
    }

    bool MapEditor::apply(const commands::Duplicate&) {
        std::size_t skipped = 0;
        const auto clips = this->copy(this->current.selection, skipped);
        if (clips.empty()) {
            this->setNote(skipped > 0 ? "Waypoints are not duplicated" : "Nothing selected to duplicate", "error");
            return false;
        }
        const auto at = this->middle(this->current.selection);
        return this->paste(clips, Point{at.x + duplicateOffset, at.y - duplicateOffset}, "Duplicated");
    }

    bool MapEditor::apply(const commands::Cancel&) {
        auto& state = this->current;
        if (state.gesture == "move" || state.gesture.starts_with("polygon_") ||
            state.gesture.starts_with("press_polygon_")) {
            state.gesture.clear();
            state.drag = {};
        }
        state.picker = false;
        state.pending.reset();
        state.roadStart.reset();
        state.polygonTriggerState.draft.clear();
        return true;
    }

    bool MapEditor::apply(const commands::SelectAll&) {
        Ids all;
        for (const auto& entry: this->document->objects()) {
            if (entry.id != 0 && !entry.removed) {
                all.push_back(entry.id);
            }
        }
        this->select(std::move(all));
        return true;
    }

    bool MapEditor::apply(const commands::UseObjectTool&) {
        auto& state = this->current;
        state.tool = "object";
        state.picker = false;
        state.pending.reset();
        state.roadStart.reset();
        return true;
    }

    bool MapEditor::apply(const commands::ChooseTemplate& edit) {
        auto& state = this->current;
        state.tool = "object";
        state.templateName = edit.templateName;
        state.picker = false;
        state.roadStart.reset();
        if (state.pending && this->document) {
            const auto at = *state.pending;
            state.pending.reset();
            this->placeAt(at);
        }
        return true;
    }

    bool MapEditor::apply(const commands::UseWaypointTool&) {
        auto& state = this->current;
        state.tool = "waypoint";
        state.picker = false;
        state.pending.reset();
        state.roadStart.reset();
        return true;
    }

    bool MapEditor::apply(const commands::UseRoadTool& edit) {
        auto& state = this->current;
        state.tool = edit.bridge ? "bridge" : "road";
        // Without a type: the one chosen before if it fits, else the first of Roads.ini.
        if (!edit.type.empty()) {
            state.roadType = edit.type;
        } else if (this->game.roadKind(state.roadType) != (edit.bridge ? RoadKind::bridge : RoadKind::road)) {
            state.roadType = this->game.firstRoad(edit.bridge);
        }
        state.picker = false;
        state.pending.reset();
        state.roadStart.reset();
        return true;
    }

    bool MapEditor::apply(const commands::SetPlacementOwner& edit) {
        if (this->document && std::find(this->teams.begin(), this->teams.end(), edit.team) == this->teams.end()) {
            this->setNote("This map has no team " + edit.team, "error");
            return false;
        }
        this->current.team = edit.team;
        return true;
    }

    bool MapEditor::apply(const commands::SetPlacementAngle& edit) {
        this->current.angle = edit.degrees;
        return true;
    }

    bool MapEditor::apply(const commands::ShowPicker&) {
        this->current.picker = true;
        return true;
    }

    bool MapEditor::apply(const commands::CancelPlacement&) {
        auto& state = this->current;
        state.picker = false;
        state.pending.reset();
        state.roadStart.reset();
        return true;
    }

    bool MapEditor::apply(const commands::ClearNote&) {
        this->setNote("");
        return true;
    }

    bool MapEditor::apply(const commands::SetSelection& edit) {
        this->select(edit.ids);
        return true;
    }

    bool MapEditor::apply(const commands::SetOwner& edit) {
        if (std::find(this->teams.begin(), this->teams.end(), edit.team) == this->teams.end()) {
            this->setNote("This map has no team " + edit.team, "error");
            return false;
        }
        const DictValue owner{"originalOwner", AsciiText{edit.team}};
        return this->forSelection("give an owner", [&](std::int64_t id) {
            return this->document->setProperty(id, owner);
        });
    }

    bool MapEditor::apply(const commands::SetHeight& edit) {
        const bool done = this->forSelection("raise", [&](std::int64_t id) {
            return this->document->setHeight(id, edit.z);
        });
        if (!done && !this->current.selection.empty()) {
            this->setNote("The game drops objects that far from the ground", "error");
        }
        return done;
    }

    bool MapEditor::apply(const commands::SetAngle& edit) {
        const auto angle = float(edit.degrees * pi / 180);
        return this->forSelection("turn", [&](std::int64_t id) {
            return this->document->rotate(id, angle);
        });
    }

    bool MapEditor::apply(const commands::SetProperty& edit) {
        if (edit.value.key == "objectForSide" && !std::holds_alternative<AsciiText>(edit.value.data)) {
            // The game reads it as an ASCII string (a PlayerTemplate Side).
            this->setNote("objectForSide is a string: the side the object is for, such as America", "error");
            return false;
        }
        return this->forSelection("change", [&](std::int64_t id) {
            return this->document->setProperty(id, edit.value);
        });
    }

    bool MapEditor::apply(const commands::UnsetProperty& edit) {
        return this->forSelection("change", [&](std::int64_t id) {
            return this->document->removeProperty(id, edit.key);
        });
    }

    bool MapEditor::apply(const SetWorldInfo& edit) {
        const auto& value = edit.value;
        if (!this->document->hasWorldInfoChunk()) {
            this->setNote("This map file has no WorldInfo chunk", "error");
            return false;
        }
        if (value.key == "mapName") {
            // The engine reads it as an AsciiString and looks it up as a string label.
            const auto* text = std::get_if<AsciiText>(&value.data);
            if (!text) {
                this->setNote("mapName is a string (an ASCII label such as MAP:MyMap)", "error");
                return false;
            }
            const bool plain = std::all_of(text->text.begin(), text->text.end(), [](char character) {
                return character >= 0x20 && character < 0x7F;
            });
            if (!plain) {
                this->setNote("mapName is a label of plain ASCII letters on one line, such as MAP:MyMap", "error");
                return false;
            }
        }
        if (!this->document->setWorldInfo(value)) {
            this->setNote("WorldInfo's " + value.key + " is " + value.toString() + " already");
            return false;
        }
        this->setNote("WorldInfo: " + value.key + " = " + value.toString());
        return true;
    }

    bool MapEditor::apply(const UnsetWorldInfo& edit) {
        if (!this->document->removeWorldInfo(edit.key)) {
            this->setNote("WorldInfo has no " + edit.key, "error");
            return false;
        }
        this->setNote("WorldInfo: " + edit.key + " removed");
        return true;
    }

    bool MapEditor::apply(const commands::LinkWaypoints&) {
        const auto& selection = this->current.selection;
        if (selection.size() != 2 || this->document->waypointId(selection[0]) == 0 ||
            this->document->waypointId(selection[1]) == 0) {
            this->setNote("Select two waypoints to link", "error");
            return false;
        }
        return this->document->toggleLink(selection[0], selection[1]);
    }

    bool MapEditor::apply(const commands::ShowSide& edit) {
        auto& state = this->current;
        if (state.sideShown == edit.side) {
            return false;
        }
        state.sideShown = edit.side;
        // The objects it hides leave the selection.
        this->prune();
        this->setNote(edit.side.empty() ? "Objects of every side shown"
                                        : "Objects for " + edit.side + " and for every side shown");
        return true;
    }

    bool MapEditor::noted(const PolygonTriggerOutcome& polygonTriggerOutcome) {
        if (!polygonTriggerOutcome.note.empty() || polygonTriggerOutcome.error) {
            this->setNote(polygonTriggerOutcome.note, polygonTriggerOutcome.error ? "error" : "info");
        }
        return polygonTriggerOutcome.done;
    }

    bool MapEditor::apply(const PolygonTriggerEdit& edit) {
        auto& state = this->current;
        if (const auto* showPolygonTriggers = std::get_if<ShowPolygonTriggers>(&edit)) {
            state.polygonTriggerState.shown = showPolygonTriggers->shown;
            return true;
        }
        if (std::holds_alternative<UsePolygonTriggerTool>(edit)) {
            state.tool = "polygon";
            state.picker = false;
            state.pending.reset();
            state.roadStart.reset();
            this->setNote("Right-click the polygon trigger's points on the ground; right-click the first one (or "
                          "Close) to make it");
            return true;
        }
        const bool wasSelected = state.polygonTriggerState.selected.has_value();
        const bool done = this->noted(this->polygonTriggerEditor.run(edit, *this->document, state.polygonTriggerState));
        if (state.polygonTriggerState.selected && (!wasSelected || done)) {
            this->select({});  // a polygon trigger selected: no objects
        }
        return done;
    }

    bool MapEditor::apply(const WaterEdit& edit) {
        auto& state = this->current;
        if (std::holds_alternative<UseWaterTool>(edit)) {
            state.tool = "water";
            state.picker = false;
            state.pending.reset();
            state.roadStart.reset();
            this->setNote(state.waterToolState.waterToolMode == WaterToolMode::fill
                              ? "Right-click the ground under the water: the water area is traced where its height "
                                "meets the ground"
                              : "Right-click the water area's points on the ground; right-click the first one (or "
                                "Close) to make it");
            return true;
        }
        if (const auto* chooseWaterToolMode = std::get_if<ChooseWaterToolMode>(&edit)) {
            state.waterToolState.waterToolMode = chooseWaterToolMode->waterToolMode;
            state.polygonTriggerState.draft.clear();
            return true;
        }
        if (const auto* setWaterToolHeight = std::get_if<SetWaterToolHeight>(&edit)) {
            state.waterToolState.height = this->waterEditor.wholeHeight(setWaterToolHeight->height);
            return true;
        }
        const bool wasSelected = state.polygonTriggerState.selected.has_value();
        const bool done = this->noted(this->waterEditor.run(edit, *this->document, state.polygonTriggerState));
        if (state.polygonTriggerState.selected && (!wasSelected || done)) {
            this->select({});  // a water area selected: no objects
        }
        return done;
    }

    bool MapEditor::apply(const ImportScripts& edit) {
        const auto scriptsImportOutcome = this->scriptsImporter.run(edit, *this->document);
        this->setNote(scriptsImportOutcome.note, scriptsImportOutcome.refused ? "error" : "info");
        return scriptsImportOutcome.done;
    }

    bool MapEditor::apply(const StartPositionEdit& edit) {
        const auto startPositionOutcome = this->startPositionEditor.run(edit, *this->document);
        if (!startPositionOutcome.note.empty() || startPositionOutcome.error) {
            this->setNote(startPositionOutcome.note, startPositionOutcome.error ? "error" : "info");
        }
        if (startPositionOutcome.done && startPositionOutcome.waypoint != 0) {
            this->select({startPositionOutcome.waypoint});  // the start position placed or moved (if shown)
        }
        return startPositionOutcome.done;
    }

    bool MapEditor::run(const commands::Edit& edit) {
        auto& state = this->current;
        this->noteSet = false;
        const auto toolBefore = state.tool;
        const auto revision = this->document ? this->document->revision() : 0;
        bool done = false;
        if (!this->document && commands::needsMap(edit)) {
            this->setNote("No map is open", "error");
        } else {
            done = std::visit(
                [this](const auto& command) {
                    return this->apply(command);
                },
                edit);
        }
        if (state.tool != toolBefore && !this->noteSet && !state.note.empty()) {
            this->setNote("");  // the hint of the tool left behind goes with it
        }
        if (this->document && this->document->revision() != revision) {
            this->prune();
            if (!this->noteSet && !state.note.empty()) {
                this->setNote("");  // a note lasts until the map changes
            }
        }
        auto& polygonTriggerState = state.polygonTriggerState;
        const bool drawing = state.tool == "polygon" ||
                             (state.tool == "water" && state.waterToolState.waterToolMode == WaterToolMode::area);
        if (!drawing || state.tool != toolBefore) {
            polygonTriggerState.draft.clear();
        }
        if (state.tool != toolBefore && (toolBefore == "polygon" || toolBefore == "water") &&
            polygonTriggerState.selected) {
            // The polygon (or water) tool left: when what it selected is not drawn any more, none stays
            // selected (WorldBuilder's PolygonTool::deactivate).
            const auto* selected =
                this->document ? this->document->findPolygon(*polygonTriggerState.selected) : nullptr;
            const bool drawn =
                state.polygonTriggersVisible() || (state.waterAreasVisible() && selected != nullptr && selected->water);
            if (!drawn) {
                polygonTriggerState.selected.reset();
                polygonTriggerState.point = -1;
            }
        }
        // What the points being drawn make: a water area at the tool's height with the water tool.
        polygonTriggerState.draftWater.reset();
        if (state.tool == "water") {
            polygonTriggerState.draftWater = state.waterToolState.height;
        }
        state.clipboardCount = this->clipboard.size();
        return done;
    }
}
