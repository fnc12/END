#include "model/settings.h"

#include <glibmm/keyfile.h>
#include <glibmm/miscutils.h>

namespace end_editor::client {

    namespace {
        constexpr auto group = "editor";
    }

    Settings::Settings(std::filesystem::path file) : file(std::move(file)) {}

    void Settings::load() {
        try {
            const auto keyFile = Glib::KeyFile::create();
            keyFile->load_from_file(this->file.string());
            const auto text = [&keyFile](const char* key, std::string& value) {
                if (keyFile->has_key(group, key)) {
                    value = keyFile->get_string(group, key);
                }
            };
            const auto number = [&keyFile](const char* key, int& value) {
                if (keyFile->has_key(group, key)) {
                    value = keyFile->get_integer(group, key);
                }
            };
            text("last_game_directory", this->lastGameDirectory);
            text("base_game_directory", this->baseGameDirectory);
            text("mode", this->mode);
            number("window_width", this->windowWidth);
            number("window_height", this->windowHeight);
        } catch (const Glib::Error&) {
            // No file yet, or a damaged one: the defaults.
        }
    }

    void Settings::save() const {
        const auto keyFile = Glib::KeyFile::create();
        keyFile->set_string(group, "last_game_directory", this->lastGameDirectory);
        keyFile->set_string(group, "base_game_directory", this->baseGameDirectory);
        keyFile->set_string(group, "mode", this->mode);
        keyFile->set_integer(group, "window_width", this->windowWidth);
        keyFile->set_integer(group, "window_height", this->windowHeight);
        std::error_code error;
        std::filesystem::create_directories(this->file.parent_path(), error);
        try {
            keyFile->save_to_file(this->file.string());
        } catch (const Glib::Error&) {
            // A read-only home: the settings are not kept, the editor works on.
        }
    }

    std::filesystem::path Settings::defaultFile() {
        return std::filesystem::path(Glib::get_user_config_dir()) / "END Editor" / "settings.ini";
    }
}
