#include "views/trigger_name_dialog.h"

#include "views/choice_drop_down.h"

#include <gtkmm/label.h>

namespace end_editor::client {

    TriggerNameDialog::TriggerNameDialog(Gtk::Window& parent,
                                         std::string_view title,
                                         std::string_view entryName,
                                         std::optional<std::vector<std::string>> categories,
                                         Done done) : done(std::move(done)) {
        this->set_title(std::string(title));
        this->set_transient_for(parent);
        this->set_resizable(false);
        this->content.set_margin(14);
        this->content.set_size_request(340, -1);
        auto* heading = Gtk::make_managed<Gtk::Label>(std::string(title));
        heading->add_css_class("heading");
        heading->set_xalign(0);
        this->content.append(*heading);
        this->name.set_name(std::string(entryName));
        this->name.signal_activate().connect(sigc::mem_fun(*this, &TriggerNameDialog::finish));
        this->content.append(this->name);
        if (categories) {
            std::vector<std::pair<std::string, std::string>> choices{{"(none)", ""}};
            for (const auto& choice: *categories) {
                choices.emplace_back(choice, choice);
            }
            this->category = categories->empty() ? "" : categories->front();
            auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
            auto* label = Gtk::make_managed<Gtk::Label>("Category");
            label->add_css_class("dim-label");
            row->append(*label);
            auto* chooser = Gtk::make_managed<ChoiceDropDown>(choices, this->category, [this](std::string_view chosen) {
                this->category = chosen;
            });
            chooser->set_name("triggers.newTriggerCategory");
            chooser->set_hexpand(true);
            row->append(*chooser);
            this->content.append(*row);
        }
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        buttons->set_halign(Gtk::Align::END);
        auto* cancel = Gtk::make_managed<Gtk::Button>("Cancel");
        cancel->signal_clicked().connect([this] {
            this->close();
        });
        buttons->append(*cancel);
        this->add.set_name("triggers.nameAdd");
        this->add.add_css_class("suggested-action");
        this->add.signal_clicked().connect(sigc::mem_fun(*this, &TriggerNameDialog::finish));
        buttons->append(this->add);
        this->content.append(*buttons);
        this->set_child(this->content);
        this->set_default_widget(this->add);
        this->name.grab_focus();
    }

    Gtk::Entry& TriggerNameDialog::nameEntry() {
        return this->name;
    }

    void TriggerNameDialog::finish() {
        const std::string text = this->name.get_text();
        if (text.empty()) {
            return;
        }
        this->done(text, this->category);
        this->close();
    }
}
