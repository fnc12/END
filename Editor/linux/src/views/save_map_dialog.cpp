#include "views/save_map_dialog.h"

#include "core/command_text.h"

namespace end_editor::client {

    SaveMapDialog::SaveMapDialog(EditorModel& editorModel, Gtk::Window& parent, std::function<void()> otherLocation) :
        editorModel(editorModel) {
        this->set_title("Save Map As");
        this->set_name("save.sheet");
        this->set_transient_for(parent);
        this->set_modal(true);
        this->set_resizable(false);
        this->set_hide_on_close(false);
        this->content.set_margin(16);
        this->content.set_size_request(440, -1);
        auto* title = Gtk::make_managed<Gtk::Label>("Save Map As");
        title->add_css_class("title-4");
        title->set_xalign(0);
        this->content.append(*title);
        // The core's offer (a new name for one of END's official maps, they open read only), else the map's.
        const auto& offered = editorModel.mapEditState.saveName.empty() ? editorModel.mapScene.name
                                                                        : editorModel.mapEditState.saveName;
        this->name.set_text(offered.empty() ? "New Map" : offered);
        this->name.set_name("save.name");
        this->name.signal_changed().connect(sigc::mem_fun(*this, &SaveMapDialog::update));
        this->name.signal_activate().connect(sigc::mem_fun(*this, &SaveMapDialog::save));
        this->content.append(this->name);
        this->targetText.set_wrap(true);
        this->targetText.set_xalign(0);
        this->targetText.set_selectable(true);
        this->targetText.add_css_class("dim-label");
        this->targetText.add_css_class("caption");
        this->content.append(this->targetText);
        this->conflictText.add_css_class("warning");
        this->conflictText.set_name("save.conflict");
        this->conflictText.set_xalign(0);
        this->conflictText.set_wrap(true);
        this->content.append(this->conflictText);
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        buttons->set_margin_top(12);
        auto* other = Gtk::make_managed<Gtk::Button>("Other Location…");
        other->set_name("save.other");
        other->signal_clicked().connect([this, otherLocation = std::move(otherLocation)] {
            this->close();
            otherLocation();
        });
        buttons->append(*other);
        auto* spacer = Gtk::make_managed<Gtk::Box>();
        spacer->set_hexpand(true);
        buttons->append(*spacer);
        auto* cancel = Gtk::make_managed<Gtk::Button>("Cancel");
        cancel->set_name("save.cancel");
        cancel->signal_clicked().connect([this] {
            this->close();
        });
        buttons->append(*cancel);
        this->saveAction.set_name("save.save");
        this->saveAction.add_css_class("suggested-action");
        this->saveAction.signal_clicked().connect(sigc::mem_fun(*this, &SaveMapDialog::save));
        buttons->append(this->saveAction);
        this->content.append(*buttons);
        this->set_child(this->content);
        this->set_default_widget(this->saveAction);
        this->connection = editorModel.changed.connect(sigc::mem_fun(*this, &SaveMapDialog::changed));
        this->update();
        this->name.grab_focus();
    }

    SaveMapDialog::~SaveMapDialog() {
        this->connection.disconnect();
    }

    Gtk::Entry& SaveMapDialog::nameEntry() {
        return this->name;
    }

    Gtk::Button& SaveMapDialog::saveButton() {
        return this->saveAction;
    }

    std::string SaveMapDialog::mapName() const {
        std::string text = this->name.get_text();
        const auto first = text.find_first_not_of(" \t");
        const auto last = text.find_last_not_of(" \t");
        if (first == std::string::npos) {
            return "";
        }
        return text.substr(first, last - first + 1);
    }

    std::filesystem::path SaveMapDialog::target() const {
        const auto mapName = this->mapName();
        return this->editorModel.userMapsFolder() / mapName / (mapName + ".endmap");
    }

    void SaveMapDialog::update() {
        this->targetText.set_text("Saved in the game's Maps folder, so it shows in the game's map lists:\n" +
                                  this->target().string());
        const auto mapName = this->mapName();
        const bool conflict =
            !mapName.empty() && this->editorModel.mapEditState.saveConflict == this->target().string();
        this->conflictText.set_text(conflict ? mapName + " already exists in the Maps folder. Replace it?" : "");
        this->conflictText.set_visible(conflict);
        this->saveAction.set_label(conflict ? "Replace" : "Save");
        this->saveAction.set_sensitive(!mapName.empty());
    }

    void SaveMapDialog::changed(const ChangeSet& changeSet) {
        if (!changeSet.any({Change::saveConflict, Change::editor, Change::mapEdit})) {
            return;
        }
        this->update();
        // Saved (the map's saved path is the target, nothing in the way, no unsaved edits): done.
        const auto& edit = this->editorModel.mapEditState;
        if (this->sent && edit.savedPath == this->target().string() && edit.saveConflict.empty() && !edit.edited) {
            this->close();
        }
    }

    void SaveMapDialog::save() {
        const auto mapName = this->mapName();
        if (mapName.empty()) {
            return;
        }
        this->sent = true;
        const bool replace = this->editorModel.mapEditState.saveConflict == this->target().string();
        CommandText command("map.save_as");
        command.argument(mapName);
        if (replace) {
            command.argument("replace");
        }
        this->editorModel.send(command.text());
    }
}
