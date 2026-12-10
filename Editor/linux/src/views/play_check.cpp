#include "views/play_check.h"

#include <glibmm/main.h>

#include <fstream>
#include <iostream>
#include <sstream>

namespace end_editor::client {

    PlayCheck::PlayCheck(EditorModel& editorModel,
                         MainWindow& mainWindow,
                         Glib::RefPtr<Gtk::Application> application,
                         std::string mapPath,
                         std::string output) :
        editorModel(editorModel), mainWindow(mainWindow), application(std::move(application)),
        mapPath(std::move(mapPath)), output(std::move(output)) {}

    void PlayCheck::start() {
        this->started = std::chrono::steady_clock::now();
        Glib::signal_timeout().connect(sigc::mem_fun(*this, &PlayCheck::tick), 250);
    }

    void PlayCheck::finish(const std::string& verdict) {
        const auto& play = this->editorModel.playRow;
        std::ostringstream report;
        report << verdict << "\napp: " << play.app << "\nstarts: " << play.appResolved << "\nstate: " << play.state
               << "\nmessage: " << play.message << "\nexit code: " << play.exitCode << "\ncommand: " << play.command
               << "\nmap: " << play.mapPath << "\nlog: " << play.logPath << "\n--- the game's output (start)\n";
        std::ifstream log(play.logPath);
        std::string line;
        for (int count = 0; count < 40 && std::getline(log, line); ++count) {
            report << line << '\n';
        }
        std::ofstream(this->output) << report.str();
        std::cout << report.str();
        // The game, if it still runs, is closed like Stop Game does.
        this->editorModel.send("play.stop");
        Glib::signal_timeout().connect_once(
            [this] {
                this->application->quit();
            },
            3500);
    }

    bool PlayCheck::tick() {
        const auto now = std::chrono::steady_clock::now();
        if (now - this->started > std::chrono::minutes(8)) {
            this->finish("FAIL: timed out");
            return false;
        }
        if (this->editorModel.statusRow.state != "ready") {
            return true;
        }
        if (!this->mapRequested) {
            this->mapRequested = true;
            this->mainWindow.setMode("Maps");
            this->editorModel.openMap(this->mapPath);
            return true;
        }
        if (this->editorModel.mapState != "ready") {
            return true;
        }
        if (!this->played) {
            this->played = true;
            this->playedAt = now;
            this->runsBefore = this->editorModel.playRow.runs;
            this->mainWindow.activate_action("win.play");
            return true;
        }
        const auto& play = this->editorModel.playRow;
        if (play.state == "error") {
            this->finish("FAIL: Play refused or the game could not be started");
            return false;
        }
        std::ifstream log(play.logPath);
        const bool wrote = log.good() && log.peek() != std::ifstream::traits_type::eof();
        const bool startedGame = play.runs > this->runsBefore && (play.state == "running" || play.state == "exited");
        // Some seconds for the game to write its first lines.
        if (startedGame && wrote && now - this->playedAt > std::chrono::seconds(20)) {
            this->exitCode = 0;
            this->finish("ok: the game was started and wrote output");
            return false;
        }
        if (startedGame && play.state == "exited" && now - this->playedAt > std::chrono::seconds(30)) {
            this->exitCode = wrote ? 0 : 1;
            this->finish(wrote ? "ok: the game was started, wrote output and quit"
                               : "FAIL: the game quit without output");
            return false;
        }
        return true;
    }
}
