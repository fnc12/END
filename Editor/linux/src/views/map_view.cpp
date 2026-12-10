#include "views/map_view.h"

#include "core/command_text.h"
#include "core/number_text.h"
#include "model/tool_kinds.h"

#include <gdk/gdkkeysyms.h>
#include <gdkmm/surface.h>
#include <pangomm/layout.h>

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace end_editor::client {

    namespace {
        void roundedRectangle(const Cairo::RefPtr<Cairo::Context>& cairo,
                              double x,
                              double y,
                              double width,
                              double height,
                              double radius) {
            cairo->begin_new_sub_path();
            cairo->arc(x + width - radius, y + radius, radius, -M_PI / 2, 0);
            cairo->arc(x + width - radius, y + height - radius, radius, 0, M_PI / 2);
            cairo->arc(x + radius, y + height - radius, radius, M_PI / 2, M_PI);
            cairo->arc(x + radius, y + radius, radius, M_PI, 3 * M_PI / 2);
            cairo->close_path();
        }
    }

    MapView::MapView(EditorModel& editorModel) :
        editorModel(editorModel),
        mapRenderer(editorModel.mapScene, editorModel.mapModels, editorModel.mapModelTextures) {
        this->set_name("map.view");
        this->area.set_has_depth_buffer(true);
        this->area.set_required_version(3, 3);
        this->area.set_auto_render(false);
        this->area.set_hexpand(true);
        this->area.set_vexpand(true);
        this->area.signal_realize().connect(sigc::mem_fun(*this, &MapView::realize));
        this->area.signal_unrealize().connect(sigc::mem_fun(*this, &MapView::unrealize), false);
        this->area.signal_render().connect(sigc::mem_fun(*this, &MapView::render), false);
        this->set_child(this->area);
        this->labels.set_can_target(false);
        this->labels.set_draw_func(sigc::mem_fun(*this, &MapView::drawLabels));
        this->add_overlay(this->labels);
        this->set_focusable(true);
        this->set_hexpand(true);
        this->set_vexpand(true);

        auto leftDrag = Gtk::GestureDrag::create();
        leftDrag->set_button(GDK_BUTTON_PRIMARY);
        leftDrag->signal_drag_begin().connect([this, gesture = leftDrag.get()](double x, double y) {
            this->grab_focus();
            this->press(glm::vec2(x, y), gesture->get_current_event_state(), false);
        });
        leftDrag->signal_drag_update().connect([this, gesture = leftDrag.get()](double offsetX, double offsetY) {
            double startX = 0;
            double startY = 0;
            gesture->get_start_point(startX, startY);
            this->dragTo(glm::vec2(startX + offsetX, startY + offsetY));
        });
        leftDrag->signal_drag_end().connect([this, gesture = leftDrag.get()](double offsetX, double offsetY) {
            double startX = 0;
            double startY = 0;
            gesture->get_start_point(startX, startY);
            this->release(glm::vec2(startX + offsetX, startY + offsetY));
        });
        this->add_controller(leftDrag);

        // The middle button turns the camera like Alt-drag (window managers often take Alt-drag for themselves).
        auto middleDrag = Gtk::GestureDrag::create();
        middleDrag->set_button(GDK_BUTTON_MIDDLE);
        middleDrag->signal_drag_begin().connect([this, gesture = middleDrag.get()](double x, double y) {
            this->grab_focus();
            this->press(glm::vec2(x, y), gesture->get_current_event_state(), true);
        });
        middleDrag->signal_drag_update().connect([this, gesture = middleDrag.get()](double offsetX, double offsetY) {
            double startX = 0;
            double startY = 0;
            gesture->get_start_point(startX, startY);
            this->dragTo(glm::vec2(startX + offsetX, startY + offsetY));
        });
        middleDrag->signal_drag_end().connect([this, gesture = middleDrag.get()](double offsetX, double offsetY) {
            double startX = 0;
            double startY = 0;
            gesture->get_start_point(startX, startY);
            this->release(glm::vec2(startX + offsetX, startY + offsetY));
        });
        this->add_controller(middleDrag);

        auto rightButton = Gtk::GestureClick::create();
        rightButton->set_button(GDK_BUTTON_SECONDARY);
        rightButton->signal_pressed().connect([this](int, double x, double y) {
            this->grab_focus();
            this->pressed.emit();
            // A click outside the open object picker closes it (and only that).
            if (this->editorModel.mapEditorRow.picker) {
                this->editorModel.send("placement.cancel");
                return;
            }
            const glm::vec2 point(x, y);
            this->editorModel.send("map.click_right\t" + this->groundArgument(point) + "\t" +
                                   this->hitsArgument(point) + this->pickRadiusArgument(point));
        });
        this->add_controller(rightButton);

        auto motion = Gtk::EventControllerMotion::create();
        this->pointerConnections.push_back(motion->signal_motion().connect([this](double x, double y) {
            const auto ground = this->ground(glm::vec2(x, y));
            if (ground) {
                this->editorModel.cursorGround = std::array<float, 2>{ground->x, ground->y};
            } else {
                this->editorModel.cursorGround.reset();
            }
            if (isHeightTool(this->editorModel.mapEditorRow.tool) ||
                isTextureTool(this->editorModel.mapEditorRow.tool)) {
                this->area.queue_render();
            }
        }));
        this->pointerConnections.push_back(motion->signal_leave().connect([this] {
            this->editorModel.cursorGround.reset();
            this->area.queue_render();
        }));
        this->add_controller(motion);

        auto scroll = Gtk::EventControllerScroll::create();
        scroll->set_flags(Gtk::EventControllerScroll::Flags::VERTICAL);
        scroll->signal_scroll().connect(
            [this, scroll = scroll.get()](double, double deltaY) {
                double x = 0;
                double y = 0;
                const auto event = scroll->get_current_event();
                if (!event || !event->get_position(x, y)) {
                    x = this->size().x / 2;
                    y = this->size().y / 2;
                }
                // A wheel notch zooms by 10% at the cursor.
                this->mapRenderer.mapCamera.zoom(float(1 + deltaY * 0.1),
                                                 glm::vec2(x, y),
                                                 this->size(),
                                                 this->editorModel.mapScene);
                this->area.queue_render();
                this->labels.queue_draw();
                return true;
            },
            true);
        this->add_controller(scroll);

        auto keys = Gtk::EventControllerKey::create();
        keys->signal_key_pressed().connect(sigc::mem_fun(*this, &MapView::key), false);
        this->add_controller(keys);
    }

    MapView::~MapView() {
        for (auto& connection: this->pointerConnections) {
            connection.disconnect();
        }
    }

    MapRenderer& MapView::renderer() {
        return this->mapRenderer;
    }

    Gtk::GLArea& MapView::glArea() {
        return this->area;
    }

    glm::vec2 MapView::size() const {
        return {float(this->area.get_width()), float(this->area.get_height())};
    }

    void MapView::realize() {
        this->area.make_current();
        if (this->area.has_error()) {
            this->glError = "OpenGL is not available";
            return;
        }
        try {
            this->mapRenderer.realize();
        } catch (const std::exception& exception) {
            this->glError = exception.what();
            std::cerr << "END Editor: " << exception.what() << '\n';
            return;
        }
        // A second context of the view's display for the upload thread (GDK's contexts of a display share their objects).
        // END_EDITOR_GL_UPLOAD_THREAD=0 keeps the uploads on the UI thread.
        const char* uploadThread = std::getenv("END_EDITOR_GL_UPLOAD_THREAD");
        if (uploadThread == nullptr || std::string_view(uploadThread) != "0") {
            try {
                auto context = this->area.get_native()->get_surface()->create_gl_context();
                context->set_required_version(3, 3);
                context->realize();
                this->uploader.emplace(context);
                this->mapRenderer.setUploader(
                    &*this->uploader,
                    [this] {
                        this->area.make_current();
                    },
                    [this] {
                        this->area.queue_render();
                    });
            } catch (const Glib::Error& error) {
                std::cerr << "END Editor: no upload thread (" << error.what() << "), uploads on the UI thread\n";
            }
            this->area.make_current();
        }
    }

    void MapView::unrealize() {
        this->mapRenderer.setUploader(nullptr, {}, {});
        this->uploader.reset();
        this->area.make_current();
        if (!this->area.has_error()) {
            this->mapRenderer.unrealize();
        }
    }

    bool MapView::render(const Glib::RefPtr<Gdk::GLContext>&) {
        this->mapRenderer.setOverlay(this->overlay());
        const int scale = this->area.get_scale_factor();
        this->mapRenderer.render(this->area.get_width() * scale, this->area.get_height() * scale);
        ++this->framesDrawn;
        this->labels.queue_draw();
        return true;
    }

    void MapView::refresh(const ChangeSet& changeSet) {
        if (this->mapRenderer.shownSceneKey() != this->editorModel.mapScene.key &&
            !this->editorModel.mapScene.isEmpty() && changeSet.has(Change::map)) {
            this->mapRenderer.mapCamera.frame(this->editorModel.mapScene);
        }
        this->area.queue_render();
        this->labels.queue_draw();
    }

    MapOverlay MapView::overlay() const {
        const auto& row = this->editorModel.mapEditorRow;
        MapOverlay mapOverlay;
        mapOverlay.selection = this->editorModel.selection;
        mapOverlay.gesture = row.gesture;
        mapOverlay.drag = glm::vec2(row.dragX, row.dragY);
        if (row.roadStart) {
            mapOverlay.roadStart = glm::vec2(row.roadX, row.roadY);
        }
        if (row.pending) {
            mapOverlay.pending = glm::vec2(row.pendingX, row.pendingY);
        }
        mapOverlay.polygonsVisible = row.polygonsVisible;
        mapOverlay.waterVisible = row.waterAreasVisible;
        if (row.polygonSelected) {
            mapOverlay.selectedPolygon = row.polygon;
        }
        mapOverlay.selectedPoint = row.polygonPoint;
        mapOverlay.polygonPress = glm::vec2(row.polygonPressX, row.polygonPressY);
        for (const auto& point: this->editorModel.polygonDraft) {
            mapOverlay.draft.emplace_back(point.x, point.y);
        }
        const auto& cursor = this->editorModel.cursorGround;
        if (isHeightTool(row.tool) && row.tool != "ramp" && cursor) {
            mapOverlay.brush = BrushFeedback{glm::vec2(cursor->at(0), cursor->at(1)),
                                             float(row.brushWidth) / 2,
                                             float(row.brushFeather),
                                             row.brushShape == "square"};
        } else if (isTextureTool(row.tool) && cursor) {
            // The cells a texture tool works on: Paint's and the Passability brush's brush (its width in whole cells,
            // centered like the core's PaintBrush), the one cell a click of the others picks.
            const bool brush = row.tool == "paint" || row.tool == "passability";
            const int cells = brush ? std::max(1, int(std::lround(row.brushWidth / 10))) : 1;
            const glm::vec2 ground(cursor->at(0), cursor->at(1));
            glm::vec2 middle;
            if (cells % 2 == 1) {
                middle = (glm::floor(ground / 10.0f) + 0.5f) * 10.0f;
            } else {
                middle = glm::floor(ground / 10.0f + 0.5f) * 10.0f;
            }
            mapOverlay.brush = BrushFeedback{middle, float(cells) * 5, 0, !brush || row.brushShape == "square"};
        }
        if (row.tool == "ramp" && row.rampActive) {
            mapOverlay.ramp = RampFeedback{glm::vec2(row.rampX0, row.rampY0),
                                           glm::vec2(row.rampX1, row.rampY1),
                                           float(row.rampWidth)};
        }
        mapOverlay.passability = row.passabilityVisible;
        return mapOverlay;
    }

    void MapView::drawLabels(const Cairo::RefPtr<Cairo::Context>& cairo, int width, int height) {
        if (!this->glError.empty()) {
            auto layout = this->create_pango_layout("The map view needs OpenGL 3.3: " + this->glError);
            cairo->set_source_rgb(0.9, 0.4, 0.4);
            cairo->move_to(12, 12);
            layout->show_in_cairo_context(cairo);
            return;
        }
        if (this->editorModel.mapState != "ready" ||
            this->mapRenderer.shownSceneKey() != this->editorModel.mapScene.key) {
            return;
        }
        const glm::vec2 viewSize{float(width), float(height)};
        // The polygon trigger names: a dark see-through pill, the text in its layer color.
        for (const auto& label: this->mapRenderer.placePolygonLabels(viewSize)) {
            auto layout = this->create_pango_layout(label.text.empty() ? "(no name)" : label.text);
            Pango::FontDescription font = layout->get_context()->get_font_description();
            font.set_weight(Pango::Weight::SEMIBOLD);
            font.set_size(9 * PANGO_SCALE);
            layout->set_font_description(font);
            int textWidth = 0;
            int textHeight = 0;
            layout->get_pixel_size(textWidth, textHeight);
            const double boxWidth = textWidth + 12;
            const double boxHeight = 20;
            const double x = label.anchor.x - std::floor(boxWidth / 2);
            const double y = label.anchor.y - std::floor(boxHeight / 2);
            roundedRectangle(cairo, x, y, boxWidth, boxHeight, 6);
            cairo->set_source_rgba(0, 0, 0, 0.6);
            cairo->fill();
            cairo->set_source_rgb(((label.color >> 16) & 0xFF) / 255.0,
                                  ((label.color >> 8) & 0xFF) / 255.0,
                                  (label.color & 0xFF) / 255.0);
            cairo->move_to(x + 6, y + (boxHeight - textHeight) / 2);
            layout->show_in_cairo_context(cairo);
        }
        // The start labels: a pill in the start position's color with "Start" and a big number, and a pointer down
        // to the waypoint.
        if (this->mapRenderer.showMarkers) {
            for (const auto& label: this->mapRenderer.placeStartLabels(viewSize)) {
                const double red = ((label.color >> 16) & 0xFF) / 255.0;
                const double green = ((label.color >> 8) & 0xFF) / 255.0;
                const double blue = (label.color & 0xFF) / 255.0;
                const double luminance = 0.299 * red + 0.587 * green + 0.114 * blue;
                auto word = this->create_pango_layout("Start ");
                Pango::FontDescription wordFont = word->get_context()->get_font_description();
                wordFont.set_weight(Pango::Weight::SEMIBOLD);
                wordFont.set_size(9 * PANGO_SCALE);
                word->set_font_description(wordFont);
                auto number = this->create_pango_layout(std::to_string(label.start));
                Pango::FontDescription numberFont = wordFont;
                numberFont.set_weight(Pango::Weight::HEAVY);
                numberFont.set_size(14 * PANGO_SCALE);
                number->set_font_description(numberFont);
                int wordWidth = 0;
                int wordHeight = 0;
                int numberWidth = 0;
                int numberHeight = 0;
                word->get_pixel_size(wordWidth, wordHeight);
                number->get_pixel_size(numberWidth, numberHeight);
                const double pillHeight = 26;
                const double pointer = 7;
                const double pillWidth = wordWidth + numberWidth + 18;
                const double x = label.anchor.x - std::floor(pillWidth / 2);
                const double y = label.anchor.y - pointer - pillHeight;
                roundedRectangle(cairo, x, y, pillWidth, pillHeight, pillHeight / 2);
                cairo->move_to(label.anchor.x - 6, y + pillHeight - 1);
                cairo->line_to(label.anchor.x, label.anchor.y);
                cairo->line_to(label.anchor.x + 6, y + pillHeight - 1);
                cairo->close_path();
                cairo->set_source_rgba(0, 0, 0, 0.75);
                cairo->set_line_width(3);
                cairo->set_line_join(Cairo::Context::LineJoin::ROUND);
                cairo->stroke_preserve();
                cairo->set_source_rgb(red, green, blue);
                cairo->fill();
                if (luminance > 0.6) {
                    cairo->set_source_rgb(0.08, 0.08, 0.08);
                } else {
                    cairo->set_source_rgb(1, 1, 1);
                }
                const double textX = x + (pillWidth - wordWidth - numberWidth) / 2;
                const double numberY = y + (pillHeight - numberHeight) / 2;
                const double wordBaseline = double(word->get_baseline()) / PANGO_SCALE;
                const double numberBaseline = double(number->get_baseline()) / PANGO_SCALE;
                cairo->move_to(textX, numberY + numberBaseline - wordBaseline);
                word->show_in_cairo_context(cairo);
                cairo->move_to(textX + wordWidth, numberY);
                number->show_in_cairo_context(cairo);
            }
        }
        // The rubber band: a see-through rectangle with an outline in the accent color.
        if (this->band && this->editorModel.mapEditorRow.gesture == "band") {
            const auto low = glm::min(this->band->first, this->band->second);
            const auto high = glm::max(this->band->first, this->band->second);
            cairo->rectangle(low.x + 0.5, low.y + 0.5, high.x - low.x, high.y - low.y);
            cairo->set_source_rgba(0.21, 0.52, 0.89, 0.15);
            cairo->fill_preserve();
            cairo->set_source_rgba(0.21, 0.52, 0.89, 1);
            cairo->set_line_width(1);
            cairo->stroke();
        }
    }

    std::optional<glm::vec2> MapView::ground(glm::vec2 point) const {
        if (this->mapRenderer.shownSceneKey() != this->editorModel.mapScene.key) {
            return std::nullopt;
        }
        if (const auto found =
                this->mapRenderer.mapCamera.groundPoint(point, this->size(), this->editorModel.mapScene)) {
            return glm::vec2(found->x, found->y);
        }
        return std::nullopt;
    }

    std::string MapView::groundArgument(glm::vec2 point) const {
        if (const auto found = this->ground(point)) {
            return NumberText{}.format(found->x) + "\t" + NumberText{}.format(found->y);
        }
        return "\t";
    }

    std::string MapView::hitsArgument(glm::vec2 point) {
        std::string text;
        for (const auto id: this->mapRenderer.hits(point, this->size())) {
            if (!text.empty()) {
                text.push_back(',');
            }
            text += std::to_string(id);
        }
        return text;
    }

    std::string MapView::pickRadiusArgument(glm::vec2 point) const {
        // How far 8 points of the view reach on the ground under the cursor: what counts as on a polygon trigger's
        // point or edge.
        const auto here = this->ground(point);
        const auto there = this->ground(point + glm::vec2(8, 0));
        if (!here || !there) {
            return "";
        }
        return "\t" + NumberText{}.format(std::max(glm::distance(*here, *there), 1.0f));
    }

    std::string MapView::modifiersArgument(Gdk::ModifierType modifiers, bool middle) const {
        std::string names;
        const auto add = [&names](const char* name) {
            if (!names.empty()) {
                names.push_back(',');
            }
            names += name;
        };
        if ((modifiers & Gdk::ModifierType::SHIFT_MASK) == Gdk::ModifierType::SHIFT_MASK) {
            add("shift");
        }
        if (middle || (modifiers & Gdk::ModifierType::ALT_MASK) == Gdk::ModifierType::ALT_MASK) {
            add("alt");
        }
        if ((modifiers & Gdk::ModifierType::CONTROL_MASK) == Gdk::ModifierType::CONTROL_MASK) {
            add("cmd");
        }
        return names;
    }

    void MapView::press(glm::vec2 point, Gdk::ModifierType modifiers, bool middle) {
        this->pressed.emit();
        if (this->editorModel.mapEditorRow.picker) {
            this->editorModel.send("placement.cancel");
            return;
        }
        this->downPoint = point;
        this->lastPoint = point;
        this->dragged = false;
        if (this->heldRelease) {
            // The press before is still not answered: it ends first.
            auto release = std::move(this->heldRelease);
            this->heldRelease = {};
            release();
        }
        this->pressRun = false;
        const int serial = ++this->pressSerial;
        this->heldMoves.clear();
        this->editorModel.send("map.press\t" + this->groundArgument(point) + "\t" +
                                   this->modifiersArgument(modifiers, middle) + "\t" + this->hitsArgument(point) +
                                   this->pickRadiusArgument(point),
                               [this, serial](std::string_view) {
                                   if (serial != this->pressSerial) {
                                       return;
                                   }
                                   this->pressRun = true;
                                   this->moveCamera();
                                   if (this->heldRelease) {
                                       auto release = std::move(this->heldRelease);
                                       this->heldRelease = {};
                                       release();
                                   }
                               });
    }

    void MapView::rightClick(glm::vec2 point) {
        this->pressed.emit();
        // A click outside the open object picker closes it (and only that).
        if (this->editorModel.mapEditorRow.picker) {
            this->editorModel.send("placement.cancel");
            return;
        }
        this->editorModel.send("map.click_right\t" + this->groundArgument(point) + "\t" + this->hitsArgument(point) +
                               this->pickRadiusArgument(point));
    }

    bool MapView::pressAnswered() const {
        return this->pressRun && !this->heldRelease;
    }

    void MapView::moveCamera() {
        // The gesture is the core's answer to the press: a pan or a turn waits for it, then takes the moves one by
        // one, as they came.
        const auto& gesture = this->editorModel.mapEditorRow.gesture;
        for (const auto& delta: this->heldMoves) {
            if (gesture == "pan") {
                this->mapRenderer.mapCamera.pan(delta.x, delta.y, this->size().y);
            } else if (gesture == "orbit") {
                this->mapRenderer.mapCamera.rotate(delta.x, delta.y);
            }
        }
        this->heldMoves.clear();
        this->area.queue_render();
    }

    void MapView::dragTo(glm::vec2 point) {
        const auto ground = this->ground(point);
        if (ground) {
            this->editorModel.cursorGround = std::array<float, 2>{ground->x, ground->y};
        }
        if (!this->downPoint) {
            return;
        }
        const auto last = this->lastPoint.value_or(point);
        const auto delta = point - last;
        this->lastPoint = point;
        if (!this->dragged) {
            this->dragged = glm::distance(point, *this->downPoint) > 3;
            if (!this->dragged) {
                return;
            }
        }
        this->editorModel.send("map.drag\t" + this->groundArgument(point));
        this->heldMoves.push_back(delta);
        if (!this->pressRun) {
            return;
        }
        this->moveCamera();
        if (this->editorModel.mapEditorRow.gesture == "band") {
            this->band = std::pair{*this->downPoint, point};
            this->labels.queue_draw();
        }
    }

    void MapView::release(glm::vec2 point) {
        if (!this->downPoint) {
            return;
        }
        const auto down = *this->downPoint;
        this->downPoint.reset();
        this->lastPoint.reset();
        this->band.reset();
        this->labels.queue_draw();
        // A rubber band needs the press's gesture: before the core ran the press, the release waits.
        auto releaseNow = [this, down, point] {
            std::string inside;
            if (this->editorModel.mapEditorRow.gesture == "band") {
                for (const auto id: this->mapRenderer.objectsIn(down, point, this->size())) {
                    if (!inside.empty()) {
                        inside.push_back(',');
                    }
                    inside += std::to_string(id);
                }
            }
            this->editorModel.send("map.release\t" + inside);
        };
        if (this->pressRun) {
            releaseNow();
        } else {
            this->heldRelease = std::move(releaseNow);
        }
    }

    bool MapView::key(guint keyValue, guint, Gdk::ModifierType modifiers) {
        const auto relevant =
            modifiers & (Gdk::ModifierType::SHIFT_MASK | Gdk::ModifierType::CONTROL_MASK | Gdk::ModifierType::ALT_MASK);
        const bool plain = relevant == Gdk::ModifierType(0);
        switch (keyValue) {
            case GDK_KEY_Delete:
            case GDK_KEY_BackSpace:
                if (plain) {
                    this->editorModel.send("edit.delete");
                    return true;
                }
                break;
            case GDK_KEY_Escape:
                this->editorModel.send("edit.cancel");
                return true;
            case GDK_KEY_Return:
            case GDK_KEY_KP_Enter:
                if (this->editorModel.mapEditorRow.tool == "polygon" ||
                    this->editorModel.mapEditorRow.tool == "water") {
                    // Enter closes the polygon trigger being drawn.
                    this->editorModel.send("polygon.close");
                    return true;
                }
                break;
            // The characters, not the keys: with Shift these are { and } on most layouts.
            case GDK_KEY_bracketleft:
                this->editorModel.send("edit.rotate\t-15");
                return true;
            case GDK_KEY_bracketright:
                this->editorModel.send("edit.rotate\t15");
                return true;
            case GDK_KEY_braceleft:
                this->editorModel.send("edit.rotate\t-1");
                return true;
            case GDK_KEY_braceright:
                this->editorModel.send("edit.rotate\t1");
                return true;
            default:
                break;
        }
        // Ctrl shortcuts (Ctrl+Z, Ctrl+C...): the window's, also while the map has the focus.
        if ((relevant & Gdk::ModifierType::CONTROL_MASK) == Gdk::ModifierType::CONTROL_MASK && this->shortcuts) {
            return this->shortcuts(keyValue, relevant);
        }
        return false;
    }
}
