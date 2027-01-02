#include "views/screenshot_run.h"

#include "views/window_screenshot.h"

#include <iostream>

namespace end_editor::client {

    namespace {
        // Five seconds of ticks.
        constexpr int maxFailedShots = 20;
    }

    ScreenshotRun::ScreenshotRun(EditorModel& editorModel,
                                 MainWindow& mainWindow,
                                 Glib::RefPtr<Gtk::Application> application,
                                 std::string mapPath,
                                 std::string output) :
        editorModel(editorModel), mainWindow(mainWindow), application(std::move(application)),
        mapPath(std::move(mapPath)), output(std::move(output)) {}

    void ScreenshotRun::start() {
        this->started = std::chrono::steady_clock::now();
        Glib::signal_timeout().connect(sigc::mem_fun(*this, &ScreenshotRun::tick), 250);
    }

    bool ScreenshotRun::tick() {
        const auto elapsed = std::chrono::steady_clock::now() - this->started;
        if (elapsed > std::chrono::minutes(5)) {
            std::cerr << "screenshot: timed out (game " << this->editorModel.statusRow.state << ", map "
                      << this->editorModel.mapState << ", models " << this->editorModel.mapModelsLoaded << "/"
                      << this->editorModel.mapModelCount << ")\n";
            this->application->quit();
            return false;
        }
        if (this->editorModel.statusRow.state == "error") {
            std::cerr << "screenshot: game.open: " << this->editorModel.statusRow.message << '\n';
            this->application->quit();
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
        if (this->editorModel.mapState == "error") {
            std::cerr << "screenshot: map.open: " << this->editorModel.mapMessage << '\n';
            this->application->quit();
            return false;
        }
        auto& view = this->mainWindow.mapScreen().mapView();
        const bool modelsLoaded = this->editorModel.mapModelsLoaded >= this->editorModel.mapModelCount;
        if (this->editorModel.mapState != "ready" || !modelsLoaded ||
            view.renderer().shownSceneKey() != this->editorModel.mapScene.key) {
            view.glArea().queue_render();
            return true;
        }
        if (!this->object.empty()) {
            auto& objects = this->mainWindow.objectsScreen();
            auto& preview = objects.preview();
            if (!this->objectSelected) {
                this->objectSelected = true;
                this->mainWindow.setMode("Objects");
                if (!objects.select(this->object)) {
                    std::cerr << "screenshot: no object " << this->object << '\n';
                    this->application->quit();
                    return false;
                }
                return true;
            }
            if (this->editorModel.modelState == "loading" || preview.renderer().partCount() == 0) {
                if (this->editorModel.modelState == "error") {
                    std::cerr << "screenshot: model: " << this->editorModel.modelMessage << '\n';
                    this->application->quit();
                    return false;
                }
                preview.glArea().queue_render();
                return true;
            }
            if (this->framesAtReady < 0) {
                this->framesAtReady = preview.framesDrawn;
                preview.glArea().queue_render();
                return true;
            }
            if (preview.framesDrawn < this->framesAtReady + 3) {
                preview.glArea().queue_render();
                return true;
            }
        } else if (this->framesAtReady < 0) {
            // A few frames after everything is in: the last models are drawn.
            if (this->look) {
                auto& camera = view.renderer().mapCamera;
                const auto& [x, y, distance, yaw, pitch] = *this->look;
                camera.target = glm::vec3(x, y, this->editorModel.mapScene.groundHeight(x, y));
                camera.distance = distance;
                camera.yaw = glm::radians(yaw);
                camera.pitch = glm::radians(pitch);
            }
            this->framesAtReady = view.framesDrawn;
            view.glArea().queue_render();
            return true;
        }
        if (this->object.empty() && view.framesDrawn < this->framesAtReady + 2) {
            view.glArea().queue_render();
            return true;
        }
        if (this->settleTicks == 0 && (this->pane != "map" || !this->dialog.empty())) {
            auto& mapScreen = this->mainWindow.mapScreen();
            // "triggers-text": the Triggers pane with the trigger's text view.
            const bool text = this->pane == "triggers-text";
            mapScreen.setPane(text ? "triggers" : this->pane);
            if (!this->trigger.empty()) {
                mapScreen.triggersPanel().select(this->trigger);
            }
            if (text) {
                mapScreen.triggersPanel().showText(true);
            }
            if (!this->script.empty() && !mapScreen.scriptsPanel().selectScript(this->script)) {
                std::cerr << "screenshot: no script named " << this->script << '\n';
            }
            if (this->dialog == "new-map") {
                this->mainWindow.showNewMap();
            } else if (this->dialog == "map-properties") {
                this->mainWindow.showMapProperties();
            }
            this->settleTicks = 1;
            return true;
        }
        if (this->settleTicks > 0 && this->settleTicks < 6) {
            ++this->settleTicks;
            return true;
        }
        Gtk::Widget* shown = &this->mainWindow;
        if (this->dialog == "new-map" && this->mainWindow.newMapDialog()) {
            shown = this->mainWindow.newMapDialog();
        } else if (this->dialog == "map-properties" && this->mainWindow.mapPropertiesDialog()) {
            shown = this->mainWindow.mapPropertiesDialog();
        }
        const std::string_view error = WindowScreenshot{}.save(*shown, this->output);
        if (error.empty()) {
            std::cout << "screenshot: " << this->output << " (" << this->editorModel.mapScene.objects.size()
                      << " objects, " << this->editorModel.mapModelCount << " models)\n";
            this->exitCode = 0;
        } else if (++this->failedShots < maxFailedShots) {
            // Once in ~90 CI runs the window drew nothing at that moment (card 1205): drawn again, tried next tick.
            std::cerr << "screenshot: " << error << ", trying again\n";
            shown->queue_draw();
            return true;
        } else {
            std::cerr << "screenshot: could not draw the window: " << error << '\n';
        }
        this->application->quit();
        return false;
    }
}
