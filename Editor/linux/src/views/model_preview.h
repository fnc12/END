#pragma once

#include "model/change_set.h"
#include "model/editor_model.h"
#include "render/preview_renderer.h"

#include <gtkmm/box.h>
#include <gtkmm/button.h>
#include <gtkmm/checkbutton.h>
#include <gtkmm/glarea.h>
#include <gtkmm/label.h>
#include <gtkmm/spinner.h>

#include <string>

namespace end_editor::client {

    // The Objects mode's model preview with its controls: the animation, play and pause, the hidden parts. Drag to
    // turn, the wheel zooms.
    class ModelPreview : public Gtk::Box {
      public:
        explicit ModelPreview(EditorModel& editorModel);

        void refresh(const ChangeSet& changeSet);

        PreviewRenderer& renderer();

        Gtk::GLArea& glArea();

        // Frames drawn, for the checks.
        int framesDrawn = 0;

      private:
        void realize();

        void unrealize();

        bool render(const Glib::RefPtr<Gdk::GLContext>& context);

        EditorModel& editorModel;
        PreviewRenderer previewRenderer;
        Gtk::GLArea area;
        Gtk::Box controls{Gtk::Orientation::HORIZONTAL, 6};
        Gtk::Box animationBox{Gtk::Orientation::HORIZONTAL, 0};
        Gtk::Button playPause{"Pause"};
        Gtk::Spinner spinner;
        Gtk::Label state;
        Gtk::Box second{Gtk::Orientation::HORIZONTAL, 6};
        Gtk::CheckButton hiddenParts{"Hidden parts"};
        Gtk::Label message;
        Gtk::Label hint{"Drag to turn, the wheel zooms"};
        float dragYaw = 0;
        float dragPitch = 0;
        std::string glError;
    };
}
