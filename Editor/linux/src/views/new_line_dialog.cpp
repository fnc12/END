#include "views/new_line_dialog.h"

#include "core/command_text.h"
#include "views/help_mark.h"

#include <gtkmm/button.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>

namespace end_editor::client {

    NewLineDialog::NewLineDialog(Gtk::Window& parent,
                                 EditorModel& editorModel,
                                 std::string_view triggerName,
                                 std::string_view section,
                                 std::string_view path,
                                 std::optional<MapTriggerLine> line) {
        const std::string title = line ? "Line " + std::string(path) : "New line in " + std::string(section);
        this->set_title(title);
        this->set_transient_for(parent);
        this->set_default_size(540, -1);
        this->content.set_margin(14);
        auto* heading = Gtk::make_managed<Gtk::Label>(title);
        heading->add_css_class("heading");
        heading->set_xalign(0);
        this->content.append(*heading);
        this->text.set_text(line ? line->mapTriggerLineRow.text : "");
        this->text.set_name("newLine.text");
        this->text.add_css_class("monospace");
        // The functions a line of this section can call: events for events, boolean calls for conditions, actions.
        auto* list = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 0);
        for (const auto& function: editorModel.mapTriggers.functions) {
            bool fits = false;
            if (section == "events") {
                fits = function.kind == "event";
            } else if (section == "conditions") {
                fits = function.kind == "call" && function.returnType == "boolean";
            } else {
                fits = function.kind == "action";
            }
            if (!fits) {
                continue;
            }
            auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
            auto* button = Gtk::make_managed<Gtk::Button>(function.category + ": " + function.name);
            button->add_css_class("flat");
            button->set_halign(Gtk::Align::START);
            button->set_tooltip_text(function.hint);
            button->set_name("newLine.function." + function.functionId);
            const std::string defaultText = function.defaultText;
            button->signal_clicked().connect([this, defaultText] {
                this->text.set_text(defaultText);
            });
            row->append(*button);
            if (!function.help.empty()) {
                row->append(*Gtk::make_managed<HelpMark>(function.name, function.help));
            }
            list->append(*row);
        }
        auto* scroll = Gtk::make_managed<Gtk::ScrolledWindow>();
        scroll->set_child(*list);
        scroll->set_size_request(-1, 220);
        this->content.append(*scroll);
        const auto quick = [this](std::string_view label, std::string value, const char* name) {
            auto* button = Gtk::make_managed<Gtk::Button>(std::string(label));
            button->set_name(name);
            button->signal_clicked().connect([this, value] {
                this->text.set_text(value);
            });
            return button;
        };
        if (section == "actions") {
            const std::string variable =
                editorModel.mapTriggers.variables.empty() ? "Variable" : editorModel.mapTriggers.variables.front().name;
            auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            row->append(*quick("Set Variable", "set " + variable + " = 0", "newLine.set"));
            row->append(*quick("If / Then / Else", "if true", "newLine.if"));
            row->append(*quick("Comment", "// ", "newLine.comment"));
            this->content.append(*row);
        } else if (section == "conditions") {
            auto* comparison = quick("Comparison", "0 == 0", "newLine.comparison");
            comparison->set_halign(Gtk::Align::START);
            this->content.append(*comparison);
        }
        this->content.append(this->text);
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        buttons->set_halign(Gtk::Align::END);
        auto* cancel = Gtk::make_managed<Gtk::Button>("Cancel");
        cancel->set_name("newLine.cancel");
        cancel->signal_clicked().connect([this] {
            this->close();
        });
        buttons->append(*cancel);
        auto* add = Gtk::make_managed<Gtk::Button>(line ? "Change" : "Add");
        add->set_name("newLine.add");
        add->add_css_class("suggested-action");
        const bool change = line.has_value();
        add->signal_clicked().connect(
            [this, &editorModel, change, trigger = std::string(triggerName), linePath = std::string(path)] {
                const std::string value = this->text.get_text();
                if (value.empty()) {
                    return;
                }
                editorModel.send(CommandText(change ? "triggers.line.set" : "triggers.line.add")
                                     .argument(trigger)
                                     .argument(linePath)
                                     .argument(value)
                                     .text());
                this->close();
            });
        buttons->append(*add);
        this->content.append(*buttons);
        this->set_child(this->content);
        this->set_default_widget(*add);
    }

    Gtk::Entry& NewLineDialog::textEntry() {
        return this->text;
    }
}
