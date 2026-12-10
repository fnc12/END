#include "theme/system_color_scheme.h"

#include <giomm/settingsschemasource.h>
#include <glibmm/variant.h>
#include <gtk/gtk.h>
#include <gtkmm/settings.h>

#include <cstdlib>
#include <string_view>

namespace end_editor::client {

    namespace {
        constexpr auto portalNamespace = "org.freedesktop.appearance";
        constexpr auto portalKey = "color-scheme";

        ColorScheme fromNumber(guint32 number) {
            switch (number) {
                case 1:
                    return ColorScheme::dark;
                case 2:
                    return ColorScheme::light;
                default:
                    return ColorScheme::noPreference;
            }
        }

        // A variant that may hold its value inside one or two more variants (the portal's ReadOne / Read).
        guint32 unwrapNumber(Glib::VariantBase variant) {
            while (variant.gobj() && variant.is_of_type(Glib::VARIANT_TYPE_VARIANT)) {
                variant = Glib::VariantBase::cast_dynamic<Glib::Variant<Glib::VariantBase>>(variant).get();
            }
            if (variant.gobj() && variant.is_of_type(Glib::VARIANT_TYPE_UINT32)) {
                return Glib::VariantBase::cast_dynamic<Glib::Variant<guint32>>(variant).get();
            }
            return 0;
        }
    }

    SystemColorScheme::SystemColorScheme() = default;

    ColorScheme SystemColorScheme::colorScheme() const {
        return this->scheme;
    }

    void SystemColorScheme::follow() {
        if (const char* forced = std::getenv("END_EDITOR_COLOR_SCHEME")) {
            const std::string_view value = forced;
            this->apply(value == "dark" ? ColorScheme::dark : ColorScheme::light);
            return;
        }
        if (auto portalScheme = this->fromPortal()) {
            this->apply(*portalScheme);
            return;
        }
        if (auto settingsScheme = this->fromSettings()) {
            this->apply(*settingsScheme);
            return;
        }
        this->apply(ColorScheme::noPreference);
    }

    std::optional<ColorScheme> SystemColorScheme::fromPortal() {
        try {
            this->portal = Gio::DBus::Proxy::create_for_bus_sync(Gio::DBus::BusType::SESSION,
                                                                 "org.freedesktop.portal.Desktop",
                                                                 "/org/freedesktop/portal/desktop",
                                                                 "org.freedesktop.portal.Settings");
            const auto parameters =
                Glib::VariantContainerBase::create_tuple({Glib::Variant<Glib::ustring>::create(portalNamespace),
                                                          Glib::Variant<Glib::ustring>::create(portalKey)});
            const auto result = this->portal->call_sync("ReadOne", parameters);
            Glib::VariantBase value;
            result.get_child(value, 0);
            const auto portalScheme = fromNumber(unwrapNumber(value));
            this->portal->signal_signal().connect([this](const Glib::ustring&,
                                                         const Glib::ustring& signalName,
                                                         const Glib::VariantContainerBase& signalParameters) {
                if (signalName != "SettingChanged" || signalParameters.get_n_children() < 3) {
                    return;
                }
                Glib::Variant<Glib::ustring> changedNamespace;
                Glib::Variant<Glib::ustring> changedKey;
                signalParameters.get_child(changedNamespace, 0);
                signalParameters.get_child(changedKey, 1);
                if (changedNamespace.get() != portalNamespace || changedKey.get() != portalKey) {
                    return;
                }
                Glib::VariantBase changedValue;
                signalParameters.get_child(changedValue, 2);
                this->apply(fromNumber(unwrapNumber(changedValue)));
            });
            return portalScheme;
        } catch (const Glib::Error&) {
            // No portal (a bare X server, an old desktop): GNOME's setting, if any.
            this->portal.reset();
            return std::nullopt;
        }
    }

    std::optional<ColorScheme> SystemColorScheme::fromSettings() {
        const auto source = Gio::SettingsSchemaSource::get_default();
        if (!source || !source->lookup("org.gnome.desktop.interface", true)) {
            return std::nullopt;
        }
        this->interfaceSettings = Gio::Settings::create("org.gnome.desktop.interface");
        const auto read = [this] {
            const auto value = this->interfaceSettings->get_string("color-scheme");
            if (value == "prefer-dark") {
                return ColorScheme::dark;
            }
            if (value == "prefer-light") {
                return ColorScheme::light;
            }
            return ColorScheme::noPreference;
        };
        this->interfaceSettings->signal_changed("color-scheme").connect([this, read](const Glib::ustring&) {
            this->apply(read());
        });
        return read();
    }

    void SystemColorScheme::apply(ColorScheme colorScheme) {
        this->scheme = colorScheme;
        if (auto settings = Gtk::Settings::get_default()) {
            GtkSettings* gtkSettings = settings->gobj();
            if (g_object_class_find_property(G_OBJECT_GET_CLASS(gtkSettings), "gtk-interface-color-scheme")) {
                // GTK 4.20 and later (the Flatpak's GNOME runtime): the scheme itself, GtkInterfaceColorScheme's
                // default (1), dark (2) or light (3); gtk-application-prefer-dark-theme is deprecated there.
                int value = 1;
                if (colorScheme == ColorScheme::dark) {
                    value = 2;
                } else if (colorScheme == ColorScheme::light) {
                    value = 3;
                }
                g_object_set(gtkSettings, "gtk-interface-color-scheme", value, nullptr);
            } else {
                settings->property_gtk_application_prefer_dark_theme() = colorScheme == ColorScheme::dark;
            }
        }
        this->changed.emit(colorScheme);
    }
}
