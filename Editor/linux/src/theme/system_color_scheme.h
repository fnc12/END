#pragma once

#include "theme/color_scheme.h"

#include <giomm/dbusproxy.h>
#include <giomm/settings.h>
#include <glibmm/refptr.h>
#include <sigc++/signal.h>

#include <optional>

namespace end_editor::client {

    // Follows the system's light or dark appearance and applies it to GTK (gtk-application-prefer-dark-theme), live:
    // the XDG desktop portal's org.freedesktop.appearance color-scheme (what GNOME, KDE and the Flatpak sandbox
    // give), else GNOME's org.gnome.desktop.interface color-scheme setting. END_EDITOR_COLOR_SCHEME=light|dark
    // overrides both (the checks).
    class SystemColorScheme {
      public:
        SystemColorScheme();

        // Reads the preference and keeps following it.
        void follow();

        ColorScheme colorScheme() const;

        // Raised when the scheme applied changed.
        sigc::signal<void(ColorScheme)> changed;

      private:
        void apply(ColorScheme scheme);

        std::optional<ColorScheme> fromPortal();

        std::optional<ColorScheme> fromSettings();

        Glib::RefPtr<Gio::DBus::Proxy> portal;
        Glib::RefPtr<Gio::Settings> interfaceSettings;
        ColorScheme scheme = ColorScheme::noPreference;
    };
}
