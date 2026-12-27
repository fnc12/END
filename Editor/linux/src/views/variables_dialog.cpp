#include "views/variables_dialog.h"

#include "core/command_text.h"
#include "views/choice_drop_down.h"
#include "views/commit_entry.h"

#include <gtkmm/button.h>
#include <gtkmm/entry.h>
#include <gtkmm/label.h>

namespace end_editor::client {

    VariablesDialog::VariablesDialog(Gtk::Window& parent, EditorModel& editorModel) : editorModel(editorModel) {
        this->set_title("Variables");
        this->set_name("variables");
        this->set_transient_for(parent);
        this->set_default_size(680, 620);
        this->content.set_margin(14);
        this->scroll.set_child(this->content);
        this->set_child(this->scroll);
        this->connection = editorModel.changed.connect([this](const ChangeSet& changeSet) {
            if (changeSet.has(Change::triggers)) {
                this->fill();
            }
        });
        this->fill();
    }

    VariablesDialog::~VariablesDialog() {
        this->connection.disconnect();
    }

    void VariablesDialog::fill() {
        while (auto* child = this->content.get_first_child()) {
            this->content.remove(*child);
        }
        const auto& triggers = this->editorModel.mapTriggers;
        const auto heading = [this](const char* text) {
            auto* label = Gtk::make_managed<Gtk::Label>(text);
            label->add_css_class("title-4");
            label->set_xalign(0);
            this->content.append(*label);
        };
        heading("Variables");
        auto* count = Gtk::make_managed<Gtk::Label>("variables: " + std::to_string(triggers.variables.size()));
        count->set_name("variables.count");
        count->set_xalign(0);
        count->add_css_class("dim-label");
        this->content.append(*count);
        for (const auto& variable: triggers.variables) {
            auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
            auto* variableName = Gtk::make_managed<Gtk::Label>(variable.name);
            variableName->set_name("variables.row." + variable.name);
            if (variable.purple) {
                variableName->add_css_class("changed-in-session");
            }
            row->append(*variableName);
            auto* detail = Gtk::make_managed<Gtk::Label>(variable.type + "  = " + variable.initialValue);
            detail->add_css_class("dim-label");
            detail->set_hexpand(true);
            detail->set_xalign(0);
            row->append(*detail);
            auto* remove = Gtk::make_managed<Gtk::Button>("Delete");
            remove->set_name("variables.delete." + variable.name);
            const std::string removed = variable.name;
            remove->signal_clicked().connect([this, removed] {
                this->editorModel.send(CommandText("triggers.variable.delete").argument(removed).text());
            });
            row->append(*remove);
            this->content.append(*row);
            if (!variable.error.empty()) {
                auto* error = Gtk::make_managed<Gtk::Label>(variable.error);
                error->add_css_class("error");
                error->set_xalign(0);
                error->set_wrap(true);
                this->content.append(*error);
            }
        }
        auto* add = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto* nameEntry = Gtk::make_managed<Gtk::Entry>();
        nameEntry->set_placeholder_text("New variable");
        nameEntry->set_name("variables.name");
        nameEntry->set_text(this->name);
        nameEntry->signal_changed().connect([this, nameEntry] {
            this->name = nameEntry->get_text();
        });
        std::vector<std::pair<std::string, std::string>> types;
        for (const auto* typeName: {"integer",
                                    "boolean",
                                    "player",
                                    "object",
                                    "position",
                                    "fixed",
                                    "object_type",
                                    "area",
                                    "text",
                                    "trigger"}) {
            types.emplace_back(typeName, typeName);
        }
        auto* typeChoice = Gtk::make_managed<ChoiceDropDown>(types, this->type, [this](std::string_view chosen) {
            this->type = chosen;
        });
        typeChoice->set_name("variables.type");
        auto* initialEntry = Gtk::make_managed<Gtk::Entry>();
        initialEntry->set_name("variables.initial");
        initialEntry->set_text(this->initial);
        initialEntry->set_width_chars(10);
        initialEntry->signal_changed().connect([this, initialEntry] {
            this->initial = initialEntry->get_text();
        });
        auto* addButton = Gtk::make_managed<Gtk::Button>("Add");
        addButton->set_name("variables.add");
        addButton->signal_clicked().connect([this] {
            if (this->name.empty()) {
                return;
            }
            const auto added = std::exchange(this->name, "");
            this->editorModel.send(CommandText("triggers.variable.add")
                                       .argument(added)
                                       .argument(this->type)
                                       .argument(this->initial)
                                       .text());
        });
        add->append(*nameEntry);
        add->append(*typeChoice);
        add->append(*initialEntry);
        add->append(*addButton);
        this->content.append(*add);
        heading("Predefined variables");
        auto* note = Gtk::make_managed<Gtk::Label>(
            "A start value other than the game's is purple; the game's value stores nothing.");
        note->add_css_class("dim-label");
        note->set_xalign(0);
        note->set_wrap(true);
        this->content.append(*note);
        for (const auto& item: triggers.predefined) {
            auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
            auto* label = Gtk::make_managed<Gtk::Label>(item.displayName + " of " + item.label);
            label->set_name("predefined." + item.label);
            label->set_tooltip_text(item.reference);
            label->set_size_request(300, -1);
            label->set_xalign(0);
            label->set_ellipsize(Pango::EllipsizeMode::END);
            if (item.purple) {
                label->add_css_class("changed-in-session");
            }
            row->append(*label);
            auto* game = Gtk::make_managed<Gtk::Label>(
                "game: " + (item.defaultValue.empty() ? std::string("?") : item.defaultValue));
            game->add_css_class("dim-label");
            row->append(*game);
            const std::string reference = item.reference;
            auto* value = Gtk::make_managed<CommitEntry>(
                item.initialValue,
                [this, reference](std::string_view fresh) {
                    if (fresh.empty()) {
                        this->editorModel.send(CommandText("triggers.initial.clear").argument(reference).text());
                    } else {
                        this->editorModel.send(
                            CommandText("triggers.initial.set").argument(reference).argument(fresh).text());
                    }
                },
                10);
            value->set_name("predefined.value." + item.label);
            if (item.purple) {
                value->add_css_class("changed-in-session");
            }
            row->append(*value);
            if (!item.error.empty()) {
                auto* error = Gtk::make_managed<Gtk::Label>(item.error);
                error->add_css_class("error");
                row->append(*error);
            }
            this->content.append(*row);
        }
        auto* done = Gtk::make_managed<Gtk::Button>("Done");
        done->set_name("variables.done");
        done->set_halign(Gtk::Align::END);
        done->signal_clicked().connect([this] {
            this->close();
        });
        this->content.append(*done);
    }
}
