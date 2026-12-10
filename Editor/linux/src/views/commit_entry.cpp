#include "views/commit_entry.h"

#include <gtkmm/eventcontrollerfocus.h>

namespace end_editor::client {

    CommitEntry::CommitEntry(std::string_view text, Commit commit, int widthInCharacters) :
        commit(std::move(commit)), committed(text) {
        this->set_text(std::string(text));
        if (widthInCharacters > 0) {
            this->set_width_chars(widthInCharacters);
            this->set_max_width_chars(widthInCharacters);
        }
        this->signal_activate().connect([this] {
            this->commitText();
        });
        auto focus = Gtk::EventControllerFocus::create();
        focus->signal_leave().connect([this] {
            if (std::string(this->get_text()) != this->committed) {
                this->commitText();
            }
        });
        this->add_controller(focus);
    }

    void CommitEntry::commitText() {
        this->committed = this->get_text();
        if (this->commit) {
            this->commit(this->committed);
        }
    }

    void CommitEntry::show(std::string_view text) {
        if (this->has_focus() || std::string(this->get_text()) != this->committed) {
            return;
        }
        this->committed = text;
        this->set_text(this->committed);
    }
}
