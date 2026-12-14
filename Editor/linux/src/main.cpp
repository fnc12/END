// END Editor for Linux: a native gtkmm-4 client of the editor core (Editor/core), like the macOS (SwiftUI) and Windows
// (WPF) clients. Commands go to the core through its C ABI on the core's own thread; everything shown is read from
// the core's SQLite store with the client's own read-only connection (sqlite_orm, the pinned SQLite).
//
//   end-editor [--play-app <game>]
//   end-editor --find-game   (prints the Zero Hour folder a start opens, as the editor finds it, and exits; 3: none)
//   end-editor --ui-check <zh> <base> <map path> <out.txt>
//   end-editor --play-check <zh> <base> <map path> <out.txt>
//   end-editor --screenshot <zh> <base> <map path> <out.png> [--size <w>x<h>] [--look <x> <y> <distance> <yaw°> <pitch°>]
//       [--pane <map|triggers|triggers-text|scripts>] [--trigger <name>] [--script <name>]
//       [--dialog <new-map|map-properties>]
//       [--object <name>]   (the Objects mode with that object and its model)

#include "core/command_text.h"
#include "model/editor_model.h"
#include "model/game_folders.h"
#include "model/settings.h"
#include "theme/system_color_scheme.h"
#include "views/main_window.h"
#include "views/play_check.h"
#include "views/screenshot_run.h"
#include "views/ui_check.h"

#include <glibmm/miscutils.h>
#include <gdkmm/display.h>
#include <gtkmm/application.h>
#include <gtkmm/cssprovider.h>
#include <gtkmm/stylecontext.h>

#include <array>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
    // A little of the other clients' look GTK's theme lacks: the "?" marks small.
    constexpr auto styleSheet = R"(
.help-mark { min-width: 18px; min-height: 18px; padding: 0; font-size: 0.8em; font-weight: bold; }
.help-mark > button { min-width: 18px; min-height: 18px; padding: 0; }
.changed-in-session { color: #9E52F2; }
.script-badge { font-size: 0.8em; padding: 0 5px; border-radius: 6px; background: alpha(currentColor, 0.12); }
.script-chip { padding: 1px 6px; border-radius: 4px; background: alpha(currentColor, 0.12); }
.script-hints { padding: 8px 10px; border-radius: 6px; background: alpha(#3584e4, 0.10); }
.script-or-block { padding: 8px; border-radius: 6px; border: 1px solid #8E44AD; }
.script-joiner { color: #8E44AD; font-weight: bold; font-size: 0.85em; }
.focused-line { background-color: alpha(#E02020, 0.19); border-radius: 4px; }
.map-object-badge { background-color: #9E52F2; color: white; border-radius: 3px; padding: 1px 6px; font-size: 0.85em; }
.command-slot { background: #2B2F36; color: white; }
.command-slot-empty { background: transparent; }
.command-slot-empty .command-slot-text { opacity: 0.5; }
.command-slot-changed { background: #3A225A; box-shadow: inset 0 0 0 2px #9E52F2; }
.command-slot-text { font-size: 0.75em; }
)";
}

int main(int argumentCount, char* arguments[]) {
    using namespace end_editor::client;
    const std::vector<std::string_view> options(arguments + 1, arguments + argumentCount);
    if (options.size() == 1 && options.at(0) == "--find-game") {
        Settings settings(Settings::defaultFile());
        settings.load();
        const auto found = GameFolders::fromEnvironment().initialGameDirectory(settings.lastGameDirectory);
        std::cout << "game folder: " << (found ? found->string() : std::string("none")) << std::endl;
        return found ? 0 : 3;
    }
    std::optional<std::vector<std::string>> screenshot;
    std::optional<std::vector<std::string>> uiCheck;
    std::optional<std::vector<std::string>> playCheck;
    std::string playApp;
    std::optional<std::array<float, 5>> look;
    std::string pane = "map";
    std::string script;
    std::string dialog;
    std::string trigger;
    std::string object;
    int width = 0;
    int height = 0;
    for (std::size_t at = 0; at < options.size(); ++at) {
        if (options.at(at) == "--screenshot" && at + 4 < options.size()) {
            screenshot = std::vector<std::string>{std::string(options.at(at + 1)),
                                                  std::string(options.at(at + 2)),
                                                  std::string(options.at(at + 3)),
                                                  std::string(options.at(at + 4))};
            at += 4;
        } else if (options.at(at) == "--ui-check" && at + 4 < options.size()) {
            uiCheck = std::vector<std::string>{std::string(options.at(at + 1)),
                                               std::string(options.at(at + 2)),
                                               std::string(options.at(at + 3)),
                                               std::string(options.at(at + 4))};
            at += 4;
        } else if (options.at(at) == "--play-check" && at + 4 < options.size()) {
            playCheck = std::vector<std::string>{std::string(options.at(at + 1)),
                                                 std::string(options.at(at + 2)),
                                                 std::string(options.at(at + 3)),
                                                 std::string(options.at(at + 4))};
            at += 4;
        } else if (options.at(at) == "--play-app" && at + 1 < options.size()) {
            playApp = options.at(++at);
        } else if (options.at(at) == "--look" && at + 5 < options.size()) {
            std::array<float, 5> values{};
            for (std::size_t index = 0; index < values.size(); ++index) {
                values.at(index) = float(std::atof(std::string(options.at(at + 1 + index)).c_str()));
            }
            look = values;
            at += 5;
        } else if (options.at(at) == "--pane" && at + 1 < options.size()) {
            pane = options.at(++at);
        } else if (options.at(at) == "--script" && at + 1 < options.size()) {
            script = options.at(++at);
        } else if (options.at(at) == "--dialog" && at + 1 < options.size()) {
            dialog = options.at(++at);
        } else if (options.at(at) == "--trigger" && at + 1 < options.size()) {
            trigger = options.at(++at);
        } else if (options.at(at) == "--object" && at + 1 < options.size()) {
            object = options.at(++at);
        } else if (options.at(at) == "--size" && at + 1 < options.size()) {
            const std::string size(options.at(++at));
            const auto cross = size.find('x');
            if (cross != std::string::npos) {
                width = std::atoi(size.substr(0, cross).c_str());
                height = std::atoi(size.substr(cross + 1).c_str());
            }
        }
    }
    // The games a check starts with Play stay silent (the game's -noaudio).
    const bool check = screenshot || uiCheck || playCheck;
    if (check) {
        Glib::setenv("GENERALSX_NO_AUDIO", "1", true);
    }
    auto application = Gtk::Application::create("studio.fnc.END.Editor", Gio::Application::Flags::NON_UNIQUE);
    Settings settings(screenshot ? std::filesystem::path(Glib::get_tmp_dir()) / "end-editor-screenshot.ini"
                                 : Settings::defaultFile());
    if (!screenshot) {
        settings.load();
    }
    if (width > 0 && height > 0) {
        settings.windowWidth = width;
        settings.windowHeight = height;
    }
    std::string databasePath;
    if (check) {
        databasePath = (std::filesystem::path(Glib::get_tmp_dir()) / "end-editor-check.sqlite").string();
    }
    std::optional<EditorModel> editorModel;
    std::optional<SystemColorScheme> systemColorScheme;
    std::optional<MainWindow> mainWindow;
    std::optional<ScreenshotRun> screenshotRun;
    std::optional<UiCheck> uiCheckRun;
    std::optional<PlayCheck> playCheckRun;
    application->signal_activate().connect([&] {
        systemColorScheme.emplace();
        systemColorScheme->follow();
        auto provider = Gtk::CssProvider::create();
        provider->load_from_data(styleSheet);
        Gtk::StyleProvider::add_provider_for_display(Gdk::Display::get_default(),
                                                     provider,
                                                     GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
        editorModel.emplace(databasePath, settings, GameFolders::fromEnvironment());
        for (const auto& [action, keys]: MainWindow::accelerators()) {
            application->set_accels_for_action(action, keys);
        }
        // The windows' icon (X11; Wayland shows the desktop file's): the editor's, installed in hicolor under the app id.
        Gtk::Window::set_default_icon_name("studio.fnc.END.Editor");
        mainWindow.emplace(*editorModel);
        application->add_window(*mainWindow);
        mainWindow->present();
        if (screenshot) {
            editorModel->start(screenshot->at(0), screenshot->at(1));
            screenshotRun.emplace(*editorModel, *mainWindow, application, screenshot->at(2), screenshot->at(3));
            screenshotRun->look = look;
            screenshotRun->pane = pane;
            screenshotRun->script = script;
            screenshotRun->dialog = dialog;
            screenshotRun->trigger = trigger;
            screenshotRun->object = object;
            screenshotRun->start();
        } else if (playCheck) {
            editorModel->start(playCheck->at(0), playCheck->at(1));
            playCheckRun.emplace(*editorModel, *mainWindow, application, playCheck->at(2), playCheck->at(3));
            playCheckRun->start();
        } else if (uiCheck) {
            editorModel->start(uiCheck->at(0), uiCheck->at(1));
            uiCheckRun.emplace(*editorModel, *mainWindow, application, uiCheck->at(2), uiCheck->at(3));
            uiCheckRun->start();
        } else {
            if (!editorModel->start()) {
                mainWindow->askForGameFolder();
            }
            if (!playApp.empty()) {
                editorModel->send(CommandText("play.app").argument(playApp).text());
            }
        }
    });
    application->signal_shutdown().connect([&] {
        // Nothing the core's thread still posts reaches the views being taken down.
        if (editorModel) {
            editorModel->changed.clear();
        }
        mainWindow.reset();
        if (editorModel) {
            editorModel->shutdown();
        }
    });
    const int code = application->run(1, arguments);
    if (screenshotRun) {
        return screenshotRun->exitCode;
    }
    if (uiCheckRun) {
        return uiCheckRun->failures;
    }
    if (playCheckRun) {
        return playCheckRun->exitCode;
    }
    return code;
}
