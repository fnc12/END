#pragma once

#include <gtkmm/widget.h>

#include <string_view>

namespace end_editor::client {

    // Draws a widget (the whole window, its header bar and the GL map view included) as GTK draws it, into a PNG, at the
    // display's scale.
    class WindowScreenshot {
      public:
        // False when it could not be drawn or written.
        bool save(Gtk::Widget& widget, std::string_view path) const;
    };
}
