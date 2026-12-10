#include "views/play_settings_view.h"

#include "core/command_text.h"
#include "views/choice_drop_down.h"
#include "views/commit_entry.h"
#include "views/segmented_choice.h"

#include <giomm/file.h>
#include <gtkmm/button.h>
#include <gtkmm/filedialog.h>
#include <gtkmm/label.h>

#include <algorithm>
#include <filesystem>

namespace end_editor::client {

    PlaySettingsView::PlaySettingsView(EditorModel& editorModel, Gtk::Window& window) :
        Gtk::Box(Gtk::Orientation::VERTICAL, 6), editorModel(editorModel), window(window) {
        this->set_name("play.settings");
        this->set_margin(12);
        this->set_size_request(460, -1);
        this->refresh();
    }

    void PlaySettingsView::field(std::string_view label, Gtk::Widget& widget) {
        auto* row = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 8);
        auto* text = Gtk::make_managed<Gtk::Label>(std::string(label));
        text->set_xalign(0);
        text->set_size_request(110, -1);
        text->add_css_class("dim-label");
        row->append(*text);
        widget.set_hexpand(true);
        row->append(widget);
        this->append(*row);
    }

    void PlaySettingsView::refresh() {
        while (auto* child = this->get_first_child()) {
            this->remove(*child);
        }
        const auto& play = this->editorModel.playRow;
        auto* title = Gtk::make_managed<Gtk::Label>("Play Settings");
        title->add_css_class("title-4");
        title->set_xalign(0);
        this->append(*title);
        std::vector<std::pair<std::string, std::string>> factions{{"Random", "Random"}};
        for (const auto& faction: this->editorModel.factions) {
            factions.emplace_back(faction.name, faction.name);
        }
        auto* faction = Gtk::make_managed<ChoiceDropDown>(factions, play.faction, [this](std::string_view chosen) {
            this->editorModel.send(CommandText("play.faction").argument(chosen).text());
        });
        faction->set_name("play.faction");
        this->field("Faction", *faction);
        std::vector<std::pair<std::string, std::string>> colors{{"Random", "Random"}};
        // The first entry of a name is the one play.color means.
        for (const auto& color: this->editorModel.playerColors) {
            const bool first = std::none_of(colors.begin() + 1, colors.end(), [&color](const auto& choice) {
                return choice.second == color.name;
            });
            if (first) {
                const std::string label =
                    color.name.starts_with("Color") && color.name.size() > 5 ? color.name.substr(5) : color.name;
                colors.emplace_back(label, color.name);
            }
        }
        auto* color = Gtk::make_managed<ChoiceDropDown>(colors, play.color, [this](std::string_view chosen) {
            this->editorModel.send(CommandText("play.color").argument(chosen).text());
        });
        color->set_name("play.color");
        this->field("Color", *color);
        std::vector<std::pair<std::string, std::string>> starts{{"Random", "0"}};
        for (int start = 1; start <= 8; ++start) {
            starts.emplace_back(std::to_string(start), std::to_string(start));
        }
        auto* start =
            Gtk::make_managed<ChoiceDropDown>(starts,
                                              std::to_string(play.startPosition),
                                              [this](std::string_view chosen) {
                                                  this->editorModel.send("play.start\t" + std::string(chosen));
                                              });
        start->set_name("play.start");
        this->field("Start position", *start);
        std::vector<std::pair<std::string, std::string>> opponents;
        for (int count = 0; count < 8; ++count) {
            opponents.emplace_back(std::to_string(count), std::to_string(count));
        }
        auto* ai =
            Gtk::make_managed<ChoiceDropDown>(opponents, std::to_string(play.aiCount), [this](std::string_view chosen) {
                this->editorModel.send("play.ai\t" + std::string(chosen));
            });
        ai->set_name("play.ai");
        this->field("AI opponents", *ai);
        auto* difficulty = Gtk::make_managed<SegmentedChoice>(
            std::vector<std::pair<std::string, std::string>>{{"Easy", "easy"}, {"Medium", "medium"}, {"Hard", "hard"}},
            play.aiDifficulty,
            [this](std::string_view chosen) {
                this->editorModel.send(CommandText("play.difficulty").argument(chosen).text());
            });
        difficulty->set_name("play.difficulty");
        difficulty->set_hexpand(false);
        this->field("AI difficulty", *difficulty);
        auto* app = Gtk::make_managed<CommitEntry>(play.app, [this](std::string_view text) {
            this->editorModel.send(CommandText("play.app").argument(text).text());
        });
        app->set_name("play.app");
        this->field("Game app", *app);
        auto* buttons = Gtk::make_managed<Gtk::Box>(Gtk::Orientation::HORIZONTAL, 6);
        auto* choose = Gtk::make_managed<Gtk::Button>("Choose…");
        choose->set_name("play.choose");
        choose->signal_clicked().connect(sigc::mem_fun(*this, &PlaySettingsView::chooseApp));
        auto* defaultApp = Gtk::make_managed<Gtk::Button>("Default");
        defaultApp->set_name("play.default");
        defaultApp->set_sensitive(!play.app.empty());
        defaultApp->signal_clicked().connect([this] {
            this->editorModel.send("play.app\t");
        });
        buttons->append(*choose);
        buttons->append(*defaultApp);
        this->append(*buttons);
        auto* resolved = Gtk::make_managed<Gtk::Label>("Starts: " + play.appResolved);
        resolved->set_name("play.resolved");
        resolved->set_xalign(0);
        resolved->set_wrap(true);
        resolved->set_selectable(true);
        resolved->add_css_class("dim-label");
        resolved->add_css_class("caption");
        this->append(*resolved);
        if (!play.message.empty()) {
            auto* message = Gtk::make_managed<Gtk::Label>(play.message);
            message->set_name("play.message");
            message->set_xalign(0);
            message->set_wrap(true);
            message->add_css_class(play.state == "error" ? "error" : "dim-label");
            this->append(*message);
        }
        if (!play.logPath.empty()) {
            auto* log = Gtk::make_managed<Gtk::Label>("Game output: " + play.logPath);
            log->set_xalign(0);
            log->set_wrap(true);
            log->set_selectable(true);
            log->add_css_class("dim-label");
            log->add_css_class("caption");
            this->append(*log);
        }
    }

    void PlaySettingsView::chooseApp() {
        auto dialog = Gtk::FileDialog::create();
        dialog->set_title("Choose the game (GeneralsXZH)");
        const auto& current = this->editorModel.playRow.appResolved;
        if (!current.empty()) {
            const auto folder = std::filesystem::path(current).parent_path();
            std::error_code error;
            if (std::filesystem::is_directory(folder, error)) {
                dialog->set_initial_folder(Gio::File::create_for_path(folder.string()));
            }
        }
        dialog->open(this->window, [this, dialog](const Glib::RefPtr<Gio::AsyncResult>& result) {
            try {
                const auto file = dialog->open_finish(result);
                if (file) {
                    this->editorModel.send(CommandText("play.app").argument(file->get_path()).text());
                }
            } catch (const Glib::Error&) {
                // Cancelled.
            }
        });
    }
}
