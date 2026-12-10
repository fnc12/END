#include "views/button_choice_dialog.h"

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
    }

    ButtonChoiceDialog::ButtonChoiceDialog(Gtk::Window& parent,
                                           EditorModel& editorModel,
                                           std::string_view title,
                                           Chosen chosen) : editorModel(editorModel), chosen(std::move(chosen)) {
        this->set_title(std::string(title));
        this->set_name("mapobj.buttonPicker");
        this->set_transient_for(parent);
        this->set_modal(true);
        this->set_default_size(560, 520);
        this->content.set_margin(10);
        this->searchEntry.set_placeholder_text("Search command buttons");
        this->searchEntry.set_name("mapobj.buttonPicker.search");
        this->searchEntry.signal_search_changed().connect(sigc::mem_fun(*this, &ButtonChoiceDialog::fill));
        this->content.append(this->searchEntry);
        auto* scroll = Gtk::make_managed<Gtk::ScrolledWindow>();
        scroll->set_child(this->buttonList);
        scroll->set_vexpand(true);
        this->buttonList.set_name("mapobj.buttonPicker.list");
        this->buttonList.signal_row_activated().connect([this](Gtk::ListBoxRow*) {
            this->accept();
        });
        this->content.append(*scroll);
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        buttons->set_halign(Gtk::Align::END);
        auto* cancel = Gtk::make_managed<Gtk::Button>("Cancel");
        cancel->signal_clicked().connect([this] {
            this->close();
        });
        auto* ok = Gtk::make_managed<Gtk::Button>("Choose");
        ok->add_css_class("suggested-action");
        ok->signal_clicked().connect(sigc::mem_fun(*this, &ButtonChoiceDialog::accept));
        buttons->append(*cancel);
        buttons->append(*ok);
        this->content.append(*buttons);
        this->set_child(this->content);
        this->fill();
        this->searchEntry.grab_focus();
    }

    Gtk::ListBox& ButtonChoiceDialog::buttons() {
        return this->buttonList;
    }

    void ButtonChoiceDialog::fill() {
        const std::string text = this->searchEntry.get_text();
        while (auto* child = this->buttonList.get_first_child()) {
            this->buttonList.remove(*child);
        }
        int shown = 0;
        // The map is ordered by name already.
        for (const auto& [name, button]: this->editorModel.commandButtons) {
            if (shown >= 500) {
                break;
            }
            if (!containsWithoutCase(name, text) && !containsWithoutCase(button.text, text)) {
                continue;
            }
            ++shown;
            std::string label = button.text;
            label.erase(std::remove(label.begin(), label.end(), '&'), label.end());
            label = label.empty() || label == name ? name + "  (" + button.command + ")"
                                                   : name + "  ·  " + label + "  (" + button.command + ")";
            auto* line = Gtk::make_managed<Gtk::Label>(label);
            line->set_xalign(0);
            line->set_ellipsize(Pango::EllipsizeMode::END);
            auto* row = Gtk::make_managed<Gtk::ListBoxRow>();
            row->set_child(*line);
            row->set_name(name);
            this->buttonList.append(*row);
        }
    }

    void ButtonChoiceDialog::accept() {
        auto* row = this->buttonList.get_selected_row();
        if (row == nullptr) {
            return;
        }
        const std::string name = row->get_name();
        this->close();
        if (this->chosen) {
            this->chosen(name);
        }
    }
}
