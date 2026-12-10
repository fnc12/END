#pragma once

#include <gtkmm/entry.h>

#include <functional>
#include <string>
#include <string_view>

namespace end_editor::client {

    // A text field that sends its text when it is committed (Enter, or the focus leaving it with a changed text),
    // as the other clients' commit fields: typing alone changes nothing.
    class CommitEntry : public Gtk::Entry {
      public:
        using Commit = std::function<void(std::string_view)>;

        CommitEntry(std::string_view text, Commit commit, int widthInCharacters = 0);

        // Shows the store's value, unless the user is typing in it.
        void show(std::string_view text);

      private:
        void commitText();

        Commit commit;
        std::string committed;
    };
}
