#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"
#include "render/map_overlay.h"
#include "render/gpu_uploader.h"
#include "render/map_renderer.h"

#include <gdk/gdk.h>
#include <gtkmm/drawingarea.h>
#include <gtkmm/eventcontrollerkey.h>
#include <gtkmm/eventcontrollermotion.h>
#include <gtkmm/eventcontrollerscroll.h>
#include <gtkmm/gestureclick.h>
#include <gtkmm/gesturedrag.h>
#include <gtkmm/glarea.h>
#include <gtkmm/native.h>
#include <gtkmm/overlay.h>

#include <glm/glm.hpp>

#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace end_editor::client {

    // The 3D map: turns mouse and key input into core commands (map.press, map.drag, map.release, map.click_right,
    // edit.*) with what needs the camera: the ground point under the cursor, the objects under it and those inside
    // a rubber band. What an input means (select, move, place, pan) is the core's decision; the view moves its
    // camera when the store's gesture says "pan" or "orbit". The wheel zooms at the cursor. Ctrl is sent as "cmd"
    // (what ⌘ is on the Mac). The start labels, polygon trigger names and the rubber band are drawn with Cairo over
    // the GL view.
    class MapView : public Gtk::Overlay {
      public:
        explicit MapView(EditorModel& editorModel);

        // Its pointer handlers go first: taking the window down sends a last "leave" to the view.
        ~MapView() override;

        // Takes what the store says about the map: a new scene, edits, models; draws again.
        void refresh(const ChangeSet& changeSet);

        MapRenderer& renderer();

        Gtk::GLArea& glArea();

        // The view's size in its own pixels (logical).
        glm::vec2 size() const;

        // The window's shortcut handler: key and modifiers, true when it was one.
        std::function<bool(guint, Gdk::ModifierType)> shortcuts;

        // A press on the map (the placement bar closes its pop-ups).
        sigc::signal<void()> pressed;

        // The ground point under a view point, nothing off the map.
        std::optional<glm::vec2> ground(glm::vec2 point) const;

        // What the last frame drew, for the checks.
        int framesDrawn = 0;

        // The input as the view's gestures give it, in view points (also what the UI check drives): a left (or, with
        // `middle`, a middle) button press, the drag after it and its release, a right click.
        void press(glm::vec2 point, Gdk::ModifierType modifiers, bool middle);

        void dragTo(glm::vec2 point);

        void release(glm::vec2 point);

        void rightClick(glm::vec2 point);

        // Whether the press last sent was answered by the core (a release waits for it).
        bool pressAnswered() const;

      private:
        void realize();

        void unrealize();

        bool render(const Glib::RefPtr<Gdk::GLContext>& context);

        void drawLabels(const Cairo::RefPtr<Cairo::Context>& cairo, int width, int height);

        MapOverlay overlay() const;

        std::string groundArgument(glm::vec2 point) const;

        std::string hitsArgument(glm::vec2 point);

        std::string pickRadiusArgument(glm::vec2 point) const;

        std::string modifiersArgument(Gdk::ModifierType modifiers, bool middle) const;

        void moveCamera();

        bool key(guint keyValue, guint keyCode, Gdk::ModifierType modifiers);

        EditorModel& editorModel;
        Gtk::GLArea area;
        Gtk::DrawingArea labels;
        MapRenderer mapRenderer;
        // Uploads a new map and its models off the UI thread (nothing when the display gives no second GL context).
        std::optional<GpuUploader> uploader;
        std::string glError;
        std::optional<glm::vec2> downPoint;
        std::optional<glm::vec2> lastPoint;
        bool dragged = false;
        std::optional<std::pair<glm::vec2, glm::vec2>> band;
        // The core has run this press (its answer came): the store's gesture is this press's. Until then a drag keeps
        // its camera movement and a release waits.
        bool pressRun = false;
        int pressSerial = 0;
        std::vector<glm::vec2> heldMoves;
        std::function<void()> heldRelease;
        std::vector<sigc::connection> pointerConnections;
    };
}
