#include "views/model_preview.h"

#include "views/choice_drop_down.h"

#include <gtkmm/eventcontrollerscroll.h>
#include <gtkmm/gesturedrag.h>

#include <algorithm>
#include <iostream>

namespace end_editor::client {

    ModelPreview::ModelPreview(EditorModel& editorModel) :
        Gtk::Box(Gtk::Orientation::VERTICAL, 6), editorModel(editorModel), previewRenderer(editorModel.previewModel) {
        this->set_name("preview");
        this->area.set_name("preview.view");
        this->area.set_has_depth_buffer(true);
        this->area.set_required_version(3, 3);
        this->area.set_auto_render(false);
        this->area.set_size_request(-1, 300);
        this->area.signal_realize().connect(sigc::mem_fun(*this, &ModelPreview::realize));
        this->area.signal_unrealize().connect(sigc::mem_fun(*this, &ModelPreview::unrealize), false);
        this->area.signal_render().connect(sigc::mem_fun(*this, &ModelPreview::render), false);
        this->append(this->area);
        // An animation plays on while it is shown: a frame per display refresh.
        this->area.add_tick_callback([this](const Glib::RefPtr<Gdk::FrameClock>&) {
            const auto& model = this->editorModel.previewModel;
            if (this->previewRenderer.previewPlayback.playing && model.frameCount() > 1) {
                this->area.queue_render();
            }
            return true;
        });
        auto drag = Gtk::GestureDrag::create();
        drag->signal_drag_begin().connect([this](double, double) {
            this->dragYaw = this->previewRenderer.previewPlayback.yaw;
            this->dragPitch = this->previewRenderer.previewPlayback.pitch;
        });
        drag->signal_drag_update().connect([this](double offsetX, double offsetY) {
            auto& playback = this->previewRenderer.previewPlayback;
            playback.yaw = this->dragYaw - float(offsetX) * 0.01f;
            playback.pitch = std::clamp(this->dragPitch + float(offsetY) * 0.01f, -1.5f, 1.5f);
            this->area.queue_render();
        });
        this->area.add_controller(drag);
        auto scroll = Gtk::EventControllerScroll::create();
        scroll->set_flags(Gtk::EventControllerScroll::Flags::VERTICAL);
        scroll->signal_scroll().connect(
            [this](double, double deltaY) {
                auto& playback = this->previewRenderer.previewPlayback;
                playback.zoom = std::clamp(playback.zoom * float(1 + deltaY * 0.1), 0.1f, 10.0f);
                this->area.queue_render();
                return true;
            },
            true);
        this->area.add_controller(scroll);

        this->animationBox.set_name("preview.animation");
        this->controls.append(this->animationBox);
        this->playPause.set_name("preview.playPause");
        this->playPause.signal_clicked().connect([this] {
            const auto& model = this->editorModel.previewModel;
            auto& playback = this->previewRenderer.previewPlayback;
            playback.toggle(model.frameCount(), model.modelRow.frameRate);
            this->playPause.set_label(playback.playing ? "Pause" : "Play");
            this->area.queue_render();
        });
        this->controls.append(this->playPause);
        this->spinner.set_name("preview.progress");
        this->controls.append(this->spinner);
        this->state.set_name("preview.state");
        this->state.add_css_class("dim-label");
        this->state.set_ellipsize(Pango::EllipsizeMode::END);
        this->controls.append(this->state);
        this->append(this->controls);
        this->hiddenParts.set_name("preview.hiddenParts");
        this->hiddenParts.signal_toggled().connect([this] {
            this->previewRenderer.previewPlayback.showHidden = this->hiddenParts.get_active();
            this->area.queue_render();
        });
        this->second.append(this->hiddenParts);
        this->message.add_css_class("dim-label");
        this->message.set_ellipsize(Pango::EllipsizeMode::END);
        this->second.append(this->message);
        this->append(this->second);
        this->hint.add_css_class("dim-label");
        this->hint.add_css_class("caption");
        this->hint.set_xalign(0);
        this->append(this->hint);
        this->refresh(ChangeSet{Change::preview});
    }

    PreviewRenderer& ModelPreview::renderer() {
        return this->previewRenderer;
    }

    Gtk::GLArea& ModelPreview::glArea() {
        return this->area;
    }

    void ModelPreview::realize() {
        this->area.make_current();
        if (this->area.has_error()) {
            this->glError = "OpenGL is not available";
            return;
        }
        try {
            this->previewRenderer.realize();
        } catch (const std::exception& exception) {
            this->glError = exception.what();
            std::cerr << "END Editor: " << exception.what() << '\n';
        }
    }

    void ModelPreview::unrealize() {
        this->area.make_current();
        if (!this->area.has_error()) {
            this->previewRenderer.unrealize();
        }
    }

    bool ModelPreview::render(const Glib::RefPtr<Gdk::GLContext>&) {
        const int scale = this->area.get_scale_factor();
        this->previewRenderer.render(this->area.get_width() * scale, this->area.get_height() * scale);
        ++this->framesDrawn;
        return true;
    }

    void ModelPreview::refresh(const ChangeSet& changeSet) {
        if (!changeSet.has(Change::preview)) {
            return;
        }
        const auto& model = this->editorModel.previewModel;
        while (auto* child = this->animationBox.get_first_child()) {
            this->animationBox.remove(*child);
        }
        std::vector<std::pair<std::string, std::string>> choices{{"Bind pose", ""}};
        for (const auto& name: this->editorModel.animations) {
            choices.emplace_back(name, name);
        }
        auto* animation =
            Gtk::make_managed<ChoiceDropDown>(choices, model.modelRow.animation, [this](std::string_view chosen) {
                if (chosen != this->editorModel.previewModel.modelRow.animation) {
                    this->editorModel.playAnimation(chosen);
                }
            });
        animation->set_size_request(220, -1);
        animation->set_sensitive(!this->editorModel.animations.empty());
        this->animationBox.append(*animation);
        this->playPause.set_sensitive(model.frameCount() > 1);
        const auto& modelState = this->editorModel.modelState;
        if (modelState == "loading") {
            this->state.set_text("Loading " + this->editorModel.modelMessage + "…");
        } else if (modelState == "error") {
            this->state.set_text(this->editorModel.modelMessage);
        } else {
            this->state.set_text("");
        }
        this->spinner.set_visible(modelState == "loading");
        this->spinner.set_spinning(modelState == "loading");
        this->message.set_text(this->editorModel.modelMessage);
        this->message.set_tooltip_text(this->editorModel.modelMessage);
        this->area.queue_render();
    }
}
