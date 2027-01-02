#pragma once

#include <gtkmm/widget.h>

#include <string_view>

namespace end_editor::client {

    // Draws a widget (the whole window, its header bar and the GL map view included) as GTK draws it, into a PNG, at the
    // display's scale.
    class WindowScreenshot {
      public:
        // What stopped it, empty when the PNG is written: a window in the middle of a relayout draws nothing for a
        // moment, so the caller can try again.
        std::string_view save(Gtk::Widget& widget, std::string_view path) const;
    };
}
