#pragma once

#include "core/core_library.h"
#include "core/core_queue.h"
#include "core/store_changes.h"
#include "core/store_reader.h"
#include "model/change_set.h"
#include "model/game_folders.h"
#include "model/map_edit_state.h"
#include "model/map_model.h"
#include "model/map_properties_data.h"
#include "model/map_scripts.h"
#include "model/script_detail.h"
#include "model/map_scene.h"
#include "model/map_triggers.h"
#include "model/preview_model.h"
#include "model/settings.h"
#include "storage.h"

#include <glibmm/dispatcher.h>
#include <sigc++/signal.h>

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor::client {

    // The client's view of the store, read each tick (100 ms) and after each command. The core decides everything;
    // this only sends commands and keeps what the store says. Lives on the UI thread; `changed` tells the views.
    class EditorModel {
      public:
        using Answer = std::function<void(std::string_view)>;

        StatusRow statusRow;
        std::vector<ObjectRow> objects;
        // Every command set's 18 slots ("" empty), the buttons by name, Armor.ini's armors, and the open map's layer:
        // its row, its objects' weapons and its notes.
        std::map<std::string, std::array<std::string, 18>> commandSets;
        std::map<std::string, CommandButtonRow> commandButtons;
        std::vector<std::string> armors;
        LayerRow layerRow;
        std::vector<LayerWeaponRow> layerWeapons;
        std::vector<LayerNoteRow> layerNotes;
        // The Objects mode's preview: the model, its animations, its state ("idle", "loading", "ready", "error") and
        // message.
        PreviewModel previewModel;
        std::vector<std::string> animations;
        std::string modelState = "idle";
        std::string modelMessage;
        std::vector<std::string> warnings;
        // What went wrong talking to the core, shown once by the window.
        std::string coreError;

        std::vector<MapListRow> maps;
        MapScene mapScene;
        // The models that finished loading, and their textures by name.
        std::vector<MapModel> mapModels;
        std::map<std::string, MapModelTextureRow> mapModelTextures;
        std::string mapState = "idle";
        std::string mapMessage;
        // How far the map being opened is (0..1) and its name.
        double mapProgress = 0;
        std::string mapLoadingName;
        std::vector<std::string> mapWarnings;
        int mapModelsLoaded = 0;
        int mapModelCount = 0;
        MapEditState mapEditState;
        std::vector<MapPlayerRow> mapPlayers;
        // The open map's scripts (the tree; a script's lines are read when it is shown).
        MapScripts mapScripts;
        // The open map's name in the map list, WorldInfo and map.str.
        MapPropertiesData mapProperties;
        // The open map's END triggers (views/triggers_panel.h).
        MapTriggers mapTriggers;
        std::vector<RoadTypeRow> roadTypes;
        MapEditorRow mapEditorRow;
        // The height and texture tools chosen last: what the Heights and Textures tools pick again.
        std::string lastHeightTool = "raise";
        std::string lastTextureTool = "paint";
        std::vector<std::int64_t> selection;
        // The points of the polygon trigger (or water area) being drawn.
        std::vector<MapPolygonDraftRow> polygonDraft;
        // The "?" help: the polygon trigger terms by term, the editor's terms by "subject/term" and by term.
        std::map<std::string, PolygonTriggerTermRow> polygonTriggerTerms;
        std::map<std::string, EditorTermRow> editorTerms;
        // The ground point under the cursor while it is over the map: where Ctrl+V pastes.
        std::optional<std::array<float, 2>> cursorGround;
        PlayRow playRow;
        std::vector<FactionRow> factions;
        std::vector<PlayerColorRow> playerColors;
        NewMapRow newMapRow;
        std::vector<TerrainTextureRow> terrainTextures;
        MapTextureUsageRow textureUsage;
        // The textures the open map could not take now: name, the core's reason.
        std::map<std::string, std::string> textureRefusals;
        Settings settings;
        GameFolders gameFolders;

        // Raised on the UI thread after a read that changed something.
        sigc::signal<void(const ChangeSet&)> changed;

        // `databasePath` "": the user's store; `background` false: the core runs on the caller's thread (headless).
        EditorModel(std::string_view databasePath, Settings settings, GameFolders gameFolders, bool background = true);

        EditorModel(const EditorModel&) = delete;

        EditorModel& operator=(const EditorModel&) = delete;

        ~EditorModel();

        // The user's store: $XDG_CACHE_HOME/END Editor/editor.sqlite.
        static std::string defaultDatabasePath();

        // Opens the game folder (the one given, else the last one or the one found) and starts the ticks; false when
        // there was no folder to open (a first start without the game found: the window asks for it).
        bool start(std::string_view gameDirectory = {}, std::string_view baseDirectory = {});

        // Ends the ticks, the core's thread and the core.
        void shutdown();

        // Sends a command to the core on its thread; `answer` gets the core's answer on the UI thread once it ran.
        void send(std::string_view command, Answer answer = {});

        // Runs the core's queued work to its end and takes what it changed (headless use).
        void drain();

        void openGame(std::string_view gameDirectory, std::string_view chosenBase = {});

        void openMap(std::string_view path);

        // The New Map dialog's Create (map.new; the core checks the numbers and says why not).
        void createMap(std::string_view name,
                       std::string_view width,
                       std::string_view height,
                       std::string_view border,
                       std::string_view baseHeight,
                       std::string_view texture,
                       int startPositions,
                       bool replace);

        void saveMap(std::string_view file);

        void undo();

        void redo();

        void copy();

        void paste();

        void duplicate();

        void selectAll();

        void playMap();

        void stopGame();

        bool canEditMap() const;

        // Shows an object's model in the preview: its Model with what its Draw module hides when idle (muzzle
        // flashes, hidden sub objects); "This object has no model" without one.
        void showModel(const ObjectRow& objectRow);

        // Plays one of the preview model's animations ("" the bind pose).
        void playAnimation(std::string_view animation);

        // The command set's 18 slots of an object as the open map has them ("" empty).
        std::array<std::string, 18> slots(const ObjectRow& objectRow) const;

        // A command button by name, nothing when there is none.
        const CommandButtonRow* commandButton(std::string_view name) const;

        std::filesystem::path userMapsFolder() const;

        // The object's properties as the map stores them (read on demand for the inspector).
        std::vector<MapPropertyRow> mapObjectProperties(std::int64_t objectId);

        // The sides the side drop-downs offer: the game's playable factions' sides, then the other sides the map's
        // objects are for (objectForSide), each once.
        std::vector<std::string> sideChoices() const;

        // A script's or group's lines and hints, read when it is shown.
        ScriptDetail scriptDetail(std::int64_t scriptId);

        // The "?" help of an editor term ("subject/term" or term), nothing when the core has none.
        const EditorTermRow* editorTerm(std::string_view key) const;

        const PolygonTriggerTermRow* polygonTriggerTerm(std::string_view term) const;

        bool isHeightTool() const;

        bool isTextureTool() const;

      private:
        void apply(StoreChanges storeChanges);

        void applyMap(StoreChanges& storeChanges, ChangeSet& changeSet);

        void takePosted();

        bool background = true;
        CoreLibrary coreLibrary;
        bool coreStarted = false;
        std::optional<StoreReader> coreStoreReader;
        std::optional<StoreReader> storeReader;
        std::optional<CoreQueue> coreQueue;
        // What the core's thread posts for the UI thread.
        Glib::Dispatcher dispatcher;
        std::mutex postedMutex;
        std::deque<std::function<void()>> posted;
        sigc::connection timer;
        // The map path of the last map.open until the store shows that map: changes of the map before it (a load it
        // superseded) are not shown.
        std::optional<std::string> mapRequest;
        // END_EDITOR_PLAY_APP (the Flatpak's launcher): the game Play starts while the user chose none, offered once.
        bool playAppOffered = false;
        // The model asked for last (name, muzzle flashes, hidden sub objects, tab separated).
        std::string modelRequest;
    };
}
