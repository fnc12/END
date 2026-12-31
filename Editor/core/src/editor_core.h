#pragma once

#include "agent/agent_service.h"
#include "agent/editor_control.h"
#include "commands.h"
#include "game_catalog.h"
#include "game_files.h"
#include "ini_objects.h"
#include "map_document.h"
#include "map_editor.h"
#include "map_file.h"
#include "map_file_format.h"
#include "map_layer.h"
#include "map_side_files.h"
#include "map_scene.h"
#include "end_map/editor_test_map.h"
#include "end_model/model_loader.h"
#include "new_map/game_data_defaults.h"
#include "play/play_log_reader.h"
#include "play/play_trigger_error.h"
#include "play/trigger_error_line_parser.h"
#include "storage.h"
#include "terrain_ini.h"
#include "map_audio/commands/map_audio_edit.h"
#include "slot_rules/commands/slot_rules_edit.h"
#include "slot_rules/map_slot_rules.h"
#include "triggers/map_triggers.h"

#include "end_triggers/error.h"
#include "triggers/predefined_variable_key.h"
#include "triggers/trigger_preset.h"

#include <algorithm>
#include <chrono>
#include <deque>
#include <optional>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <variant>
#include <vector>

namespace end_editor {

    // The editor logic behind the C ABI (editor_core_c.h). Not thread safe: the client calls it
    // from one thread. The agent server (agent/) drives it through agent::EditorControl.
    class EditorCore : public agent::EditorControl {
      public:
        // Opens (creates) the store and sets status to "idle". Throws std::system_error on failure.
        explicit EditorCore(std::string dbPath);

        const std::string& dbPath() const {
            return this->path;
        }

        // The map name of the test copy map.play writes into the user Maps folder (the user's own
        // map file is not touched by Play); the game's map dialogs leave it out by the same name.
        static constexpr std::string_view testMapName = end_map::EditorTestMap::name;

        // Parses the command (commands::parse) and checks it against the state: returns "" when it
        // is accepted (done now or queued as a job), "error:<code>" otherwise.
        std::string send(std::string_view command);

        // Runs queued work. Long work (a map being opened, the open map's models) is done a slice of
        // about `sliceBudget` per update, so the client stays responsive, sees the progress and can
        // ask for something else meanwhile.
        void update();

        // The time a slice may take; zero runs one step per update (tests of long work).
        void setSliceBudget(std::chrono::milliseconds budget) {
            this->sliceBudget = budget;
        }

        bool hasPendingWork() const {
            return !this->jobs.empty();
        }

        std::size_t pendingJobCount() const override;

        // The agent server's port (agent.start), 0 when it is off.
        std::uint16_t agentPort() const;

        // For END's map builders only (end-editor-cli --build-official-maps, the scripts that make
        // EndMaps.big and the map tests' copies): saves under an official map's name are written.
        // No command turns it on, so the apps and their agents keep official maps read only.
        void allowOfficialMapSaves();

        // agent::EditorControl (editor_core_agent.cpp): send() for the agent, which may not stop or
        // move its own server; whether the work an agent waits for is done; the trigger set's text.
        std::string runCommand(std::string_view command) override;

        bool settled(agent::Until until) const override;

        std::string triggerSetText() const override;

        std::vector<std::string> mapCameoNames() const override;

        std::optional<agent::MapCameo> mapCameo(std::string_view imageName, std::string& error) const override;

      private:
        // Queued work, run by update(). The client's commands that become jobs are queued as they
        // were parsed.
        struct LoadMapModels {};  // the next slice of the open map's models
        struct ContinueOpenMap {};  // the next slice of the map being opened (`opening`)
        struct EditMap {
            commands::Edit edit;
        };
        // map.save (any .endmap file) and map.save_as (an .endmap in the user Maps folder).
        struct SaveMapTo {
            std::string path;
            bool saveAs = false;  // does not replace another file unless `replace`
            bool replace = false;
            std::string what;  // what made it (map.new), the note says it before "saved as"; "" a save
        };
        struct ListMaps {};  // the maps table again (maps.user)
        struct ReadTextureSwatches {};  // the next slice of terrain_textures' swatches (pendingSwatches)
        struct EditLayer {  // mapobj.*
            commands::LayerEdit edit;
        };
        struct EditTriggers {  // triggers.*
            TriggerEdit edit;
        };
        struct EditSlotRules {  // map.slots.*, map.rules.*
            SlotRulesEdit edit;
        };
        struct EditMapAudio {  // map.audio.*
            MapAudioEdit edit;
        };
        using Job = std::variant<commands::OpenGame,
                                 commands::OpenModel,
                                 commands::PlayAnimation,
                                 commands::OpenMap,
                                 NewMap,
                                 ContinueOpenMap,
                                 LoadMapModels,
                                 EditMap,
                                 ReadTextureSwatches,
                                 SaveMapTo,
                                 ListMaps,
                                 EditLayer,
                                 EditTriggers,
                                 EditSlotRules,
                                 EditMapAudio,
                                 commands::PlayMap,
                                 commands::ReadPlayLog>;
        // Whether a job of one of these kinds is queued.
        template<class... Kinds>
        bool queued() const {
            return std::any_of(this->jobs.begin(), this->jobs.end(), [](const Job& job) {
                return (std::holds_alternative<Kinds>(job) || ...);
            });
        }

        // send(): one kind of command each, after parsing.
        std::string accept(commands::OpenGame&& command);
        std::string accept(commands::OpenModel&& command);
        std::string accept(commands::PlayAnimation&& command);
        std::string accept(commands::OpenMap&& command);
        std::string accept(NewMap&& command);
        std::string accept(commands::SetUserMaps&& command);
        std::string accept(commands::SetEndGame&& command);
        std::string accept(commands::SaveMap&& command);
        std::string accept(commands::SaveMapAs&& command);
        std::string accept(commands::PlayMap&& command);
        std::string accept(commands::PlaySetting&& command);
        std::string accept(commands::ReadPlayLog&& command);
        std::string accept(commands::Edit&& command);
        std::string accept(commands::AgentControl&& command);
        std::string accept(commands::LayerEdit&& command);
        std::string accept(TriggerEdit&& command);
        std::string accept(SlotRulesEdit&& command);
        std::string accept(MapAudioEdit&& command);
        // The open map, or one queued to open.
        bool hasMap() const;
        // update() without the agent server: runs the next job.
        void runJobs();

        void setStatus(const std::string& state,
                       const std::string& message,
                       const std::string& gameDir,
                       std::int64_t objectCount);
        void setModelState(const std::string& name, const std::string& state, const std::string& message);
        void runOpenGame(const commands::OpenGame& command);
        void runOpenModel(const commands::OpenModel& command);
        void runPlayAnimation(const std::string& name);
        void setMapState(const std::string& path, const std::string& state, const std::string& message);
        void clearMap();
        // The maps table: END's official maps (endMapFiles), the game's maps (.map and .endmap
        // under Maps/ of its folders and archives) and the user maps folder's.
        void listMaps();
        // The maps of the user Maps folder (maps.user) into the map list.
        void listUserMaps();
        // Where END's own archives are (BIGFileSystem::loadEndArchives): next to the game chosen for
        // Play, then next to END beside the editor (end.game); the default game app only when neither
        // is known. For each: its
        // executable's folder, or the folder itself and a macOS app bundle's Contents/Resources.
        std::vector<std::filesystem::path> endArchiveFolders() const;
        // Mounts END's map archives (EndMaps*.big) of endArchiveFolders into endMapFiles (the first
        // folder wins) and writes endMapsNote.
        void mountEndMaps(std::vector<std::string>& warnings);
        // map.open: reads the file and builds its scene, then writes the store a slice per update
        // (continueOpenMap); the map row is "loading" with its progress until the last slice.
        void runOpenMap(const std::string& path);
        // What a map is opened from: its .map bytes and, for an END map, the files inside it.
        struct MapSources {
            std::string path;
            std::string name;
            std::string mapBytes;
            bool endMap = false;
            std::optional<std::string> iniText;
            std::optional<std::string> stringsText;
            MapSideFiles mapSideFiles;
            std::string triggersText;
            MapSlotRules mapSlotRules;
        };
        // runOpenMap's work once the bytes are read: parses them and builds the scene, then continueOpenMap.
        void openMapSources(MapSources mapSources);
        void continueOpenMap();
        // map.new (new_map/): the map built from the game's data, opened, then saved where the command says.
        void runNewMap(const NewMap& newMap);
        // The user Maps folder's <name>/<name>.endmap.
        std::filesystem::path userMapPath(std::string_view name) const;
        // The Terrain.ini type of that name (compared without case), nullptr when the game has none.
        const TerrainType* findTerrainType(std::string_view name) const;
        // The map-level check of Save and Play: a note when the open map has fewer than two start
        // positions (not in the game's skirmish and multiplayer lists), else "".
        std::string startPositionWarning() const;
        // After the number of start positions changed: map_players, the editor's teams, map_properties.
        void publishStartPositions();
        // terrain_textures and the new_map row, at game.open; the texture tools' palette.
        void writeNewMapDefaults();
        // A Terrain.ini type's average color and its 64 x 64 swatch (terrain_textures), from its image.
        void readTextureSwatch(const std::string& texture, TerrainTextureRow& terrainTextureRow) const;
        // terrain_textures' swatches still to read (row id, texture), after the game opened: a slice per update,
        // then the status row's texture_swatch_revision.
        std::vector<std::pair<std::int64_t, std::string>> pendingSwatches;
        std::int64_t textureSwatchRevision = 0;
        void runReadTextureSwatches();
        // A queued model.open or model.animation goes before the map being opened (true when one
        // was moved to the front).
        bool previewFirst();
        void runLoadMapModels();
        void queueBeforeModelLoading(Job job);
        void runEditMap(const commands::Edit& edit);
        void runSaveMap(const SaveMapTo& save);
        // Writes the open document to `target`, an END map (writeEndMapFile), never into the game
        // folders; "" when written, else what failed.
        std::string writeMapFiles(const std::filesystem::path& target);
        // The name of END's official map (EndMaps*.big) that `name` is, in any case; "" none.
        std::string officialMapName(std::string_view name) const;
        // Why a save to `target` is refused: END's official maps open read only, and no map of the
        // user takes an official map's name (one map is one copy, as in WC3's editor); "" saved, also
        // always for a map builder (allowOfficialMapSaves).
        std::string officialSaveRefusal(const std::filesystem::path& target) const;
        // Writes the open document as an END map to `target` through the EA map converter
        // (END-TRIGGERS-DESIGN.md 7.10): map_chunks = the EA .map bytes (MapDocument::save), map_ini
        // and map_strings from the layer, solo.ini, readme and asset usage as they were opened, the
        // preview drawn again; "" when written, else what failed.
        std::string writeEndMapFile(const std::filesystem::path& target);
        // An END map's bytes as the .map bytes runOpenMap parses, its layer files and side files;
        // "" when read, else why it was refused.
        std::string readEndMap(std::string bytes,
                               std::string& mapBytes,
                               std::optional<std::string>& iniText,
                               std::optional<std::string>& stringsText,
                               MapSideFiles& mapSideFiles,
                               std::string& triggersText,
                               MapSlotRules& mapSlotRules) const;
        // map.play: the open map with its edits to the test copy, then the game started on it.
        void runPlayMap();
        // play.*: a setting of the Play button; "" or an error code (the note says why).
        std::string setPlaySetting(const commands::PlaySetting& setting);
        // The default game app for the opened game: END next to the editor (end.game) when it can be
        // started, else on macOS /Applications/END.app, otherwise GeneralsXZH or GeneralsX in
        // ~/GeneralsX/Apps (game_launch.h).
        std::string defaultGameApp() const;
        // The game's index of a Multiplayer.ini color (its first entry of that name); none for
        // "Random" and names it does not have.
        std::optional<int> colorIndex(std::string_view name) const;
        void writePlay();
        // The started game ended: the play row says so.
        void pollPlay();
        void relistMaps();
        // Writes one object of the open document to map_objects / map_object_properties (and
        // queues its model when the map has not used it yet); removes the rows when it is gone.
        // `fresh`: the store has no rows of it yet (the map is being opened).
        void writeMapObject(std::int64_t id, bool fresh = false);
        void updateMapEditState(const std::string& message);
        // map_links from the document's waypoint links and road segments.
        void writeMapLinks();
        // The view's side filter changed (view.side): map_objects' hidden again, and a new object revision.
        void publishSideFilter();
        // The map_editor row and map_selection, when they changed.
        void publishEditor();
        // The open map's polygon triggers (editor_core_polygons.cpp): map_polygons and their points,
        // and with `water` the water areas again (map_water), the map row's polygon_revision.
        void publishPolygons(bool water);
        // map_polygon_draft, when the points being drawn changed.
        void publishPolygonDraft();
        // polygon_trigger_terms: the "?" help of the polygon trigger terms.
        void writePolygonTerms();
        // editor_terms: the "?" help of the map's properties, its strings and the run order.
        void writeEditorTerms();
        // The open map's properties (editor_core_properties.cpp): map_properties (its name in the
        // game's map list), map_world_info, map_strings (its map.str entries), and the map row's
        // properties_revision. Written when the map opens and after every change of WorldInfo,
        // map.str, the layer or the triggers (what a string is used by), undo and redo, and a save.
        void publishProperties();
        // The open map's start positions as its objects are now (like mapStartPositions, the map cache's count:
        // Player_1_Start, Player_2_Start, .. without a gap), 0 without a map.
        int openMapStartPositions() const;
        // The open map's slot rules (editor_core_slot_rules.cpp): one map.slots.* or map.rules.* edit, one undo step
        // of the map's history (the rules are in LayerFiles).
        void runEditSlotRules(const SlotRulesEdit& edit);
        // map.audio.*: on the map's audio files (sideFiles.audioFiles), not an undo step.
        void runEditMapAudio(const MapAudioEdit& edit);
        // map_slot_rules, map_rules and map_slot_rules_check (what SlotRulesCheck says of them); part of
        // publishProperties, under its properties_revision.
        void publishSlotRules();
        std::vector<PolygonPoint> publishedDraft;
        // A refused command: the note right away (send() returns the error code too).
        std::string refuse(const std::string& error, const std::string& note);
        // An edit that names a template or a road type the game does not have: the error code.
        std::string checkNames(const commands::Edit& edit);
        MapEditor::RoadKind roadKind(const std::string& name) const;
        // A template as it is on the open map (its map.ini first), else the game's.
        const ObjectInfo* findObject(const std::string& templateName) const;
        // A template of the game data only.
        const ObjectInfo* findGameObject(std::string_view templateName) const;

        // The open map's scripts (editor_core_scripts.cpp). At game.open: Scripts.ini's names and
        // the factions' sides. While the map opens: its players and the map's hints first, then
        // one top-level script or group per step (returns about how many bytes it wrote).
        void loadScriptNames(const std::vector<Faction>& factions);
        void beginMapScripts();
        std::size_t writeMapScriptStep();
        // After an edit of the SidesList (scripts.import, its undo and redo): every script row written again,
        // all at once, the way the map's opening writes them.
        void rewriteMapScripts();
        std::size_t writeMapScript(const Script& script, std::int64_t playerId, std::int64_t groupId, int position);
        // Scripts.ini: internal name -> the name WorldBuilder lists a condition or an action under.
        std::map<std::string, std::string, std::less<>> scriptConditionNames, scriptActionNames;
        std::map<std::string, std::string> factionSides;  // playable faction -> its side

        // The open map's END triggers (editor_core_triggers.cpp, END-TRIGGERS-DESIGN.md 12). One
        // triggers.* edit: one undo step of the map's history (its text is in LayerFiles).
        void runEditTriggers(TriggerEdit&& edit);
        // Checks the set and writes it into the store (map_trigger_*), and the map row's
        // trigger_revision and trigger_errors.
        void publishTriggers();
        // The last text view Apply's answer (map_trigger_apply).
        void writeTriggerApply(std::string_view triggerName,
                               bool ok,
                               const etg::SourceSpan& sourceSpan,
                               std::string_view message);
        // The keys of the predefined variables the game data has (DepositAmount of each object type
        // with an oil income) with their defaults on this map, and the argument dialog's presets.
        std::vector<PredefinedVariableKey> predefinedVariableKeys() const;
        std::vector<TriggerPreset> triggerPresets() const;
        // The checker's errors over the set, with this map's names and game.
        std::vector<etg::Error> checkTriggers() const;
        MapTriggers triggers;
        std::int64_t triggerApplySerial = 0;
        int triggerErrorCount = 0;

        // The open map's own objects (map_layer.h): runs one mapobj.* edit.
        void runEditLayer(const commands::LayerEdit& edit);
        // Writes what the layer changed into the store: the objects it adds or changes (and the
        // game rows back for those it no longer has), the command sets and buttons, its weapons,
        // notes and its row, and the placed objects of those templates (scale, tint, model).
        void publishLayer(const std::string& message);
        ObjectRow objectRow(const ObjectInfo& info, std::string_view layer, std::string_view displayText) const;
        // A command set as it is on the open map (its map.ini first), else the game's.
        const CommandSetInfo* effectiveSet(std::string_view name) const;
        // What an object of the map is made from: the game's object for an override, the original (as
        // on this map) for a copy; nullptr for the game's objects and those only the map defines.
        const ObjectInfo* baseOf(const ObjectInfo& info, std::string_view layer) const;
        // The command set slots it would have without this map's change; nullptr when none.
        const std::array<std::string, commandSetSlots>* baseSlots(const ObjectInfo& info, std::string_view layer) const;
        // ObjectRow::mapChanged and changedSlots: what differs from what it is made from.
        void mapChanges(const ObjectInfo& info, std::string_view layer, ObjectRow& row) const;
        // After an undo or redo: the map's files as that step left them, in the store.
        void restoreLayer(bool undone);
        // Reads the map.ini and map.str next to a map (in the game's archives or on disk), and its
        // side files (sideFiles).
        void loadMapLayer(const std::string& mapPath);
        // The open map's solo.ini, readme.txt and assetusage.txt.
        MapSideFiles sideFiles;
        // map.audio.* changed sideFiles.audioFiles since the map was opened or saved (MapRow::edited).
        bool audioFilesEdited = false;
        GameCatalog catalog;  // command buttons and sets, weapons, armors, the string table
        MapLayer layer;
        std::set<std::string> publishedLayerObjects, publishedLayerSets, publishedLayerButtons;
        std::int64_t objectsRevision = 0;
        bool publishedLayerEmpty = false;  // the store's layer tables are empty

        std::string path;
        std::unique_ptr<Storage> storage;
        std::deque<Job> jobs;
        std::int64_t revision = 0;
        GameFiles files;
        // END's own map archives (EndMaps.big) next to the game Play starts: the official maps the
        // game lists over the game data's (MapCache::loadEndMapsFromArchives).
        GameFiles endMapFiles;
        std::unique_ptr<end_model::ModelLoader> loader;
        end_model::LoadedModel model;

        // Template names compared without case (ASCII); looked up by a view, without a copy.
        struct NoCaseLess {
            using is_transparent = void;
            bool operator()(std::string_view a, std::string_view b) const;
        };
        std::vector<ObjectInfo> objectInfos;
        // Template name (a view of objectInfos' name) -> objectInfos.
        std::map<std::string_view, std::size_t, NoCaseLess> objectsByName;
        // Models of the open map still to load, in map_models id order.
        struct PendingMapModel {
            std::int64_t id = 0;
            std::string model;
            end_model::ModelLoader::Hiding hiding;
            // The model's Offset and the further models of the template (END-SHIPYARD-DESIGN.md), merged into
            // the one model the map draws.
            std::array<float, 3> modelOffset{};
            std::vector<ModelPiece> pieces;
        };
        std::vector<PendingMapModel> mapModels;
        std::size_t nextMapModel = 0;
        std::set<std::string> mapTextures;  // names already in map_model_textures
        // Model, muzzle flashes, hidden sub-objects, the offsets and pieces (as text): one map_models row each.
        using ModelKey = std::tuple<std::string, std::string, std::string, std::string>;
        std::map<ModelKey, std::int64_t> mapModelIds;  // -> map_models id
        bool mapModelJobQueued = false;
        // The map being opened: what is still to write into the store after the first update.
        struct OpeningMap {
            std::string path;
            std::string name;
            MapScene scene;  // its chunks and textures are written, then dropped
            std::vector<MapPlayer> players;
            std::vector<std::string> teams;
            std::size_t objectCount = 0;
            std::size_t warningCount = 0;
            bool texturesWritten = false;
            std::size_t nextChunk = 0;
            std::size_t nextObject = 0;  // in document->objects()
            // The scripts: the players' map_script_players ids, the next list and entry.
            int startPositions = 0;  // mapStartPositions: two or more, a multiplayer map
            bool scriptsBegun = false;
            bool scriptsWritten = false;
            std::vector<std::int64_t> scriptPlayers;
            std::size_t nextScriptList = 0;
            std::size_t nextScriptEntry = 0;
            int nextGroupPosition = 0;
            int nextScriptPosition = 0;
        };
        std::optional<OpeningMap> opening;
        std::chrono::milliseconds sliceBudget{40};
        // What a slice may write at most (its commit takes time after the budget was measured).
        static constexpr std::size_t sliceBytes = std::size_t(4) << 20;
        std::unique_ptr<MapDocument> document;  // the open map, for editing and saving
        std::vector<std::array<float, 3>> tileColors;  // of the open map, for its preview
        TerrainAtlasLayout terrainAtlasLayout;  // of the open map, to build its terrain chunks again
        // After an edit, undo or redo changed the ground (editor_core_terrain.cpp): the view's terrain
        // chunks over those samples (and the cells around them, whose normals change) built again and
        // replaced with the next terrain_revision, the map row's heights, and the objects there (they stay
        // at their height above the ground).
        void refreshTerrainView(const TerrainRectangle& terrainRectangle);
        // The texture classes the view's terrain texture was made for (editor_core_textures.cpp).
        std::vector<MapTextureClass> atlasTextureClasses;
        // After the map's texture classes changed (a texture painted for the first time, its undo): the
        // terrain texture (map_textures "terrain") made again, the map row's atlas_revision, every chunk.
        void rebuildTerrainAtlas();
        // A texture command's name as Terrain.ini writes it; refused (the error code) when it has none.
        std::string checkTextures(commands::Edit& edit);
        // The open map's bytes to save: after a texture edit with its terrain tables optimized.
        std::string savedMapBytes() const;
        std::vector<RoadType> roadTypes;  // of the opened game
        MapEditor editor;  // the user's tool, selection, clipboard and note; outlives the maps
        MapEditor::State published;
        std::int64_t publishedSelection = -1;
        std::string userMapsFolder;  // the game's user Maps folder, listed with the game's maps
        std::string endGame;  // END next to the editor (end.game): the default game app
        // status.end_maps_note: why END's official maps are not listed, "" when they are.
        std::string endMapsNote;
        std::int64_t mapListRevision = 0;
        std::vector<std::filesystem::path> gameFolders;  // map.save never writes inside them
        std::vector<std::string> factionNames;  // PlayerTemplate.ini's playable factions
        std::vector<Faction> playableFactions;  // the same with their sides, in file order
        std::vector<TerrainType> terrainTypes;  // Terrain.ini's types, in file order
        GameDataDefaults gameDataDefaults;  // what a new map takes from GameData.ini
        // Multiplayer.ini's player colors; the position is the game's color index.
        std::vector<std::string> colorNames;
        PlayRow play;  // the Play button's settings and its last run (the store's play row)
        // play.stop asked the game to quit at this time; it is ended for good 3 s later.
        std::optional<std::chrono::steady_clock::time_point> playStopAsked;

        // The END trigger runtime errors of the last test play (END-TRIGGERS-DESIGN.md 10.3,
        // editor_core_play_errors.cpp): its play.log (or the file of play.read_log) is followed as
        // it grows, its TRIGGER_ERROR lines read into playTriggerErrors and written into the store
        // with the triggers (map_trigger_run_errors, the failed marks). A new Play, play.read_log or
        // another map starts them again.
        void runReadPlayLog(const commands::ReadPlayLog& readPlayLog);
        // Follows the log from its start, without the errors there were.
        void followPlayLog(std::string logPath);
        // Reads what the log got since the last time (every quarter of a second, or at once while
        // more is left, or `now`), and publishes the triggers again when it had new errors: then true.
        bool readPlayLog(bool now);
        PlayLogReader playLogReader;
        TriggerErrorLineParser triggerErrorLineParser;
        std::vector<PlayTriggerError> playTriggerErrors;
        std::optional<std::chrono::steady_clock::time_point> playLogReadAt;
        bool playLogHasMore = false;

        bool servingAgent = false;  // a command of the agent is being sent (agent.* is refused)
        bool officialMapSavesAllowed = false;  // allowOfficialMapSaves: a map builder, not an app
        // agent.start; none when it is off. Last: it reads the store, so it goes first.
        std::unique_ptr<agent::AgentService> agentService;
    };
}
