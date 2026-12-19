#include "views/main_window.h"

#include <giomm/file.h>
#include <giomm/liststore.h>
#include <glibmm/main.h>
#include <giomm/menu.h>
#include <giomm/simpleactiongroup.h>
#include <gtkmm/alertdialog.h>
#include <gtkmm/filedialog.h>
#include <gtkmm/filefilter.h>

#include <filesystem>

namespace end_editor::client {

    namespace {
        // No Zero Hour folder open (a first start without one found): where to choose it.
        constexpr const char* noGameFolderText = "Where is Zero Hour? Choose its folder (menu > Zero Hour Folder…)";
    }

    MainWindow::MainWindow(EditorModel& editorModel) :
        editorModel(editorModel), modeChoice({{"Objects", "Objects"}, {"Maps", "Maps"}},
                                             editorModel.settings.mode,
                                             [this](std::string_view chosen) {
                                                 this->setMode(chosen);
                                             }),
        playSettingsView(editorModel, *this), objects(editorModel, *this), maps(editorModel, [this] {
            this->saveMapAs();
        }) {
        this->set_title("END Editor");
        this->set_name("window");
        this->set_default_size(editorModel.settings.windowWidth, editorModel.settings.windowHeight);
        this->set_size_request(1000, 600);

        auto file = Gio::Menu::create();
        auto fileFirst = Gio::Menu::create();
        fileFirst->append("New Map…", "win.new-map");
        file->append_section(fileFirst);
        auto folders = Gio::Menu::create();
        folders->append("Zero Hour Folder…", "win.zero-hour-folder");
        folders->append("Base Generals Folder…", "win.base-folder");
        folders->append("Open Map File…", "win.open-map");
        file->append_section(folders);
        auto saving = Gio::Menu::create();
        saving->append("Save Map", "win.save");
        saving->append("Save Map As…", "win.save-as");
        file->append_section(saving);
        auto quit = Gio::Menu::create();
        quit->append("Quit", "win.quit");
        file->append_section(quit);
        auto edit = Gio::Menu::create();
        auto history = Gio::Menu::create();
        history->append("Undo", "win.undo");
        history->append("Redo", "win.redo");
        edit->append_section(history);
        auto clipboard = Gio::Menu::create();
        clipboard->append("Copy", "win.copy");
        clipboard->append("Paste", "win.paste");
        clipboard->append("Duplicate", "win.duplicate");
        clipboard->append("Select All", "win.select-all");
        clipboard->append("Delete", "win.delete");
        edit->append_section(clipboard);
        auto mapMenu = Gio::Menu::create();
        mapMenu->append("Map Properties…", "win.map-properties");
        mapMenu->append("Play Map", "win.play");
        mapMenu->append("Stop Game", "win.stop");
        auto top = Gio::Menu::create();
        top->append_submenu("File", file);
        top->append_submenu("Edit", edit);
        top->append_submenu("Map", mapMenu);
        this->menu.set_icon_name("open-menu-symbolic");
        this->menu.set_menu_model(top);
        this->menu.set_tooltip_text("Menu");
        this->menu.set_name("menu");
        this->header.pack_start(this->menu);
        this->modeChoice.set_name("toolbar.mode");
        this->header.pack_start(this->modeChoice);
        this->status.set_text(noGameFolderText);
        this->status.set_name("toolbar.status");
        this->status.add_css_class("dim-label");
        this->status.set_ellipsize(Pango::EllipsizeMode::END);
        this->status.set_max_width_chars(70);
        this->header.set_title_widget(this->status);
        this->playSettings.set_label("⚙ Play Settings");
        this->playSettings.set_name("toolbar.playSettings");
        this->playSettings.set_tooltip_text("Faction, color, AI opponents and the game app for Play");
        this->playSettingsPopover.set_child(this->playSettingsView);
        this->playSettings.set_popover(this->playSettingsPopover);
        this->header.pack_end(this->playSettings);
        this->play.set_name("toolbar.play");
        this->play.set_tooltip_text("Play the map in the game, with its unsaved edits (Ctrl+R)");
        this->play.add_css_class("suggested-action");
        this->play.signal_clicked().connect([this] {
            this->editorModel.playMap();
        });
        this->header.pack_end(this->play);
        this->set_titlebar(this->header);

        this->content.add(this->objects, "Objects");
        this->content.add(this->maps, "Maps");
        this->content.set_transition_type(Gtk::StackTransitionType::NONE);
        // Sized by the mode shown, not by the widest of both: the window can be as small as the other clients'.
        this->content.set_hhomogeneous(false);
        this->content.set_vhomogeneous(false);
        this->set_child(this->content);
        this->addActions();
        this->setMode(editorModel.settings.mode == "Objects" ? "Objects" : "Maps");
        editorModel.changed.connect(sigc::mem_fun(*this, &MainWindow::refresh));
        this->signal_close_request().connect(
            [this] {
                this->editorModel.settings.windowWidth = this->get_width();
                this->editorModel.settings.windowHeight = this->get_height();
                this->editorModel.settings.mode = this->currentMode;
                this->editorModel.settings.save();
                return false;
            },
            false);
        this->refresh(ChangeSet{Change::status,
                                Change::objects,
                                Change::maps,
                                Change::map,
                                Change::editor,
                                Change::play,
                                Change::mapEdit});
    }

    MainWindow::~MainWindow() = default;

    std::vector<std::pair<std::string, std::vector<Glib::ustring>>> MainWindow::accelerators() {
        return {{"win.new-map", {"<Control>n"}},
                {"win.save", {"<Control>s"}},
                {"win.save-as", {"<Control><Shift>s"}},
                {"win.quit", {"<Control>q"}},
                {"win.undo", {"<Control>z"}},
                {"win.redo", {"<Control>y", "<Control><Shift>z"}},
                {"win.copy", {"<Control>c"}},
                {"win.paste", {"<Control>v"}},
                {"win.duplicate", {"<Control>d"}},
                {"win.select-all", {"<Control>a"}},
                {"win.play", {"<Control>r"}}};
    }

    void MainWindow::addActions() {
        this->add_action("new-map", sigc::mem_fun(*this, &MainWindow::showNewMap));
        this->add_action("zero-hour-folder", sigc::mem_fun(*this, &MainWindow::chooseGameFolder));
        this->add_action("base-folder", sigc::mem_fun(*this, &MainWindow::chooseBaseGameFolder));
        this->add_action("open-map", sigc::mem_fun(*this, &MainWindow::chooseMapFile));
        this->add_action("save", sigc::mem_fun(*this, &MainWindow::saveMap));
        this->add_action("save-as", sigc::mem_fun(*this, &MainWindow::saveMapAs));
        this->add_action("quit", [this] {
            this->close();
        });
        this->add_action("undo", [this] {
            this->editorModel.undo();
        });
        this->add_action("redo", [this] {
            this->editorModel.redo();
        });
        this->add_action("copy", [this] {
            this->editorModel.copy();
        });
        this->add_action("paste", [this] {
            this->editorModel.paste();
        });
        this->add_action("duplicate", [this] {
            this->editorModel.duplicate();
        });
        this->add_action("select-all", [this] {
            this->editorModel.selectAll();
        });
        this->add_action("delete", [this] {
            this->editorModel.send("edit.delete");
        });
        this->add_action("map-properties", sigc::mem_fun(*this, &MainWindow::showMapProperties));
        this->add_action("play", [this] {
            this->editorModel.playMap();
        });
        this->add_action("stop", [this] {
            this->editorModel.stopGame();
        });
    }

    void MainWindow::setMode(std::string_view mode) {
        this->currentMode = mode;
        this->modeChoice.select(mode);
        this->content.set_visible_child(std::string(mode));
    }

    const std::string& MainWindow::mode() const {
        return this->currentMode;
    }

    MapScreen& MainWindow::mapScreen() {
        return this->maps;
    }

    ObjectsScreen& MainWindow::objectsScreen() {
        return this->objects;
    }

    SaveMapDialog* MainWindow::saveDialog() {
        return this->saveSheet ? &*this->saveSheet : nullptr;
    }

    NewMapDialog* MainWindow::newMapDialog() {
        return this->newMapSheet ? &*this->newMapSheet : nullptr;
    }

    MapPropertiesDialog* MainWindow::mapPropertiesDialog() {
        return this->propertiesSheet ? &*this->propertiesSheet : nullptr;
    }

    void MainWindow::showNewMap() {
        if (this->editorModel.statusRow.state != "ready" || this->newMapSheet) {
            return;
        }
        this->newMapSheet.emplace(this->editorModel, *this, [this] {
            this->setMode("Maps");
        });
        this->newMapSheet->signal_close_request().connect(
            [this] {
                Glib::signal_idle().connect_once([this] {
                    this->newMapSheet.reset();
                });
                return false;
            },
            false);
        this->newMapSheet->present();
    }

    void MainWindow::showMapProperties() {
        if (!this->editorModel.canEditMap()) {
            return;
        }
        if (this->propertiesSheet) {
            this->propertiesSheet->present();
            return;
        }
        this->propertiesSheet.emplace(this->editorModel, *this);
        this->propertiesSheet->signal_close_request().connect(
            [this] {
                Glib::signal_idle().connect_once([this] {
                    this->propertiesSheet.reset();
                });
                return false;
            },
            false);
        this->propertiesSheet->present();
    }

    void MainWindow::refresh(const ChangeSet& changeSet) {
        if (!this->editorModel.coreError.empty()) {
            auto alert = Gtk::AlertDialog::create("Editor core");
            alert->set_detail(this->editorModel.coreError);
            this->editorModel.coreError.clear();
            alert->show(*this);
        }
        if (changeSet.has(Change::status)) {
            const auto& statusRow = this->editorModel.statusRow;
            if (statusRow.state == "loading") {
                this->status.set_text("Reading game data…");
            } else if (statusRow.state == "ready" || statusRow.state == "error") {
                this->status.set_text(statusRow.message);
            } else {
                this->status.set_text(noGameFolderText);
            }
            if (statusRow.state == "error") {
                this->status.add_css_class("error");
            } else {
                this->status.remove_css_class("error");
            }
            this->status.set_tooltip_text(statusRow.gameDir);
        }
        this->play.set_sensitive(this->editorModel.canEditMap());
        this->objects.refresh(changeSet);
        this->maps.refresh(changeSet);
        if (changeSet.any({Change::play, Change::objects}) && !this->playSettingsPopover.is_visible()) {
            this->playSettingsView.refresh();
        }
    }

    void MainWindow::chooseGameFolder() {
        this->chooseGameFolderWithTitle("Choose the Zero Hour folder (the one with the .big files)");
    }

    void MainWindow::askForGameFolder() {
        this->status.set_text(noGameFolderText);
        this->chooseGameFolderWithTitle("Where is Zero Hour? Choose its folder (the one with INIZH.big)");
    }

    void MainWindow::chooseGameFolderWithTitle(const Glib::ustring& title) {
        auto dialog = Gtk::FileDialog::create();
        dialog->set_title(title);
        dialog->select_folder(*this, [this, dialog](const Glib::RefPtr<Gio::AsyncResult>& result) {
            try {
                if (const auto folder = dialog->select_folder_finish(result)) {
                    this->editorModel.openGame(folder->get_path());
                }
            } catch (const Glib::Error&) {
                // Cancelled.
            }
        });
    }

    void MainWindow::chooseBaseGameFolder() {
        auto dialog = Gtk::FileDialog::create();
        dialog->set_title("Choose the base Generals folder (most models are in its .big files)");
        dialog->select_folder(*this, [this, dialog](const Glib::RefPtr<Gio::AsyncResult>& result) {
            try {
                if (const auto folder = dialog->select_folder_finish(result)) {
                    this->editorModel.settings.baseGameDirectory = folder->get_path();
                    this->editorModel.settings.save();
                    if (!this->editorModel.statusRow.gameDir.empty()) {
                        this->editorModel.openGame(this->editorModel.statusRow.gameDir);
                    }
                }
            } catch (const Glib::Error&) {
                // Cancelled.
            }
        });
    }

    void MainWindow::chooseMapFile() {
        if (this->editorModel.statusRow.state != "ready") {
            return;
        }
        auto dialog = Gtk::FileDialog::create();
        dialog->set_title("Choose a .map or .endmap file");
        auto filter = Gtk::FileFilter::create();
        filter->set_name("Maps (*.map, *.endmap)");
        filter->add_pattern("*.map");
        filter->add_pattern("*.endmap");
        auto filters = Gio::ListStore<Gtk::FileFilter>::create();
        filters->append(filter);
        dialog->set_filters(filters);
        dialog->open(*this, [this, dialog](const Glib::RefPtr<Gio::AsyncResult>& result) {
            try {
                if (const auto file = dialog->open_finish(result)) {
                    this->setMode("Maps");
                    this->editorModel.openMap(file->get_path());
                }
            } catch (const Glib::Error&) {
                // Cancelled.
            }
        });
    }

    void MainWindow::saveMap() {
        if (!this->editorModel.canEditMap()) {
            return;
        }
        const auto& savedPath = this->editorModel.mapEditState.savedPath;
        std::error_code error;
        if (!savedPath.empty() && std::filesystem::exists(savedPath, error)) {
            this->editorModel.saveMap(savedPath);
        } else {
            this->saveMapAs();
        }
    }

    void MainWindow::saveMapAs() {
        if (!this->editorModel.canEditMap() || this->saveSheet) {
            return;
        }
        this->saveSheet.emplace(this->editorModel, *this, [this] {
            Glib::signal_idle().connect_once([this] {
                this->saveToOtherLocation();
            });
        });
        this->saveSheet->signal_close_request().connect(
            [this] {
                Glib::signal_idle().connect_once([this] {
                    this->saveSheet.reset();
                });
                return false;
            },
            false);
        this->saveSheet->present();
    }

    void MainWindow::saveToOtherLocation() {
        const auto mapsFolder = this->editorModel.userMapsFolder();
        std::error_code error;
        std::filesystem::create_directories(mapsFolder, error);
        auto dialog = Gtk::FileDialog::create();
        dialog->set_title("Maps saved in the game's Maps folder show in the game's map lists");
        dialog->set_initial_folder(Gio::File::create_for_path(mapsFolder.string()));
        const auto& name = this->editorModel.mapEditState.saveName.empty() ? this->editorModel.mapScene.name
                                                                           : this->editorModel.mapEditState.saveName;
        dialog->set_initial_name((name.empty() ? std::string("New Map") : name) + ".endmap");
        dialog->save(*this, [this, dialog, mapsFolder](const Glib::RefPtr<Gio::AsyncResult>& result) {
            try {
                const auto file = dialog->save_finish(result);
                if (!file) {
                    return;
                }
                // Only END maps: the core writes no EA .map. Into the user Maps folder as Maps/<name>/<name>.endmap.
                auto path = std::filesystem::path(file->get_path()).replace_extension(".endmap");
                const auto mapName = path.stem().string();
                std::error_code error;
                if (std::filesystem::equivalent(path.parent_path(), mapsFolder, error)) {
                    path = mapsFolder / mapName / (mapName + ".endmap");
                }
                this->editorModel.saveMap(path.string());
            } catch (const Glib::Error&) {
                // Cancelled.
            }
        });
    }
}
