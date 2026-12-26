#include "views/map_properties_dialog.h"

#include "core/command_text.h"
#include "views/help_mark.h"

#include <gdk/gdkkeysyms.h>
#include <gtkmm/eventcontrollerkey.h>
#include <gtkmm/frame.h>

#include <algorithm>
#include <cctype>

namespace end_editor::client {

    namespace {
        bool sameWithoutCase(std::string_view left, std::string_view right) {
            return left.size() == right.size() &&
                   std::equal(left.begin(), left.end(), right.begin(), [](char a, char b) {
                       return std::tolower(static_cast<unsigned char>(a)) ==
                              std::tolower(static_cast<unsigned char>(b));
                   });
        }
    }

    MapPropertiesDialog::MapPropertiesDialog(EditorModel& editorModel, Gtk::Window& parent) :
        editorModel(editorModel), slotRulesSection(editorModel) {
        this->set_title("Map Properties");
        this->set_name("properties.sheet");
        this->set_transient_for(parent);
        this->set_resizable(false);
        this->content.set_margin(16);
        this->content.set_size_request(720, -1);
        auto* title = Gtk::make_managed<Gtk::Label>("Map Properties");
        title->add_css_class("title-4");
        title->set_xalign(0);
        this->content.append(*title);
        this->content.append(this->nameHeader);
        auto* nameRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        this->mapName.set_name("properties.mapName");
        this->mapName.set_hexpand(true);
        this->mapName.signal_activate().connect(sigc::mem_fun(*this, &MapPropertiesDialog::setName));
        this->mapName.signal_changed().connect(sigc::mem_fun(*this, &MapPropertiesDialog::updateButtons));
        this->setNameButton.set_name("properties.setName");
        this->setNameButton.signal_clicked().connect(sigc::mem_fun(*this, &MapPropertiesDialog::setName));
        this->removeNameButton.set_name("properties.removeName");
        this->removeNameButton.signal_clicked().connect([this] {
            this->editorModel.send(CommandText("map.world_info.unset").argument("mapName").text());
        });
        nameRow->append(this->mapName);
        nameRow->append(this->setNameButton);
        nameRow->append(this->removeNameButton);
        this->content.append(*nameRow);
        this->listName.set_name("properties.listName");
        this->listName.add_css_class("heading");
        this->listSource.set_name("properties.listNameSource");
        this->listSource.set_wrap(true);
        this->listSource.set_xalign(0);
        this->content.append(this->listRow);
        this->addNameString.set_name("properties.addNameString");
        this->addNameString.set_halign(Gtk::Align::START);
        this->addNameString.signal_clicked().connect([this] {
            this->label.set_text(this->editorModel.mapProperties.mapPropertiesRow.mapName);
            this->text.get_buffer()->set_text("");
            this->text.grab_focus();
        });
        this->content.append(this->addNameString);
        this->worldInfo.set_name("properties.worldInfo");
        this->worldInfo.add_css_class("monospace");
        this->worldInfo.add_css_class("dim-label");
        this->worldInfo.set_xalign(0);
        this->worldInfo.set_wrap(true);
        this->worldInfo.set_selectable(true);
        this->worldInfoExpander.set_label_widget(this->worldInfoHeader);
        this->worldInfoExpander.set_child(this->worldInfo);
        this->worldInfoExpander.set_margin_top(6);
        this->worldInfoExpander.set_margin_bottom(6);
        this->content.append(this->worldInfoExpander);
        this->content.append(this->stringsHeader);
        this->stringsScroll.set_child(this->strings);
        this->stringsScroll.set_policy(Gtk::PolicyType::NEVER, Gtk::PolicyType::AUTOMATIC);
        this->stringsScroll.set_min_content_height(60);
        this->stringsScroll.set_max_content_height(220);
        this->stringsScroll.set_propagate_natural_height(true);
        this->content.append(this->stringsScroll);
        auto* editRow = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto* labelTitle = Gtk::make_managed<Gtk::Label>("Label");
        labelTitle->set_valign(Gtk::Align::START);
        labelTitle->set_margin_top(8);
        editRow->append(*labelTitle);
        this->label.set_name("properties.stringLabel");
        this->label.set_valign(Gtk::Align::START);
        this->label.set_width_chars(20);
        this->label.signal_changed().connect(sigc::mem_fun(*this, &MapPropertiesDialog::updateButtons));
        editRow->append(this->label);
        this->text.set_name("properties.stringText");
        this->text.set_wrap_mode(Gtk::WrapMode::WORD_CHAR);
        this->text.set_hexpand(true);
        this->text.set_size_request(-1, 54);
        this->text.set_left_margin(4);
        this->text.set_top_margin(4);
        auto* textFrame = Gtk::make_managed<Gtk::Frame>();
        textFrame->set_child(this->text);
        textFrame->set_hexpand(true);
        editRow->append(*textFrame);
        this->setString.set_name("properties.stringSet");
        this->setString.set_valign(Gtk::Align::START);
        this->setString.signal_clicked().connect([this] {
            const std::string labelText = this->label.get_text();
            const std::string body = this->text.get_buffer()->get_text();
            this->editorModel.send(CommandText("map.str.set").argument(labelText).argument(body).text());
        });
        editRow->append(this->setString);
        this->content.append(*editRow);
        this->content.append(this->slotRulesSection);
        auto* bottom = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        bottom->set_margin_top(10);
        this->note.set_name("properties.note");
        this->note.set_wrap(true);
        this->note.set_xalign(0);
        this->note.set_hexpand(true);
        this->note.add_css_class("dim-label");
        bottom->append(this->note);
        auto* done = Gtk::make_managed<Gtk::Button>("Done");
        done->set_name("properties.done");
        done->signal_clicked().connect([this] {
            this->close();
        });
        bottom->append(*done);
        this->content.append(*bottom);
        this->set_child(this->content);
        // Esc closes it; Enter belongs to the fields (the name is set with Enter).
        auto keys = Gtk::EventControllerKey::create();
        keys->signal_key_pressed().connect(
            [this](guint keyValue, guint, Gdk::ModifierType) {
                if (keyValue == GDK_KEY_Escape) {
                    this->close();
                    return true;
                }
                return false;
            },
            false);
        this->add_controller(keys);
        this->connection = editorModel.changed.connect(sigc::mem_fun(*this, &MapPropertiesDialog::changed));
        this->fill();
    }

    MapPropertiesDialog::~MapPropertiesDialog() {
        this->connection.disconnect();
    }

    Gtk::Entry& MapPropertiesDialog::mapNameEntry() {
        return this->mapName;
    }

    Gtk::Entry& MapPropertiesDialog::labelEntry() {
        return this->label;
    }

    Gtk::TextView& MapPropertiesDialog::textView() {
        return this->text;
    }

    Gtk::Button& MapPropertiesDialog::setStringButton() {
        return this->setString;
    }

    std::string MapPropertiesDialog::titleOf(std::string_view term) const {
        if (const auto* found = this->editorModel.editorTerm(term)) {
            return found->title;
        }
        return std::string(term);
    }

    Gtk::Widget& MapPropertiesDialog::helpOf(std::string_view term) {
        if (const auto* found = this->editorModel.editorTerm(term)) {
            return *Gtk::make_managed<HelpMark>(found->title, found->help);
        }
        return *Gtk::make_managed<Gtk::Box>();
    }

    void MapPropertiesDialog::changed(const ChangeSet& changeSet) {
        if (changeSet.any({Change::properties, Change::editor, Change::map})) {
            this->fill();
        }
    }

    void MapPropertiesDialog::setName() {
        const std::string typed = this->mapName.get_text();
        if (typed.empty() || typed == this->editorModel.mapProperties.mapPropertiesRow.mapName) {
            return;
        }
        this->editorModel.send(
            CommandText("map.world_info.set").argument("mapName").argument("string").argument(typed).text());
    }

    void MapPropertiesDialog::updateButtons() {
        const auto& name = this->editorModel.mapProperties.mapPropertiesRow;
        const std::string typed = this->mapName.get_text();
        this->setNameButton.set_sensitive(!typed.empty() && typed != name.mapName);
        this->removeNameButton.set_sensitive(!name.mapName.empty());
        const std::string labelText = this->label.get_text();
        this->setString.set_sensitive(!labelText.empty());
        const auto& entries = this->editorModel.mapProperties.strings;
        const bool known = std::any_of(entries.begin(), entries.end(), [&labelText](const MapStringEntryRow& entry) {
            return sameWithoutCase(entry.label, labelText);
        });
        this->setString.set_label(known ? "Change" : "Add");
    }

    void MapPropertiesDialog::fill() {
        const auto& properties = this->editorModel.mapProperties;
        const auto& name = properties.mapPropertiesRow;
        const auto clear = [](Gtk::Box& box) {
            while (auto* child = box.get_first_child()) {
                box.remove(*child);
            }
        };
        clear(this->nameHeader);
        this->nameHeader.append(*Gtk::make_managed<Gtk::Label>(this->titleOf("map_name")));
        this->nameHeader.append(this->helpOf("map_name"));
        // The field keeps what is typed until the store's name changes.
        if (name.mapName != this->shownMapName) {
            this->shownMapName = name.mapName;
            this->mapName.set_text(name.mapName);
        }
        if (name.purple) {
            this->mapName.add_css_class("changed-in-session");
        } else {
            this->mapName.remove_css_class("changed-in-session");
        }
        clear(this->listRow);
        auto* listTitle = Gtk::make_managed<Gtk::Label>(this->titleOf("list_name") + ": ");
        listTitle->add_css_class("dim-label");
        this->listRow.append(*listTitle);
        this->listRow.append(this->helpOf("list_name"));
        this->listName.set_text(name.listName);
        this->listRow.append(this->listName);
        if (name.listNameSource == "map.str") {
            this->listSource.set_text("(from this map's strings)");
        } else if (name.listNameSource == "game") {
            this->listSource.set_text("(from the game's string table)");
        } else if (name.listNameSource == "missing") {
            this->listSource.set_text("(the label has no string: the game shows MISSING)");
        } else {
            this->listSource.set_text("(the file name: no mapName)");
        }
        this->listSource.remove_css_class("error");
        this->listSource.remove_css_class("dim-label");
        this->listSource.add_css_class(name.listNameSource == "missing" ? "error" : "dim-label");
        this->listRow.append(this->listSource);
        this->addNameString.set_label("Add " + name.mapName + " to the map's strings…");
        this->addNameString.set_visible(name.listNameSource == "missing");
        clear(this->worldInfoHeader);
        this->worldInfoHeader.append(*Gtk::make_managed<Gtk::Label>(
            this->titleOf("world_info") + ": " + std::to_string(properties.worldInfo.size()) + " values"));
        this->worldInfoHeader.append(this->helpOf("world_info"));
        std::string values;
        for (const auto& value: properties.worldInfo) {
            values += (values.empty() ? "" : "\n") + value.key + " = " + value.value + "  (" + value.type + ")";
        }
        this->worldInfo.set_text(values);
        clear(this->stringsHeader);
        auto* count =
            Gtk::make_managed<Gtk::Label>(this->titleOf("map_str") + ": " + std::to_string(properties.strings.size()));
        count->add_css_class("heading");
        count->set_name("properties.stringCount");
        this->stringsHeader.append(*count);
        this->stringsHeader.append(this->helpOf("map_str"));
        clear(this->strings);
        for (const auto& entry: properties.strings) {
            auto* body = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 1);
            auto* entryLabel = Gtk::make_managed<Gtk::Label>(entry.label);
            entryLabel->add_css_class("monospace");
            entryLabel->add_css_class("changed-in-session");
            entryLabel->set_xalign(0);
            body->append(*entryLabel);
            auto* entryText = Gtk::make_managed<Gtk::Label>(entry.text);
            entryText->set_wrap(true);
            entryText->set_xalign(0);
            entryText->set_max_width_chars(60);
            body->append(*entryText);
            if (!entry.usedBy.empty()) {
                auto* usedBy = Gtk::make_managed<Gtk::Label>("used by: " + entry.usedBy);
                usedBy->set_xalign(0);
                usedBy->add_css_class("caption");
                usedBy->add_css_class("dim-label");
                body->append(*usedBy);
            }
            if (entry.gameLabel) {
                auto* clash = Gtk::make_managed<Gtk::Label>(
                    "The game's string table has this label: the game shows its own text");
                clash->set_xalign(0);
                clash->add_css_class("caption");
                clash->add_css_class("error");
                body->append(*clash);
            }
            auto* choose = Gtk::make_managed<Gtk::Button>();
            choose->set_child(*body);
            choose->add_css_class("flat");
            choose->set_hexpand(true);
            choose->set_name("properties.string." + entry.label);
            const std::string entryLabelText = entry.label;
            const std::string entryBody = entry.text;
            choose->signal_clicked().connect([this, entryLabelText, entryBody] {
                this->label.set_text(entryLabelText);
                this->text.get_buffer()->set_text(entryBody);
            });
            auto* remove = Gtk::make_managed<Gtk::Button>("Delete");
            remove->set_valign(Gtk::Align::CENTER);
            remove->set_name("properties.string.delete." + entry.label);
            remove->signal_clicked().connect([this, entryLabelText] {
                this->editorModel.send(CommandText("map.str.delete").argument(entryLabelText).text());
            });
            auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            row->append(*choose);
            row->append(*remove);
            this->strings.append(*row);
        }
        const auto& editorRow = this->editorModel.mapEditorRow;
        this->slotRulesSection.fill();
        this->note.set_text(editorRow.note);
        this->note.remove_css_class("error");
        if (editorRow.noteKind == "error") {
            this->note.add_css_class("error");
        }
        this->updateButtons();
    }
}
