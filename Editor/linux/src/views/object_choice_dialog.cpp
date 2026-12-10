#include "views/object_choice_dialog.h"

#include <gtkmm/button.h>
#include <gtkmm/label.h>
#include <gtkmm/scrolledwindow.h>

#include <algorithm>
#include <cctype>

namespace end_editor::client {

    namespace {
        bool containsWithoutCase(std::string_view text, std::string_view part) {
            const auto found =
                std::search(text.begin(), text.end(), part.begin(), part.end(), [](char left, char right) {
                    return std::tolower(static_cast<unsigned char>(left)) ==
                           std::tolower(static_cast<unsigned char>(right));
                });
            return part.empty() || found != text.end();
        }

        std::string layerLabel(std::string_view layer) {
            if (layer == "copy") {
                return "Map copy";
            }
            if (layer == "override") {
                return "Map edit";
            }
            if (layer == "map") {
                return "Map";
            }
            return "";
        }
    }

    ObjectChoiceDialog::ObjectChoiceDialog(Gtk::Window& parent,
                                           EditorModel& editorModel,
                                           std::string_view title,
                                           bool withButtons,
                                           Chosen chosen) :
        editorModel(editorModel), withButtons(withButtons), chosen(std::move(chosen)) {
        this->set_title(std::string(title));
        this->set_name("mapobj.picker");
        this->set_transient_for(parent);
        this->set_modal(true);
        this->set_default_size(withButtons ? 760 : 420, 520);
        this->content.set_margin(10);
        this->searchEntry.set_name("mapobj.picker.search");
        this->searchEntry.set_placeholder_text("Search objects");
        this->searchEntry.signal_search_changed().connect(sigc::mem_fun(*this, &ObjectChoiceDialog::fill));
        this->content.append(this->searchEntry);
        auto* lists = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
        lists->set_vexpand(true);
        auto* objectScroll = Gtk::make_managed<Gtk::ScrolledWindow>();
        objectScroll->set_child(this->objectList);
        objectScroll->set_hexpand(true);
        this->objectList.set_name("mapobj.picker.list");
        this->objectList.signal_row_activated().connect([this](Gtk::ListBoxRow*) {
            this->accept();
        });
        this->objectList.signal_row_selected().connect([this](Gtk::ListBoxRow*) {
            this->fillButtons();
        });
        lists->append(*objectScroll);
        if (withButtons) {
            auto* buttonScroll = Gtk::make_managed<Gtk::ScrolledWindow>();
            buttonScroll->set_child(this->buttonList);
            buttonScroll->set_size_request(320, -1);
            this->buttonList.set_name("mapobj.ability.buttons");
            this->buttonList.signal_row_activated().connect([this](Gtk::ListBoxRow*) {
                this->accept();
            });
            lists->append(*buttonScroll);
        }
        this->content.append(*lists);
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        buttons->set_halign(Gtk::Align::END);
        auto* cancel = Gtk::make_managed<Gtk::Button>("Cancel");
        cancel->set_name("mapobj.picker.cancel");
        cancel->signal_clicked().connect([this] {
            this->close();
        });
        auto* ok = Gtk::make_managed<Gtk::Button>("Choose");
        ok->set_name("mapobj.picker.ok");
        ok->add_css_class("suggested-action");
        ok->signal_clicked().connect(sigc::mem_fun(*this, &ObjectChoiceDialog::accept));
        buttons->append(*cancel);
        buttons->append(*ok);
        this->content.append(*buttons);
        this->set_child(this->content);
        this->fill();
        this->searchEntry.grab_focus();
    }

    Gtk::SearchEntry& ObjectChoiceDialog::search() {
        return this->searchEntry;
    }

    Gtk::ListBox& ObjectChoiceDialog::objects() {
        return this->objectList;
    }

    Gtk::ListBox& ObjectChoiceDialog::buttons() {
        return this->buttonList;
    }

    void ObjectChoiceDialog::fill() {
        const std::string text = this->searchEntry.get_text();
        while (auto* child = this->objectList.get_first_child()) {
            this->objectList.remove(*child);
        }
        int shown = 0;
        for (const auto& objectRow: this->editorModel.objects) {
            if (shown >= 400) {
                break;
            }
            if (!containsWithoutCase(objectRow.name, text) && !containsWithoutCase(objectRow.displayText, text)) {
                continue;
            }
            ++shown;
            std::string label =
                objectRow.displayText.empty() ? objectRow.name : objectRow.name + "  ·  " + objectRow.displayText;
            if (!objectRow.layer.empty()) {
                label += "  [" + layerLabel(objectRow.layer) + "]";
            }
            auto* line = Gtk::make_managed<Gtk::Label>(label);
            line->set_xalign(0);
            line->set_ellipsize(Pango::EllipsizeMode::END);
            auto* row = Gtk::make_managed<Gtk::ListBoxRow>();
            row->set_child(*line);
            row->set_name(objectRow.name);
            this->objectList.append(*row);
        }
        this->fillButtons();
    }

    void ObjectChoiceDialog::fillButtons() {
        if (!this->withButtons) {
            return;
        }
        while (auto* child = this->buttonList.get_first_child()) {
            this->buttonList.remove(*child);
        }
        auto* selected = this->objectList.get_selected_row();
        if (selected == nullptr) {
            return;
        }
        const std::string name = selected->get_name();
        for (const auto& objectRow: this->editorModel.objects) {
            if (objectRow.name != name) {
                continue;
            }
            const auto slots = this->editorModel.slots(objectRow);
            for (std::size_t slot = 0; slot < slots.size(); ++slot) {
                const auto& buttonName = slots.at(slot);
                if (buttonName.empty()) {
                    continue;
                }
                const auto* button = this->editorModel.commandButton(buttonName);
                std::string label = std::to_string(slot + 1) + ": ";
                if (button && !button->text.empty()) {
                    std::string text = button->text;
                    text.erase(std::remove(text.begin(), text.end(), '&'), text.end());
                    label += text;
                } else {
                    label += buttonName;
                }
                label += "  (" + (button ? button->command : std::string("?")) + ")";
                auto* line = Gtk::make_managed<Gtk::Label>(label);
                line->set_xalign(0);
                auto* row = Gtk::make_managed<Gtk::ListBoxRow>();
                row->set_child(*line);
                row->set_name(buttonName);
                this->buttonList.append(*row);
            }
            break;
        }
    }

    void ObjectChoiceDialog::accept() {
        auto* object = this->objectList.get_selected_row();
        if (object == nullptr) {
            return;
        }
        std::string button;
        if (this->withButtons) {
            auto* buttonRow = this->buttonList.get_selected_row();
            if (buttonRow == nullptr) {
                return;
            }
            button = buttonRow->get_name();
        }
        const std::string objectName = object->get_name();
        this->close();
        if (this->chosen) {
            this->chosen(objectName, button);
        }
    }
}
