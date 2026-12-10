#pragma once

#include "core/core_library.h"

#include <gtkmm/textbuffer.h>

#include <array>
#include <cstdint>

namespace end_editor::client {

    // Colors a trigger's text form in a text buffer by the core's own tokens (end_editor_trigger_tokens), in the other
    // clients' colors (Visual Studio's light and dark ones, picked by the theme). The whole text is tokenized again on
    // every change: a trigger's text is short and a token takes about a microsecond.
    class TriggerTextHighlighter {
      public:
        // `dark`: the dark theme's colors.
        TriggerTextHighlighter(Glib::RefPtr<Gtk::TextBuffer> textBuffer, bool dark);

        void highlight();

        // How many tokens the last highlight colored, for the checks.
        int coloredTokens = 0;

      private:
        Glib::RefPtr<Gtk::TextBuffer> textBuffer;
        CoreLibrary coreLibrary;
        // A tag per token kind (END_EDITOR_TOKEN_*), none for the kinds drawn in the text's own color.
        std::array<Glib::RefPtr<Gtk::TextTag>, 14> tags;
    };
}
