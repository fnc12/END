#include "views/name_prompt.h"

#include <gtkmm/button.h>
#include <gtkmm/label.h>

namespace end_editor::client {

    NamePrompt::NamePrompt(Gtk::Window& parent,
                           std::string_view title,
                           std::string_view question,
                           std::string_view value,
                           std::string_view confirm,
                           Accepted accepted) : accepted(std::move(accepted)) {
        this->set_title(std::string(title));
        this->set_name("mapobj.namePrompt");
        this->set_transient_for(parent);
        this->set_modal(true);
        this->set_resizable(false);
        this->content.set_margin(16);
        this->content.set_size_request(380, -1);
        auto* text = Gtk::make_managed<Gtk::Label>(std::string(question));
        text->set_xalign(0);
        text->set_wrap(true);
        this->content.append(*text);
        this->name.set_text(std::string(value));
        this->name.set_name("mapobj.namePrompt.name");
        this->name.signal_activate().connect(sigc::mem_fun(*this, &NamePrompt::accept));
        this->content.append(this->name);
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        buttons->set_halign(Gtk::Align::END);
        auto* cancel = Gtk::make_managed<Gtk::Button>("Cancel");
        cancel->set_name("mapobj.namePrompt.cancel");
        cancel->signal_clicked().connect([this] {
            this->close();
        });
        auto* ok = Gtk::make_managed<Gtk::Button>(std::string(confirm));
        ok->set_name("mapobj.namePrompt.ok");
        ok->add_css_class("suggested-action");
        ok->signal_clicked().connect(sigc::mem_fun(*this, &NamePrompt::accept));
        buttons->append(*cancel);
        buttons->append(*ok);
        this->content.append(*buttons);
        this->set_child(this->content);
        this->name.grab_focus();
    }

    Gtk::Entry& NamePrompt::entry() {
        return this->name;
    }

    void NamePrompt::accept() {
        std::string text = this->name.get_text();
        const auto first = text.find_first_not_of(" \t");
        const auto last = text.find_last_not_of(" \t");
        if (first == std::string::npos) {
            return;
        }
        text = text.substr(first, last - first + 1);
        this->close();
        if (this->accepted) {
            this->accepted(text);
        }
    }
}
