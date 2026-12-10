#include "views/help_mark.h"

#include <gtkmm/box.h>
#include <gtkmm/label.h>
#include <gtkmm/popover.h>

namespace end_editor::client {

    HelpMark::HelpMark(std::string_view title, std::string_view help) {
        // A label as its child: no drop-down arrow next to the "?".
        auto* mark = Gtk::make_managed<Gtk::Label>("?");
        this->set_child(*mark);
        this->add_css_class("flat");
        this->add_css_class("circular");
        this->add_css_class("help-mark");
        this->set_valign(Gtk::Align::CENTER);
        this->set_tooltip_text(std::string(title.empty() ? help : title));
        auto* box = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::VERTICAL, 6);
        box->set_margin(10);
        if (!title.empty()) {
            auto* heading = Gtk::make_managed<Gtk::Label>(std::string(title));
            heading->add_css_class("heading");
            heading->set_xalign(0);
            heading->set_wrap(true);
            box->append(*heading);
        }
        auto* text = Gtk::make_managed<Gtk::Label>(std::string(help));
        text->set_wrap(true);
        text->set_max_width_chars(60);
        text->set_xalign(0);
        text->set_selectable(true);
        box->append(*text);
        auto* popover = Gtk::make_managed<Gtk::Popover>();
        popover->set_child(*box);
        this->set_popover(*popover);
    }
}
