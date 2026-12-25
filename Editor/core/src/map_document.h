#pragma once

#include "layer_files.h"
#include "map_file.h"
#include "terrain/terrain_change.h"
#include "terrain/terrain_rectangle.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // An owner an object of the map can have, and the team the editor gives the objects it owns: a
    // player of the map's SidesList, or a start position of a multiplayer map.
    struct MapPlayer {
        std::string name;  // playerName ("" for the neutral player)
        std::string displayName;  // playerDisplayName
        std::string team;  // its default team: "team" + playerName
        std::uint32_t color = 0xFFFFFF;
        bool neutral = false;
        // A start position (1.., name "Start<n>", team "teamStart<n>"), 0 a player of the SidesList.
        // A multiplayer map's SidesList has no players of the game: GeneralsX's engine gives an
        // object whose originalOwner is "teamStart<n>" to the player who starts at start position
        // n, and leaves it out when nobody starts there (GameLogic.cpp, StartPositionOwner.h).
        int start = 0;
    };
    // The SidesList players that have their default team, then the start positions
    // (mapStartPositions) on a map of two or more.
    std::vector<MapPlayer> mapPlayers(const MapFile& map);
    // The same with the start positions counted already (an open document's: MapDocument::startPositions).
    std::vector<MapPlayer> mapPlayers(const MapFile& map, int startPositions);
    // Every team of the SidesList (teamName), in file order, then the start positions' teams.
    std::vector<std::string> mapTeams(const MapFile& map);
    std::vector<std::string> mapTeams(const MapFile& map, int startPositions);
    // The map's start positions, like the game's map cache counts them: the waypoints
    // "Player_1_Start", "Player_2_Start".. up to the first number missing, at most 8. A map of two
    // or more is a multiplayer map (Play starts it as a skirmish).
    int mapStartPositions(const MapFile& map);
    // The start position a waypoint marks: n for a waypoint named "Player_<n>_Start" (1..8), else 0.
    int startPositionOf(const MapObject& object);
    // The start position whose objects a team is: n for "teamStart<n>" (1..8), else 0.
    int startPositionOfTeam(std::string_view team);
    // The editor's color (0xRRGGBB) of start position n (1..8): its waypoint's label, its owner in the
    // owner menus and the objects it owns. The game has none (whoever starts there brings theirs).
    std::uint32_t startPositionColor(int start);

    // The template name of waypoints (WorldBuilder's WaypointTool).
    inline constexpr const char* waypointTemplate = "*Waypoints/Waypoint";

    // An open map that can be edited and written back: objects placed, moved, turned, raised,
    // given other properties and removed, waypoints linked, with undo and redo; everything else
    // of the file is kept byte for byte.
    //
    // Each child of the ObjectsList chunk is kept as its original bytes. A move or a turn rewrites
    // the position and angle inside them (the same fields in every Object version), a height
    // change of a version 3 object its z; an object given other properties (or a height while it
    // is an older version) is written again as an Object version 3 chunk, like a placed one. A
    // removed object is left out when saving. The table of contents only grows: names new chunks
    // need are appended to it. WaypointsList is written again only when its links changed.
    class MapDocument {
      public:
        struct Object {
            std::int64_t id = 0;  // 1.. for the objects the engine keeps; 0 for chunks it drops
            MapObject object;
            std::string chunk;  // the whole chunk: header and data
            bool removed = false;
        };
        // A link between two waypoints, by their waypointID.
        using Link = std::array<std::int32_t, 2>;

        explicit MapDocument(MapFile map);

        // The file as read; its `objects` are moved into objects() (map().objects is empty), and its
        // `polygons` are the polygon triggers as they are now, with the edits.
        const MapFile& map() const {
            return this->file;
        }
        // Every child of ObjectsList in file order, then placed objects. Shown: id != 0 and not removed.
        const std::vector<Object>& objects() const {
            return this->entries;
        }
        const Object* find(std::int64_t id) const;
        const std::vector<Link>& links() const {
            return this->waypointLinks;
        }
        // The waypointID of a shown waypoint, 0 when the object is none.
        std::int32_t waypointId(std::int64_t id) const;
        // The side an object is for (its objectForSide, a string: the game reads it as one), "" for every side or
        // when there is no such object.
        std::string objectForSide(std::int64_t id) const;
        // The shown waypoint with this waypointID, 0 when there is none.
        std::int64_t waypointObject(std::int32_t waypointId) const;
        // The other end of a road or bridge segment: after a POINT1 the next shown object if it is
        // a POINT2, before a POINT2 the previous shown one if it is a POINT1 (how the engine pairs
        // them). 0 when the object is no road point or has no partner.
        std::int64_t roadPartner(std::int64_t id) const;
        // Grows with every edit, undo and redo.
        std::int64_t revision() const {
            return this->editRevision;
        }

        // Every edit between begin() and commit() is one undo step (groups nest; the outermost
        // commit records it). An edit outside a group is a step of its own.
        void begin();
        void commit();

        // Places a new object at a world position (z above the ground), owned by `team`. Returns
        // its id. With `properties` (a copy) it takes those instead of MapObject's defaults and the
        // owner, and gets a new uniqueID.
        std::int64_t place(const std::string& templateName,
                           float x,
                           float y,
                           float angle,
                           const std::string& team,
                           std::int32_t flags = 0,
                           float z = 0,
                           const Dict* properties = nullptr);
        // A new waypoint ("Waypoint <n>" with the next waypointID), like WorldBuilder's.
        std::int64_t placeWaypoint(float x, float y);
        // A new waypoint of this name (a start position, "Player_<n>_Start"), otherwise like placeWaypoint.
        std::int64_t placeNamedWaypoint(float x, float y, std::string_view name);
        // The shown waypoint of start position n ("Player_<n>_Start", the first one), 0 when there is none.
        std::int64_t startWaypoint(int start) const;
        // The start positions as the game counts them (mapStartPositions) over the objects as they are now.
        int startPositions() const;
        // A road or bridge segment: two objects of the road type, the first with the POINT1 flag,
        // the second with POINT2, owned by the neutral team. Returns the first id (the second is +1).
        std::int64_t placeRoad(const std::string& roadType,
                               bool bridge,
                               float x0,
                               float y0,
                               float x1,
                               float y1,
                               std::int32_t cornerFlags = 0);
        // Each returns false when there is no such (shown) object or nothing would change.
        bool move(std::int64_t id, float x, float y);
        bool rotate(std::int64_t id, float angle);
        bool setHeight(std::int64_t id, float z);  // above the ground
        bool setProperty(std::int64_t id, const DictValue& value);  // replaces the key's value or adds it
        bool removeProperty(std::int64_t id, const std::string& key);
        // Removes the object, and the links of a waypoint.
        bool remove(std::int64_t id);
        // Adds the link from one waypoint to another, or removes it when it is there.
        bool toggleLink(std::int64_t from, std::int64_t to);

        // The polygon triggers (the engine's PolygonTrigger; map_file.h MapPolygon), by their id
        // (m_triggerID). Each returns false (0) when there is no such one or nothing would change.
        const MapPolygon* findPolygon(std::int32_t id) const;
        // Adds a polygon trigger at the end of the list with a new id (one past the largest the map
        // has had, like the engine's s_currentID). Returns the id.
        std::int32_t addPolygon(MapPolygon polygon);
        // Replaces one (its id stays).
        bool setPolygon(std::int32_t id, MapPolygon polygon);
        bool removePolygon(std::int32_t id);
        // The id addPolygon() gives the next one.
        std::int32_t nextPolygon() const {
            return this->nextPolygonId;
        }
        // Whether the polygon trigger is not the map's as it was read: added, or changed.
        bool polygonAdded(std::int32_t id) const;
        bool polygonChanged(const MapPolygon& polygon) const;
        // Whether the last edit, undo or redo changed the polygon triggers, and the one it changed
        // last (0 when it removed it or changed none).
        bool lastChangedPolygons() const {
            return this->changedPolygons;
        }
        std::int32_t lastPolygonId() const {
            return this->changedPolygon;
        }

        // The map's WorldInfo (its world dictionary: mapName, compression, weather...), as it is now.
        const Dict& worldInfo() const {
            return this->file.worldInfo;
        }
        // Whether the map file has a WorldInfo chunk (every map WorldBuilder wrote has one; it must
        // come before SidesList, so the editor does not add one).
        bool hasWorldInfoChunk() const;
        // Sets a WorldInfo value (replaces the key's value, or adds the key at the end); removes a key.
        // Each returns false when nothing would change or the map has no WorldInfo chunk. The chunk is
        // written again only when it differs from the map as it was read.
        bool setWorldInfo(const DictValue& value);
        bool removeWorldInfo(std::string_view key);
        // Whether the last edit, undo or redo changed WorldInfo.
        bool lastChangedWorldInfo() const {
            return this->changedWorldInfo;
        }

        // The SidesList chunk (players, teams, their scripts): its data as it is now, and its version. Empty
        // data and version 0 when the map has none.
        const std::string& sidesListData() const {
            return this->sidesList;
        }
        std::uint16_t sidesListVersion() const {
            return this->sidesListChunkVersion;
        }
        // The table of contents (name id -> name), with the names edits added.
        const std::map<std::uint32_t, std::string>& names() const {
            return this->file.names;
        }
        // The id of a name new SidesList data uses (added to the table of contents when the map lacks it;
        // save() writes it while the SidesList holds the edit).
        std::uint32_t sidesListNameId(const std::string& name);
        // A dictionary (a team's) as the SidesList stores it, its keys by their ids (added as above).
        std::string encodeSidesListDict(const Dict& dict);
        // Replaces the SidesList chunk's data (one undo step): the map's sides, teams and scripts are read
        // from it again. Throws ChunkError, changing nothing, when the new data cannot be read.
        void changeSidesList(std::string data);
        // Whether the last edit, undo or redo changed the SidesList.
        bool lastChangedSidesList() const {
            return this->changedSidesList;
        }

        // The terrain (terrain/map_terrain.h: HeightMapData and BlendTileData), as it is now.
        const MapTerrain& terrain() const {
            return this->file.terrain;
        }
        // Changes the terrain's samples and cells inside a rectangle: `change` gets the terrain and may
        // change anything of it inside the rectangle (outside it, nothing). The rectangle's blocks of
        // 32 x 32 are copied into the open step the first time a step touches them (copy on first
        // touch); the commit keeps those that changed. One undo goes back through object, layer and
        // terrain edits in the order they were made. save() writes the terrain chunks again only when a
        // step that changed them is done (else their bytes as read).
        void changeTerrain(const TerrainRectangle& terrainRectangle, const std::function<void(MapTerrain&)>& change);
        // Changes the terrain's tables (texture classes, blend tiles, cliff infos, their counts): they
        // are copied whole into the open step the first time. No cell looks different for it (a cell's
        // look changes only with its indices, changeTerrain's), so the view is not marked; a change of the
        // texture classes is the atlas's (EditorCore compares them).
        void changeTerrainTables(const std::function<void(MapTerrain&)>& change);
        // Takes back what the open step changed of the terrain (its blocks and tables as they were before),
        // so its commit records no terrain change: a texture stroke refused at its release.
        void revertOpenTerrain();
        // Whether the last edit, undo or redo changed the terrain.
        bool lastChangedTerrain() const {
            return this->changedTerrain;
        }
        // Whether a step that changed the terrain is done: save() encodes the terrain chunks.
        bool terrainEdited() const;
        // Whether a done step changed the textures (TerrainChange::textures): the editor saves the terrain
        // with its tables optimized (WorldBuilder's optimizeTiles, save(savedTerrain)).
        bool texturesEdited() const;
        // The samples and cells that changeTerrain, undo and redo may have changed since the last call
        // (whole 32 x 32 blocks for an undo or redo, the whole map when the texture classes changed), and forgets
        // them; none when nothing. What the view rebuilds, also while a stroke's step is still open.
        std::optional<TerrainRectangle> takeChangedTerrain();

        // A change of the map's own files (map.ini, map.str: its objects, map_layer.h), recorded in the
        // same history as the object edits: one undo goes back through both in the order they were
        // made. Inside a group it joins the group's step; `what` is what the step did ("" keeps the
        // group's). Nothing is recorded when the files are the same.
        void recordLayer(LayerFiles before, LayerFiles after, const std::string& what);

        bool undo();
        bool redo();
        // The files the last undo or redo went back or forward to, nullptr when its step did not
        // change them (or the last call was an edit). Valid until the next edit, undo or redo.
        const LayerFiles* lastLayer() const {
            return this->lastLayerFiles;
        }
        // What that step of the files did (recordLayer's `what`).
        const std::string& lastLayerWhat() const {
            return this->lastLayerLabel;
        }
        std::size_t undoCount() const {
            return this->done.size();
        }
        std::size_t redoCount() const {
            return this->undone.size();
        }
        // The objects the last edit, undo or redo changed, and whether it changed links.
        const std::vector<std::int64_t>& lastChanged() const {
            return this->changed;
        }
        bool lastChangedLinks() const {
            return this->changedLinks;
        }
        std::int64_t lastChangedId() const {
            return this->changed.empty() ? 0 : this->changed.back();
        }
        // Whether there are edits since opening or the last save.
        bool edited() const {
            return this->done.size() != this->savedAt || this->savedAtValid == false;
        }

        // The file with the edits: uncompressed (the game reads both), same chunk versions.
        std::string save() const;
        // The same with `savedTerrain` written as the terrain when it was edited (the terrain with its
        // texture tables optimized; the document keeps its own).
        std::string save(const MapTerrain& savedTerrain) const;
        void markSaved();

      private:
        struct Change {
            std::size_t index = 0;  // in entries
            Object before, after;
        };
        struct LayerChange {
            LayerFiles before, after;
            std::string what;
        };
        struct Edit {
            std::vector<Change> changes;
            bool links = false;
            std::vector<Link> linksBefore, linksAfter;
            bool polygons = false;
            std::vector<MapPolygon> polygonsBefore, polygonsAfter;
            std::int32_t polygon = 0;  // the polygon trigger it changed last
            bool worldInfo = false;
            Dict worldInfoBefore, worldInfoAfter;
            std::optional<LayerChange> layer;
            std::optional<TerrainChange> terrain;
            bool sidesList = false;
            std::string sidesListBefore, sidesListAfter;
        };
        // Starts a group for one edit call unless one is open; commits it when it ends.
        struct Step {
            explicit Step(MapDocument& document) : document(document) {
                document.begin();
            }
            ~Step() {
                document.commit();
            }
            MapDocument& document;
        };

        Object* findShown(std::int64_t id);
        std::size_t indexOf(std::int64_t id) const;
        Object& touch(std::size_t index);
        void touchLinks();
        // Before a polygon trigger edit: the list as it was goes into the open step.
        void touchPolygons(std::int32_t id);
        std::size_t polygonIndex(std::int32_t id) const;
        // The version the PolygonTriggers chunk is written in, and its data in that version's layout.
        std::uint16_t polygonsWriteVersion() const;
        std::string encodePolygons() const;
        // Before a WorldInfo edit: the dictionary as it was goes into the open step.
        void touchWorldInfo();
        // The WorldInfo chunk's data: the dictionary, its keys by their ids in the table of contents.
        std::string encodeWorldInfo() const;
        // DataChunkOutput::writeDict with the table of contents' ids.
        std::string encodeDict(const Dict& dict) const;
        // The sides, teams and scripts read again from the SidesList data (throws ChunkError).
        void readSidesList(const std::string& data);
        std::uint32_t knownNameId(std::string_view name) const;
        std::uint32_t nameId(const std::string& name);
        std::string encodeObject(const MapObject& object);
        std::string uniqueId(const std::string& name);
        std::int64_t add(MapObject object);
        void setTransform(Object& object, float x, float y, float angle);
        void apply(const Edit& edit, bool forward);
        void pointAtLayer(const Edit& edit, bool forward);
        void record(Edit edit);

        MapFile file;
        std::vector<Object> entries;
        std::vector<Link> waypointLinks;
        std::vector<MapPolygon> polygonsAsRead;
        Dict worldInfoAsRead;
        std::int32_t nextPolygonId = 1;
        std::vector<std::string> addedNames;  // appended to the table of contents, in id order
        std::uint32_t nextNameId = 1;
        std::int64_t nextId = 1;
        int nextUniqueNumber = 0;
        std::int32_t nextWaypointId = 1;
        std::vector<Edit> done, undone;
        int depth = 0;
        Edit open;  // the group being built
        std::size_t savedAt = 0;
        bool savedAtValid = true;  // false when the saved state was undone past and edited over
        std::vector<std::int64_t> changed;
        bool changedLinks = false;
        bool changedPolygons = false;
        std::int32_t changedPolygon = 0;
        bool changedWorldInfo = false;
        std::string sidesList;
        std::string sidesListAsRead;
        std::uint16_t sidesListChunkVersion = 0;
        std::set<std::string, std::less<>> sidesListNames;  // names added for SidesList data
        bool changedSidesList = false;
        bool changedTerrain = false;
        std::optional<TerrainRectangle> changedTerrainRectangle;
        // Adds a rectangle to changedTerrainRectangle (clipped to the map).
        void markTerrain(const TerrainRectangle& terrainRectangle);
        std::int64_t editRevision = 0;
        const LayerFiles* lastLayerFiles = nullptr;
        std::string lastLayerLabel;
    };
}
