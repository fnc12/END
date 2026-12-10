#include "views/argument_dialog.h"

#include "core/command_text.h"
#include "views/choice_drop_down.h"
#include "views/help_mark.h"

#include <gtkmm/button.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>

namespace end_editor::client {

    namespace {
        // A text value as the trigger language writes it: in quotes, its quotes and backslashes escaped.
        std::string triggerTextValue(std::string_view value) {
            std::string result = "\"";
            for (const char character: value) {
                if (character == '"' || character == '\\') {
                    result.push_back('\\');
                }
                result.push_back(character);
            }
            result.push_back('"');
            return result;
        }
    }

    ArgumentDialog::ArgumentDialog(Gtk::Window& parent,
                                   EditorModel& editorModel,
                                   std::string_view triggerName,
                                   const MapTriggerPartRow& part) : editorModel(editorModel), part(part) {
        const std::string title = "Argument: " + (part.valueType.empty() ? std::string("any type") : part.valueType);
        this->set_title(title);
        this->set_transient_for(parent);
        this->set_default_size(500, -1);
        this->content.set_margin(14);
        auto* heading = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto* headingText = Gtk::make_managed<Gtk::Label>(title);
        headingText->add_css_class("heading");
        heading->append(*headingText);
        if (!part.help.empty()) {
            heading->append(*Gtk::make_managed<HelpMark>(part.valueType, part.help));
        }
        this->content.append(*heading);
        auto* current = Gtk::make_managed<Gtk::Label>(part.textForm);
        current->set_xalign(0);
        current->add_css_class("dim-label");
        current->set_selectable(true);
        this->content.append(*current);
        this->text.set_text(part.textForm);
        this->text.set_name("argument.text");
        this->text.add_css_class("monospace");
        const bool variableSlot = part.slot == "variable";
        std::vector<std::pair<std::string, std::string>> segments;
        if (variableSlot) {
            segments = {{"Variable", "Variable"}, {"Text", "Text"}};
        } else {
            segments = {{"Preset", "Preset"}, {"Variable", "Variable"}, {"Function", "Function"}, {"Value", "Value"}};
            if (part.valueType == "integer") {
                segments.emplace_back("Arithmetic", "Arithmetic");
            }
            segments.emplace_back("Text", "Text");
        }
        const std::string first = variableSlot ? "Variable" : "Text";
        this->kinds.emplace(segments, first, [this](std::string_view kind) {
            this->showKind(kind);
        });
        this->kinds->set_name("argument.kind");
        this->content.append(*this->kinds);
        auto* scroll = Gtk::make_managed<Gtk::ScrolledWindow>();
        scroll->set_child(this->body);
        scroll->set_max_content_height(240);
        scroll->set_propagate_natural_height(true);
        this->content.append(*scroll);
        this->content.append(this->text);
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        buttons->set_halign(Gtk::Align::END);
        auto* cancel = Gtk::make_managed<Gtk::Button>("Cancel");
        cancel->signal_clicked().connect([this] {
            this->close();
        });
        buttons->append(*cancel);
        auto* ok = Gtk::make_managed<Gtk::Button>("OK");
        ok->set_name("argument.ok");
        ok->add_css_class("suggested-action");
        ok->signal_clicked().connect([this, trigger = std::string(triggerName)] {
            const std::string value = this->text.get_text();
            if (value.empty()) {
                return;
            }
            this->editorModel.send(
                CommandText("triggers.arg.set").argument(trigger).argument(this->part.path).argument(value).text());
            this->close();
        });
        buttons->append(*ok);
        this->content.append(*buttons);
        this->set_child(this->content);
        this->set_default_widget(*ok);
        this->showKind(first);
    }

    Gtk::Entry& ArgumentDialog::textEntry() {
        return this->text;
    }

    Gtk::Button& ArgumentDialog::choice(std::string_view label, std::string value, std::string name) {
        auto* button = Gtk::make_managed<Gtk::Button>(std::string(label));
        button->add_css_class("flat");
        button->set_halign(Gtk::Align::START);
        button->set_name(name);
        button->signal_clicked().connect([this, value = std::move(value)] {
            this->text.set_text(value);
        });
        return *button;
    }

    void ArgumentDialog::showKind(std::string_view kind) {
        while (auto* child = this->body.get_first_child()) {
            this->body.remove(*child);
        }
        const auto& triggers = this->editorModel.mapTriggers;
        const auto& type = this->part.valueType;
        if (kind == "Preset") {
            for (const auto& preset: triggers.presets) {
                if (preset.valueType == type) {
                    this->body.append(this->choice(preset.label, preset.textForm, "argument.preset." + preset.label));
                }
            }
        } else if (kind == "Variable") {
            for (const auto& variable: triggers.variables) {
                if (type.empty() || variable.type == type) {
                    this->body.append(this->choice(variable.name, variable.name, "argument.variable." + variable.name));
                }
            }
            for (const auto& predefined: triggers.predefined) {
                if (type.empty() || predefined.valueType == type) {
                    this->body.append(this->choice(predefined.displayName + " of " + predefined.label,
                                                   predefined.reference,
                                                   "argument.variable." + predefined.reference));
                }
            }
        } else if (kind == "Function") {
            for (const auto& function: triggers.functions) {
                if (function.kind != "call" || (!type.empty() && function.returnType != type)) {
                    continue;
                }
                auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 4);
                row->append(this->choice(function.category + ": " + function.name,
                                         function.defaultText,
                                         "argument.function." + function.functionId));
                if (!function.help.empty()) {
                    row->append(*Gtk::make_managed<HelpMark>(function.name, function.help));
                }
                this->body.append(*row);
            }
        } else if (kind == "Value") {
            auto* value = Gtk::make_managed<Gtk::Entry>();
            value->set_name("argument.value");
            value->set_placeholder_text("Value");
            const bool textType = type == "text";
            value->signal_changed().connect([this, value, textType] {
                const std::string typed = value->get_text();
                this->text.set_text(textType ? triggerTextValue(typed) : typed);
            });
            this->body.append(*value);
        } else if (kind == "Arithmetic") {
            auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
            auto* left = Gtk::make_managed<Gtk::Entry>();
            left->set_text("0");
            left->set_name("argument.left");
            auto* right = Gtk::make_managed<Gtk::Entry>();
            right->set_text("0");
            right->set_name("argument.right");
            const auto compose = [this, left, right] {
                this->text.set_text("(" + std::string(left->get_text()) + ") " + this->operation + " (" +
                                    std::string(right->get_text()) + ")");
            };
            left->signal_changed().connect(compose);
            right->signal_changed().connect(compose);
            std::vector<std::pair<std::string, std::string>> operations;
            for (const auto* symbol: {"+", "-", "*", "/", "%", "&+", "&-", "&*"}) {
                operations.emplace_back(symbol, symbol);
            }
            auto* chooser = Gtk::make_managed<ChoiceDropDown>(operations,
                                                              this->operation,
                                                              [this, compose](std::string_view chosen) {
                                                                  this->operation = chosen;
                                                                  compose();
                                                              });
            chooser->set_name("argument.operator");
            row->append(*left);
            row->append(*chooser);
            row->append(*right);
            this->body.append(*row);
        }
    }
}
