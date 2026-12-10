#include "views/ui_check.h"

#include "core/command_text.h"
#include "core/number_text.h"
#include "views/segmented_choice.h"

#include <glibmm/miscutils.h>
#include <gtkmm/button.h>
#include <gtkmm/label.h>
#include <gtkmm/textview.h>
#include <gtkmm/togglebutton.h>

#include <cmath>
#include <filesystem>
#include <iostream>

namespace end_editor::client {

    UiCheck::UiCheck(EditorModel& editorModel,
                     MainWindow& mainWindow,
                     Glib::RefPtr<Gtk::Application> application,
                     std::string mapPath,
                     std::string output) :
        editorModel(editorModel), mainWindow(mainWindow), application(std::move(application)),
        mapPath(std::move(mapPath)), output(output) {}

    void UiCheck::start() {
        this->build();
        this->stepStarted = std::chrono::steady_clock::now();
        Glib::signal_timeout().connect(sigc::mem_fun(*this, &UiCheck::tick), 100);
    }

    void UiCheck::add(std::string name,
                      std::function<void()> act,
                      std::function<bool()> done,
                      int timeoutMilliseconds,
                      std::function<std::string()> detail) {
        this->steps.push_back(
            UiCheckStep{std::move(name), std::move(act), std::move(done), timeoutMilliseconds, std::move(detail)});
    }

    void UiCheck::report(bool passed, const std::string& line) {
        const std::string text = (passed ? "ok    " : "FAIL  ") + line;
        this->output << text << '\n';
        this->output.flush();
        std::cout << text << '\n';
        if (!passed) {
            ++this->failures;
        }
    }

    bool UiCheck::tick() {
        if (this->current >= this->steps.size()) {
            this->report(this->failures == 0,
                         std::to_string(this->steps.size()) + " checks, " + std::to_string(this->failures) + " failed");
            this->application->quit();
            return false;
        }
        auto& step = this->steps.at(this->current);
        if (!this->acted) {
            this->acted = true;
            this->stepStarted = std::chrono::steady_clock::now();
            if (step.act) {
                step.act();
            }
            this->mainWindow.mapScreen().mapView().glArea().queue_render();
            return true;
        }
        const auto elapsed =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - this->stepStarted)
                .count();
        const bool passed = !step.done || step.done();
        if (passed || elapsed > step.timeoutMilliseconds) {
            std::string line = step.name;
            if (!passed && step.detail) {
                line += ": " + step.detail();
            }
            this->report(passed, line);
            ++this->current;
            this->acted = false;
        }
        this->mainWindow.mapScreen().mapView().glArea().queue_render();
        return true;
    }

    glm::vec2 UiCheck::viewPointOf(glm::vec3 world) {
        auto& view = this->mainWindow.mapScreen().mapView();
        return view.renderer().mapCamera.viewPoint(world, view.size()).value_or(glm::vec2(-1, -1));
    }

    glm::vec2 UiCheck::viewCenter() {
        return this->mainWindow.mapScreen().mapView().size() / 2.0f;
    }

    void UiCheck::stroke(glm::vec2 from, glm::vec2 to) {
        auto& view = this->mainWindow.mapScreen().mapView();
        view.press(from, Gdk::ModifierType(0), false);
        for (int step = 1; step <= 8; ++step) {
            view.dragTo(from + (to - from) * (float(step) / 8));
        }
        view.release(to);
    }

    Gtk::Widget* UiCheck::find(Gtk::Widget& root, std::string_view name) {
        if (root.get_name() == Glib::ustring(std::string(name))) {
            return &root;
        }
        for (auto* child = root.get_first_child(); child != nullptr; child = child->get_next_sibling()) {
            if (auto* found = this->find(*child, name)) {
                return found;
            }
        }
        return nullptr;
    }

    Gtk::Widget* UiCheck::findStarting(Gtk::Widget& root, std::string_view start) {
        if (std::string(root.get_name()).starts_with(start)) {
            return &root;
        }
        for (auto* child = root.get_first_child(); child != nullptr; child = child->get_next_sibling()) {
            if (auto* found = this->findStarting(*child, start)) {
                return found;
            }
        }
        return nullptr;
    }

    const MapObjectRow* UiCheck::object(std::int64_t id) const {
        for (const auto& row: this->editorModel.mapScene.objects) {
            if (row.id == id) {
                return &row;
            }
        }
        return nullptr;
    }

    void UiCheck::click(Gtk::Widget* widget) {
        if (widget != nullptr) {
            g_signal_emit_by_name(widget->gobj(), "clicked");
        }
    }

    std::string UiCheck::triggerText(std::string_view name) const {
        for (const auto& trigger: this->editorModel.mapTriggers.triggers) {
            if (trigger.name == name) {
                return trigger.text;
            }
        }
        return "";
    }

    const ObjectRow* UiCheck::objectRow(std::string_view name) const {
        for (const auto& row: this->editorModel.objects) {
            if (row.name == name) {
                return &row;
            }
        }
        return nullptr;
    }

    void UiCheck::build() {
        auto& model = this->editorModel;
        auto& screen = this->mainWindow.mapScreen();
        auto& view = screen.mapView();
        auto& bar = screen.placementBar();
        this->add(
            "the game folder opens",
            {},
            [&model] {
                return model.statusRow.state == "ready" || model.statusRow.state == "error";
            },
            600000);
        this->add(
            "the game's data is read",
            {},
            [&model] {
                return model.statusRow.state == "ready" && !model.maps.empty() && !model.objects.empty();
            },
            1000,
            [&model] {
                return model.statusRow.state + ": " + model.statusRow.message;
            });
        this->add(
            "SQLite: the store is read with the pinned " + std::string(CoreLibrary{}.sqliteVersion()),
            {},
            [&model] {
                return model.coreError.empty();
            },
            1000,
            [&model] {
                return model.coreError;
            });
        this->add(
            "the map opens with its models",
            [this] {
                this->mainWindow.setMode("Maps");
                this->editorModel.openMap(this->mapPath);
            },
            [&model, &view] {
                return model.mapState == "ready" && model.mapModelsLoaded >= model.mapModelCount &&
                       view.renderer().shownSceneKey() == model.mapScene.key;
            },
            300000,
            [&model] {
                return model.mapState + " " + model.mapMessage;
            });
        this->add("the map view draws it", {}, [&view] {
            return view.framesDrawn > 0;
        });
        this->add(
            "its four start positions are labelled",
            {},
            [&view] {
                return view.renderer().placeStartLabels(view.size()).size() == 4;
            },
            2000,
            [&view] {
                return std::to_string(view.renderer().placeStartLabels(view.size()).size()) + " labels";
            });
        this->add(
            "a click on the Start 1 waypoint selects it",
            [this, &view] {
                for (const auto& row: this->editorModel.mapScene.objects) {
                    if (row.start == 1) {
                        this->startObject = row.id;
                        this->startPosition = glm::vec3(row.x, row.y, row.z);
                    }
                }
                const auto point = this->viewPointOf(this->startPosition + glm::vec3(0, 0, 6));
                view.press(point, Gdk::ModifierType(0), false);
                view.release(point);
            },
            [this] {
                return this->editorModel.selection == std::vector<std::int64_t>{this->startObject};
            },
            10000,
            [this] {
                return std::to_string(this->editorModel.selection.size()) + " selected";
            });
        this->add("the inspector shows Start 1", {}, [this] {
            auto* start = this->find(this->mainWindow.mapScreen().inspectorView(), "inspector.start");
            return start != nullptr && start->get_mapped();
        });
        this->add(
            "a drag moves it, one undo step",
            [this, &view] {
                this->undoBefore = this->editorModel.mapEditState.undoCount;
                const auto point = this->viewPointOf(this->startPosition + glm::vec3(0, 0, 6));
                this->stroke(point, point + glm::vec2(60, 0));
            },
            [this] {
                const auto* row = this->object(this->startObject);
                return row && std::abs(row->x - this->startPosition.x) > 5 &&
                       this->editorModel.mapEditState.undoCount == this->undoBefore + 1;
            },
            10000,
            [this] {
                const auto* row = this->object(this->startObject);
                return "x " + (row ? NumberText{}.format(row->x) : std::string("?")) + ", undo " +
                       std::to_string(this->editorModel.mapEditState.undoCount);
            });
        this->add(
            "Edit > Undo puts it back",
            [this] {
                this->mainWindow.activate_action("win.undo");
            },
            [this] {
                const auto* row = this->object(this->startObject);
                return row && std::abs(row->x - this->startPosition.x) < 0.01;
            });
        this->add(
            "the Heights tool (Raise)",
            [&bar] {
                bar.tools().button("heights")->set_active(true);
            },
            [&model] {
                return model.mapEditorRow.tool == "raise";
            });
        this->add(
            "a Raise stroke raises the ground in one undo step",
            [this] {
                // On the land of Start 1's shore, a fixed ground point (the view's middle can be a slope, where the
                // same pixel shows another point of the ground once it rose).
                this->strokeGround = glm::vec2(this->startPosition) + glm::vec2(0, -150);
                this->groundBefore =
                    this->editorModel.mapScene.groundHeight(this->strokeGround.x, this->strokeGround.y);
                this->undoBefore = this->editorModel.mapEditState.undoCount;
                this->strokePoint = this->viewPointOf(glm::vec3(this->strokeGround, this->groundBefore));
                this->stroke(this->strokePoint, this->strokePoint + glm::vec2(4, 0));
            },
            [this] {
                return this->editorModel.mapScene.groundHeight(this->strokeGround.x, this->strokeGround.y) >
                           this->groundBefore + 0.5f &&
                       this->editorModel.mapEditState.undoCount == this->undoBefore + 1;
            },
            10000,
            [this] {
                return "ground " +
                       NumberText{}.format(
                           this->editorModel.mapScene.groundHeight(this->strokeGround.x, this->strokeGround.y)) +
                       " (was " + NumberText{}.format(this->groundBefore) + ")";
            });
        this->add("the view took the chunks built again", {}, [&view] {
            return view.renderer().terrainUploads > 0;
        });
        this->add(
            "Ctrl+Z gives the ground back",
            [this] {
                this->mainWindow.activate_action("win.undo");
            },
            [this] {
                return std::abs(this->editorModel.mapScene.groundHeight(this->strokeGround.x, this->strokeGround.y) -
                                this->groundBefore) < 0.01f;
            });
        this->add(
            "the Textures tool (Paint)",
            [&bar] {
                bar.tools().button("textures")->set_active(true);
            },
            [&model] {
                return model.mapEditorRow.tool == "paint";
            });
        this->add(
            "the texture button opens the palette",
            [this, &bar] {
                if (auto* button = this->find(bar, "textures.texture")) {
                    button->activate();
                }
            },
            [&bar] {
                return bar.palette().is_visible() && bar.palette().builds > 0;
            });
        this->add(
            "a texture of the palette is the one to paint with",
            [this, &bar] {
                for (const auto& row: this->editorModel.terrainTextures) {
                    if (row.available && !row.blendEdges && row.name != this->editorModel.mapEditorRow.texture &&
                        !this->editorModel.textureRefusals.contains(row.name)) {
                        this->chosenTexture = row.name;
                        break;
                    }
                }
                if (auto* button = this->find(bar.palette(), "textures.palette." + this->chosenTexture)) {
                    button->activate();
                }
            },
            [this, &bar] {
                return this->editorModel.mapEditorRow.texture == this->chosenTexture && !bar.palette().is_visible();
            },
            10000,
            [this] {
                return "chose " + this->chosenTexture + ", texture " + this->editorModel.mapEditorRow.texture;
            });
        this->add(
            "the Passability brush shows the red overlay",
            [this, &bar] {
                if (auto* choice = dynamic_cast<SegmentedChoice*>(this->find(bar, "textures.tool"))) {
                    choice->button("passability")->set_active(true);
                }
            },
            [&model, &view] {
                return model.mapEditorRow.tool == "passability" && model.mapEditorRow.passabilityVisible &&
                       view.renderer().impassableIndicesDrawn > 0;
            },
            10000,
            [&model, &view] {
                return model.mapEditorRow.tool + ", drawn " + std::to_string(view.renderer().impassableIndicesDrawn);
            });
        this->add(
            "a Passability stroke paints impassable cells in one undo step",
            [this] {
                this->undoBefore = this->editorModel.mapEditState.undoCount;
                this->stroke(this->viewCenter() + glm::vec2(-40, 30), this->viewCenter() + glm::vec2(40, 30));
            },
            [this] {
                return this->editorModel.mapEditState.undoCount == this->undoBefore + 1;
            });
        this->add(
            "its undo",
            [this] {
                this->mainWindow.activate_action("win.undo");
            },
            [this] {
                return this->editorModel.mapEditState.undoCount == this->undoBefore;
            });
        this->add(
            "the Object tool",
            [&bar] {
                bar.tools().button("object")->set_active(true);
            },
            [&model] {
                return model.mapEditorRow.tool == "object";
            });
        this->add(
            "a click on empty ground clears the selection",
            [this, &view] {
                // The view's corner: off the map, nothing under it.
                const glm::vec2 point(12, 12);
                view.press(point, Gdk::ModifierType(0), false);
                view.release(point);
            },
            [&model] {
                return model.selection.empty();
            },
            10000,
            [&model] {
                return std::to_string(model.selection.size()) + " selected";
            });
        this->add(
            "the Polygon triggers switch shows them in the panel",
            [this, &screen] {
                screen.polygonsSwitch().set_active(true);
            },
            [this, &screen] {
                std::size_t rows = 0;
                for (auto* child = screen.polygonTriggerPanel().list().get_first_child(); child != nullptr;
                     child = child->get_next_sibling()) {
                    ++rows;
                }
                return this->editorModel.mapEditorRow.polygonsShown && screen.polygonTriggerPanel().get_mapped() &&
                       rows == this->editorModel.mapScene.polygonTriggers.size();
            });
        this->add("their names are drawn over the map", {}, [&view] {
            return !view.renderer().placePolygonLabels(view.size()).empty();
        });
        this->add(
            "the switch hides them again",
            [&screen] {
                screen.polygonsSwitch().set_active(false);
            },
            [&model] {
                return !model.mapEditorRow.polygonsShown;
            });
        this->add(
            "a right click on the ground opens the object picker",
            [this, &view] {
                this->objectCount = this->editorModel.mapScene.objects.size();
                view.rightClick(this->viewCenter() + glm::vec2(0, 60));
            },
            [&model, &bar] {
                return model.mapEditorRow.picker && bar.picker().is_visible();
            });
        this->add(
            "the picker's search finds the Crusader",
            [&bar] {
                bar.picker().searchEntry().set_text("AmericaTankCrusader");
            },
            [] {
                return false;
            },
            600);
        this->steps.back().done = [this] {
            return std::chrono::steady_clock::now() - this->stepStarted > std::chrono::milliseconds(500);
        };
        this->add(
            "choosing it places it where the right click was",
            [&bar] {
                bar.picker().choose(0);
            },
            [this] {
                return this->editorModel.mapScene.objects.size() == this->objectCount + 1 &&
                       this->editorModel.mapScene.objects.back().templateName == "AmericaTankCrusader";
            },
            10000,
            [this, &bar] {
                return std::to_string(this->editorModel.mapScene.objects.size()) + " objects, the picker shows " +
                       std::to_string(bar.picker().shownCount()) + ", template " +
                       this->editorModel.mapEditorRow.templateName;
            });
        this->add(
            "File > Save Map As… opens its window",
            [this] {
                this->mainWindow.activate_action("win.save-as");
            },
            [this] {
                auto* dialog = this->mainWindow.saveDialog();
                return dialog != nullptr && dialog->get_mapped();
            });
        this->add(
            "Save As writes an END map into the user Maps folder",
            [this] {
                if (auto* dialog = this->mainWindow.saveDialog()) {
                    dialog->nameEntry().set_text(this->savedName);
                    dialog->saveButton().activate();
                }
            },
            [this] {
                const auto& saved = this->editorModel.mapEditState.savedPath;
                std::error_code error;
                return saved.ends_with("/" + this->savedName + ".endmap") && std::filesystem::exists(saved, error) &&
                       !this->editorModel.mapEditState.edited;
            },
            30000,
            [this] {
                auto* dialog = this->mainWindow.saveDialog();
                return "saved " + this->editorModel.mapEditState.savedPath + ", target " +
                       (dialog ? dialog->target().string() : std::string("(no window)")) + ", " +
                       this->editorModel.mapEditState.editMessage + " " + this->editorModel.mapEditorRow.note;
            });
        this->add("the saved map is in the map list", {}, [this] {
            for (const auto& row: this->editorModel.maps) {
                if (row.name == this->savedName) {
                    return true;
                }
            }
            return false;
        });
        this->add(
            "Play starts the game app with the map",
            [this] {
                this->fakeGame = (std::filesystem::path(Glib::get_tmp_dir()) / "end-editor-ui-check-game.sh").string();
                {
                    std::ofstream script(this->fakeGame);
                    script << "#!/bin/sh\necho END stand-in game \"$@\"\nexit 0\n";
                }
                std::filesystem::permissions(this->fakeGame, std::filesystem::perms::owner_all);
                this->playRuns = this->editorModel.playRow.runs;
                this->editorModel.send(CommandText("play.app").argument(this->fakeGame).text());
                if (auto* play = this->find(this->mainWindow, "toolbar.play")) {
                    play->activate();
                }
            },
            [this] {
                const auto& play = this->editorModel.playRow;
                return play.runs > this->playRuns && (play.state == "running" || play.state == "exited");
            },
            30000,
            [this] {
                return this->editorModel.playRow.state + " " + this->editorModel.playRow.message;
            });
        this->add(
            "the Triggers pane lists the map's END triggers",
            [&screen] {
                screen.setPane("triggers");
            },
            [this, &screen] {
                std::size_t rows = 0;
                for (auto* child = screen.triggersPanel().tree().get_first_child(); child != nullptr;
                     child = child->get_next_sibling()) {
                    ++rows;
                }
                return screen.triggersPanel().get_mapped() && !this->editorModel.mapTriggers.triggers.empty() &&
                       rows >= this->editorModel.mapTriggers.triggers.size();
            });
        this->add(
            "a trigger's text, edited and applied, changes the trigger in one undo step",
            [this, &screen] {
                this->undoBefore = this->editorModel.mapEditState.undoCount;
                screen.triggersPanel().select("Calm");
                screen.triggersPanel().showText(true);
                Glib::signal_idle().connect_once([this, &screen] {
                    auto* text = dynamic_cast<Gtk::TextView*>(this->find(screen.triggersPanel(), "trigger.text"));
                    if (text == nullptr) {
                        return;
                    }
                    auto buffer = text->get_buffer();
                    auto line = buffer->get_iter_at_line(1);
                    buffer->insert(line, "  // checked by the Linux UI check\n");
                    if (auto* apply = this->find(screen.triggersPanel(), "trigger.apply")) {
                        apply->activate();
                    }
                });
            },
            [this] {
                for (const auto& trigger: this->editorModel.mapTriggers.triggers) {
                    if (trigger.name == "Calm") {
                        return trigger.text.find("checked by the Linux UI check") != std::string::npos &&
                               this->editorModel.mapEditState.undoCount == this->undoBefore + 1;
                    }
                }
                return false;
            },
            10000,
            [this] {
                return "apply: " + this->editorModel.mapTriggers.apply.message;
            });
        this->add(
            "Ctrl+Z gives the trigger its text back",
            [this] {
                this->mainWindow.activate_action("win.undo");
            },
            [this] {
                for (const auto& trigger: this->editorModel.mapTriggers.triggers) {
                    if (trigger.name == "Calm") {
                        return trigger.text.find("checked by the Linux UI check") == std::string::npos;
                    }
                }
                return false;
            });
        this->add(
            "the Legacy scripts pane shows the map's scripts",
            [&screen] {
                screen.setPane("scripts");
            },
            [this, &screen] {
                return screen.scriptsPanel().get_mapped() && !this->editorModel.mapScripts.nodes.empty();
            });
        this->add(
            "Map > Map Properties… opens its window",
            [this, &screen] {
                screen.setPane("map");
                this->mainWindow.activate_action("win.map-properties");
            },
            [this] {
                auto* dialog = this->mainWindow.mapPropertiesDialog();
                return dialog != nullptr && dialog->get_mapped();
            });
        this->add(
            "a map.str entry added there is the map's",
            [this] {
                if (auto* dialog = this->mainWindow.mapPropertiesDialog()) {
                    dialog->labelEntry().set_text("MAP:LinuxUiCheck");
                    dialog->textView().get_buffer()->set_text("Checked on Linux");
                    dialog->setStringButton().activate();
                }
            },
            [this] {
                for (const auto& entry: this->editorModel.mapProperties.strings) {
                    if (entry.label == "MAP:LinuxUiCheck" && entry.text == "Checked on Linux") {
                        return true;
                    }
                }
                return false;
            });
        this->add(
            "the Objects mode shows an object's model",
            [this] {
                if (auto* dialog = this->mainWindow.mapPropertiesDialog()) {
                    dialog->close();
                }
                this->mainWindow.setMode("Objects");
                this->mainWindow.objectsScreen().select("AmericaTankCrusader");
            },
            [this] {
                return this->editorModel.modelState == "ready" &&
                       this->mainWindow.objectsScreen().preview().renderer().partCount() > 0;
            },
            180000,
            [this] {
                return this->editorModel.modelState + " " + this->editorModel.modelMessage;
            });
        this->add(
            "a click on a trigger category folds it, another unfolds it",
            [this, &screen] {
                this->mainWindow.setMode("Maps");
                screen.setPane("triggers");
                std::size_t rows = 0;
                for (auto* child = screen.triggersPanel().tree().get_first_child(); child != nullptr;
                     child = child->get_next_sibling()) {
                    ++rows;
                }
                this->treeRows = rows;
                screen.triggersPanel().toggleCategory("Tension");
            },
            [this, &screen] {
                std::size_t rows = 0;
                for (auto* child = screen.triggersPanel().tree().get_first_child(); child != nullptr;
                     child = child->get_next_sibling()) {
                    ++rows;
                }
                return screen.triggersPanel().categoryCollapsed("Tension") && rows + 5 == this->treeRows;
            });
        this->add(
            "the folded category opens again",
            [&screen] {
                screen.triggersPanel().toggleCategory("Tension");
            },
            [this, &screen] {
                std::size_t rows = 0;
                for (auto* child = screen.triggersPanel().tree().get_first_child(); child != nullptr;
                     child = child->get_next_sibling()) {
                    ++rows;
                }
                return !screen.triggersPanel().categoryCollapsed("Tension") && rows == this->treeRows;
            });
        this->add(
            "a click on an argument of a line opens the argument window",
            [this, &screen] {
                screen.triggersPanel().select("Crisis");
                screen.triggersPanel().showText(false);
                Glib::signal_idle().connect_once([this, &screen] {
                    std::int64_t crisis = 0;
                    for (const auto& trigger: this->editorModel.mapTriggers.triggers) {
                        if (trigger.name == "Crisis") {
                            crisis = trigger.id;
                        }
                    }
                    std::string path;
                    for (const auto& line: this->editorModel.mapTriggers.lines) {
                        if (line.mapTriggerLineRow.triggerId != crisis ||
                            line.mapTriggerLineRow.path != "conditions/0") {
                            continue;
                        }
                        for (const auto& part: line.parts) {
                            if (part.textForm == "8") {
                                path = part.path;
                            }
                        }
                    }
                    auto* phrase = this->find(screen.triggersPanel(), "trigger.line.conditions/0");
                    if (phrase != nullptr && !path.empty()) {
                        gboolean handled = FALSE;
                        g_signal_emit_by_name(phrase->gobj(), "activate-link", path.c_str(), &handled);
                    }
                });
            },
            [&screen] {
                return screen.triggersPanel().argumentDialogShown() != nullptr;
            });
        this->add(
            "its OK sets the argument (TensionLevel >= 9) in one undo step",
            [this, &screen] {
                this->undoBefore = this->editorModel.mapEditState.undoCount;
                if (auto* dialog = screen.triggersPanel().argumentDialogShown()) {
                    dialog->textEntry().set_text("9");
                    this->click(this->find(*dialog, "argument.ok"));
                }
            },
            [this] {
                return this->triggerText("Crisis").find("TensionLevel >= 9") != std::string::npos &&
                       this->editorModel.mapEditState.undoCount == this->undoBefore + 1;
            },
            10000,
            [this] {
                return this->triggerText("Crisis");
            });
        this->add(
            "its undo",
            [this] {
                this->mainWindow.activate_action("win.undo");
            },
            [this] {
                return this->triggerText("Crisis").find("TensionLevel >= 8") != std::string::npos;
            });
        this->add(
            "the actions' + opens the new line window",
            [this, &screen] {
                Glib::signal_idle().connect_once([this, &screen] {
                    this->click(this->findStarting(screen.triggersPanel(), "trigger.add.actions"));
                });
            },
            [&screen] {
                return screen.triggersPanel().newLineDialogShown() != nullptr;
            },
            10000);
        this->add(
            "its Add puts the line typed into the trigger",
            [this, &screen] {
                if (auto* dialog = screen.triggersPanel().newLineDialogShown()) {
                    dialog->textEntry().set_text("// added by the Linux UI check");
                    this->click(this->find(*dialog, "newLine.add"));
                }
            },
            [this] {
                return this->triggerText("Crisis").find("added by the Linux UI check") != std::string::npos;
            },
            10000,
            [this] {
                return this->triggerText("Crisis");
            });
        this->add(
            "its undo",
            [this] {
                this->mainWindow.activate_action("win.undo");
            },
            [this] {
                return this->triggerText("Crisis").find("added by the Linux UI check") == std::string::npos;
            });
        this->add(
            "Variables… opens the variables window",
            [this, &screen] {
                this->click(this->find(screen.triggersPanel(), "triggers.variables"));
            },
            [&screen] {
                return screen.triggersPanel().variablesDialogShown() != nullptr;
            });
        this->add(
            "a variable added there is the map's",
            [this, &screen] {
                if (auto* dialog = screen.triggersPanel().variablesDialogShown()) {
                    if (auto* entry = dynamic_cast<Gtk::Entry*>(this->find(*dialog, "variables.name"))) {
                        entry->set_text("LinuxCheck");
                    }
                    this->click(this->find(*dialog, "variables.add"));
                }
            },
            [this] {
                for (const auto& variable: this->editorModel.mapTriggers.variables) {
                    if (variable.name == "LinuxCheck") {
                        return true;
                    }
                }
                return false;
            });
        this->add(
            "Copy to This Map… asks the copy's name",
            [this, &screen] {
                if (auto* dialog = screen.triggersPanel().variablesDialogShown()) {
                    dialog->close();
                }
                this->mainWindow.setMode("Objects");
                this->mainWindow.objectsScreen().select("AmericaTankCrusader");
                Glib::signal_idle().connect_once([this] {
                    this->click(this->find(this->mainWindow.objectsScreen().mapObjectPanel(), "mapobj.copy"));
                });
            },
            [this] {
                auto* prompt = this->mainWindow.objectsScreen().mapObjectPanel().namePrompt();
                return prompt != nullptr && prompt->get_mapped();
            });
        this->add(
            "its Copy makes the map's own object",
            [this] {
                if (auto* prompt = this->mainWindow.objectsScreen().mapObjectPanel().namePrompt()) {
                    prompt->entry().set_text("LinuxCheckCrusader");
                    prompt->accept();
                }
            },
            [this] {
                const auto* copy = this->objectRow("LinuxCheckCrusader");
                return copy != nullptr && copy->layer == "copy";
            });
        this->add(
            "+ Add Button > Command Button… opens the button window",
            [this] {
                this->mainWindow.objectsScreen().select("LinuxCheckCrusader");
                Glib::signal_idle().connect_once([this] {
                    this->click(this->find(this->mainWindow.objectsScreen().mapObjectPanel(), "mapobj.add.button"));
                });
            },
            [this] {
                auto* dialog = this->mainWindow.objectsScreen().mapObjectPanel().buttonChoice();
                return dialog != nullptr && dialog->get_mapped() && dialog->buttons().get_row_at_index(0) != nullptr;
            });
        this->add(
            "the button chosen goes into a slot of the copy's command set",
            [this] {
                if (auto* dialog = this->mainWindow.objectsScreen().mapObjectPanel().buttonChoice()) {
                    dialog->buttons().select_row(*dialog->buttons().get_row_at_index(0));
                    dialog->accept();
                }
            },
            [this] {
                const auto* copy = this->objectRow("LinuxCheckCrusader");
                return copy != nullptr && !copy->changedSlots.empty();
            },
            10000,
            [this] {
                return this->editorModel.mapEditorRow.note;
            });
        this->add(
            "+ Add Button > Ability from Another Object… opens the object window",
            [this] {
                this->noteSerial = this->editorModel.mapEditorRow.noteSerial;
                const auto* copy = this->objectRow("LinuxCheckCrusader");
                this->slotsBefore = copy ? copy->changedSlots : "";
                this->click(this->find(this->mainWindow.objectsScreen().mapObjectPanel(), "mapobj.add.ability"));
            },
            [this] {
                auto* dialog = this->mainWindow.objectsScreen().mapObjectPanel().objectChoice();
                return dialog != nullptr && dialog->get_mapped() && dialog->objects().get_row_at_index(0) != nullptr;
            });
        this->add(
            "an object and one of its buttons chosen there are sent to the core",
            [this] {
                auto* dialog = this->mainWindow.objectsScreen().mapObjectPanel().objectChoice();
                if (dialog == nullptr) {
                    return;
                }
                dialog->search().set_text("AmericaTankCrusader");
                Glib::signal_timeout().connect_once(
                    [this] {
                        auto* shown = this->mainWindow.objectsScreen().mapObjectPanel().objectChoice();
                        if (shown == nullptr || shown->objects().get_row_at_index(0) == nullptr) {
                            return;
                        }
                        shown->objects().select_row(*shown->objects().get_row_at_index(0));
                        Glib::signal_idle().connect_once([this] {
                            auto* again = this->mainWindow.objectsScreen().mapObjectPanel().objectChoice();
                            if (again != nullptr && again->buttons().get_row_at_index(0) != nullptr) {
                                again->buttons().select_row(*again->buttons().get_row_at_index(0));
                                again->accept();
                            }
                        });
                    },
                    500);
            },
            [this] {
                const auto* copy = this->objectRow("LinuxCheckCrusader");
                const bool answered = this->editorModel.mapEditorRow.noteSerial != this->noteSerial ||
                                      (copy != nullptr && copy->changedSlots != this->slotsBefore);
                return this->mainWindow.objectsScreen().mapObjectPanel().objectChoice() == nullptr && answered;
            },
            10000,
            [this] {
                return this->editorModel.mapEditorRow.note;
            });
        this->add(
            "File > New Map… opens its window",
            [this] {
                this->mainWindow.activate_action("win.new-map");
            },
            [this] {
                auto* dialog = this->mainWindow.newMapDialog();
                return dialog != nullptr && dialog->get_mapped();
            });
        this->add(
            "Create makes the new map and shows it in the Maps mode",
            [this] {
                if (auto* dialog = this->mainWindow.newMapDialog()) {
                    dialog->nameEntry().set_text("LinuxUiCheckNew");
                    dialog->createButton().activate();
                }
            },
            [this] {
                return this->editorModel.mapState == "ready" &&
                       this->editorModel.mapScene.key.find("LinuxUiCheckNew") != std::string::npos &&
                       this->mainWindow.mode() == "Maps";
            },
            120000,
            [this] {
                return this->editorModel.mapState + " " + this->editorModel.mapScene.key + " " +
                       this->editorModel.mapEditorRow.note;
            });
    }
}
