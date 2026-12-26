#include "map_document.h"

#include "overloaded.h"
#include "single_chunk_file.h"
#include "terrain/terrain_block_copier.h"
#include "terrain/terrain_encoder.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string_view>
#include <utility>

namespace end_editor {

    namespace {
        void putU16(std::string& out, std::uint16_t value) {
            out.append(reinterpret_cast<const char*>(&value), 2);
        }
        void putU32(std::string& out, std::uint32_t value) {
            out.append(reinterpret_cast<const char*>(&value), 4);
        }
        void putFloat(std::string& out, float value) {
            out.append(reinterpret_cast<const char*>(&value), 4);
        }
        void putAscii(std::string& out, const std::string& text) {
            putU16(out, std::uint16_t(std::min<std::size_t>(text.size(), 0xFFFF)));
            out.append(text, 0, std::min<std::size_t>(text.size(), 0xFFFF));
        }
        // UTF-8 in, UTF-16 out (the game's UnicodeString has no surrogate pairs: those become U+FFFD).
        void putUnicode(std::string& out, const std::string& text) {
            std::vector<std::uint16_t> units;
            for (std::size_t i = 0; i < text.size();) {
                const auto c = std::uint8_t(text[i]);
                std::uint32_t code = 0xFFFD;
                std::size_t length = 1;
                if (c < 0x80) {
                    code = c;
                } else if ((c >> 5) == 0x6 && i + 1 < text.size()) {
                    code = ((c & 0x1Fu) << 6) | (std::uint8_t(text[i + 1]) & 0x3Fu);
                    length = 2;
                } else if ((c >> 4) == 0xE && i + 2 < text.size()) {
                    code = ((c & 0x0Fu) << 12) | ((std::uint8_t(text[i + 1]) & 0x3Fu) << 6) |
                           (std::uint8_t(text[i + 2]) & 0x3Fu);
                    length = 3;
                } else if ((c >> 3) == 0x1E) {
                    length = 4;
                }
                units.push_back(std::uint16_t(code > 0xFFFF || (code >= 0xD800 && code <= 0xDFFF) ? 0xFFFD : code));
                i += length;
            }
            putU16(out, std::uint16_t(std::min<std::size_t>(units.size(), 0xFFFF)));
            for (std::size_t i = 0; i < units.size() && i < 0xFFFF; ++i) {
                putU16(out, units[i]);
            }
        }

        // An angle in [-pi, pi), like MapObject::normalizeAngle.
        float normalizeAngle(float angle) {
            constexpr float pi = 3.14159265358979f;
            if (!std::isfinite(angle)) {
                return 0;
            }
            angle = std::fmod(angle + pi, 2 * pi);
            if (angle < 0) {
                angle += 2 * pi;
            }
            return angle - pi;
        }

        // The number after the last space of a uniqueID ("AmericaTankCrusader 12" -> 12), or -1.
        int uniqueNumber(std::string_view id) {
            const auto space = id.rfind(' ');
            if (space == std::string::npos || space + 1 >= id.size()) {
                return -1;
            }
            int value = 0;
            for (auto i = space + 1; i < id.size(); ++i) {
                if (id[i] < '0' || id[i] > '9' || value > 100000000) {
                    return -1;
                }
                value = value * 10 + (id[i] - '0');
            }
            return value;
        }

        DictValue boolean(const char* key, bool value) {
            return DictValue{key, value};
        }
        DictValue integer(const char* key, std::int32_t value) {
            return DictValue{key, value};
        }
        DictValue ascii(const char* key, const std::string& text) {
            return DictValue{key, AsciiText{text}};
        }

        // MapObject's defaults for a new object (WorldHeightMap.cpp).
        Dict defaultProperties() {
            return {integer("objectInitialHealth", 100),
                    boolean("objectEnabled", true),
                    boolean("objectIndestructible", false),
                    boolean("objectUnsellable", false),
                    boolean("objectPowered", true),
                    boolean("objectRecruitableAI", true),
                    boolean("objectTargetable", false)};
        }

        void setValue(Dict& dict, const DictValue& value) {
            for (auto& existing: dict) {
                if (existing.key == value.key) {
                    existing = value;
                    return;
                }
            }
            dict.push_back(value);
        }

        std::uint16_t chunkVersion(const std::string& chunk) {
            std::uint16_t version = 0;
            if (chunk.size() >= 6) {
                std::memcpy(&version, chunk.data() + 4, 2);
            }
            return version;
        }
    }

    namespace {
        constexpr int maxSlots = 8;  // the game's MAX_SLOTS

        bool hasTeam(const MapFile& map, std::string_view team) {
            return std::any_of(map.teams.begin(), map.teams.end(), [&](const Dict& dict) {
                const auto* teamName = findDictValue(dict, "teamName");
                return teamName && teamName->text() == team;
            });
        }

        // The start positions' owners, team "teamStart<n>" (n 1..), on a map of two or more start
        // positions. One whose team the SidesList has already is left out.
        template<class F>
        void forEachStart(const MapFile& map, int positions, F&& visit) {
            if (positions < 2) {
                return;
            }
            for (int start = 1; start <= positions; ++start) {
                std::string team = "teamStart" + std::to_string(start);
                if (!hasTeam(map, team)) {
                    visit(start, std::move(team));
                }
            }
        }
    }

    int startPositionOf(const MapObject& object) {
        constexpr std::string_view prefix = "Player_", suffix = "_Start";
        if (object.templateName != waypointTemplate) {
            return 0;
        }
        const auto* name = findDictValue(object.properties, "waypointName");
        if (!name) {
            return 0;
        }
        const std::string_view text = name->text();
        if (text.size() != prefix.size() + 1 + suffix.size() || !text.starts_with(prefix) || !text.ends_with(suffix)) {
            return 0;
        }
        const char digit = text[prefix.size()];
        return digit >= '1' && digit <= '0' + maxSlots ? digit - '0' : 0;
    }

    int startPositionOfTeam(std::string_view team) {
        constexpr std::string_view prefix = "teamStart";
        if (team.size() != prefix.size() + 1 || !team.starts_with(prefix)) {
            return 0;
        }
        const char digit = team.back();
        return digit >= '1' && digit <= '0' + maxSlots ? digit - '0' : 0;
    }

    std::uint32_t startPositionColor(int start) {
        // Red, blue, green, yellow, orange, cyan, purple, pink: far apart, and none of them white
        // (objects nobody owns) or the waypoint markers' gold.
        static constexpr std::array<std::uint32_t, maxSlots>
            colors{0xE8302A, 0x2F6BFF, 0x2DB84A, 0xF2E233, 0xFF8A1F, 0x22D3E6, 0xA347E6, 0xFF5FB8};
        return start >= 1 && start <= maxSlots ? colors[std::size_t(start - 1)] : 0xFFFFFF;
    }

    int mapStartPositions(const MapFile& map) {
        unsigned found = 0;  // bit n - 1: a "Player_<n>_Start" waypoint
        for (const auto& object: map.objects) {
            if (const int start = startPositionOf(object)) {
                found |= 1u << (start - 1);
            }
        }
        int positions = 0;
        while (positions < maxSlots && (found & (1u << positions))) {
            ++positions;
        }
        return positions;
    }

    std::vector<MapPlayer> mapPlayers(const MapFile& map) {
        return mapPlayers(map, mapStartPositions(map));
    }

    std::vector<MapPlayer> mapPlayers(const MapFile& map, int startPositions) {
        std::vector<MapPlayer> players;
        for (const auto& side: map.sides) {
            MapPlayer player;
            if (const auto* name = findDictValue(side.player, "playerName")) {
                player.name = name->text();
            }
            if (const auto* display = findDictValue(side.player, "playerDisplayName")) {
                player.displayName = display->text();
            }
            if (const auto* color = findDictValue(side.player, "playerColor"); color && color->integer()) {
                player.color = std::uint32_t(*color->integer()) & 0xFFFFFF;
            }
            player.neutral = player.name.empty();
            // SidesList.cpp: every player has a default team named "team" + its name.
            player.team = "team" + player.name;
            if (hasTeam(map, player.team)) {
                players.push_back(std::move(player));
            }
        }
        forEachStart(map, startPositions, [&](int start, std::string&& team) {
            MapPlayer player;
            player.name = team.substr(4);  // "Start<n>"
            player.displayName = "Start " + std::to_string(start);
            player.team = std::move(team);
            player.color = startPositionColor(start);
            player.start = start;
            players.push_back(std::move(player));
        });
        return players;
    }

    std::vector<std::string> mapTeams(const MapFile& map) {
        return mapTeams(map, mapStartPositions(map));
    }

    std::vector<std::string> mapTeams(const MapFile& map, int startPositions) {
        std::vector<std::string> teams;
        for (const auto& team: map.teams) {
            if (const auto* name = findDictValue(team, "teamName")) {
                teams.emplace_back(name->text());
            }
        }
        forEachStart(map, startPositions, [&](int, std::string&& team) {
            teams.push_back(std::move(team));
        });
        return teams;
    }

    MapDocument::MapDocument(MapFile map) : file(std::move(map)) {
        for (const auto& [id, name]: this->file.names) {
            this->nextNameId = std::max(this->nextNameId, id + 1);
        }
        // Children of ObjectsList as they are, with the objects the engine keeps (in file order,
        // like MapFile::objects) given ids. The objects move from the file into the entries.
        std::vector<MapObject*> byChunk(this->file.objectChunks.size(), nullptr);
        for (auto& object: this->file.objects) {
            if (object.chunk < byChunk.size()) {
                byChunk[object.chunk] = &object;
            }
        }
        this->entries.reserve(this->file.objectChunks.size());
        for (std::size_t i = 0; i < this->file.objectChunks.size(); ++i) {
            const auto& span = this->file.objectChunks[i];
            Object entry;
            entry.chunk = this->file.data.substr(span.header, span.end - span.header);
            if (byChunk[i]) {
                entry.id = this->nextId++;
                entry.object = std::move(*byChunk[i]);
                if (const auto* unique = findDictValue(entry.object.properties, "uniqueID")) {
                    this->nextUniqueNumber = std::max(this->nextUniqueNumber, uniqueNumber(unique->text()) + 1);
                }
                if (const auto* waypoint = findDictValue(entry.object.properties, "waypointID");
                    waypoint && waypoint->integer()) {
                    this->nextWaypointId = std::max(this->nextWaypointId, *waypoint->integer() + 1);
                }
            }
            this->entries.push_back(std::move(entry));
        }
        this->file.objects.clear();
        this->file.objects.shrink_to_fit();
        this->waypointLinks = this->file.waypointLinks;
        // Links can name waypoints the map no longer has; a new waypoint must not revive them.
        for (const auto& link: this->waypointLinks) {
            this->nextWaypointId = std::max({this->nextWaypointId, link[0] + 1, link[1] + 1});
        }
        this->polygonsAsRead = this->file.polygons;
        this->worldInfoAsRead = this->file.worldInfo;
        for (const auto& chunk: this->file.chunks) {
            if (chunk.name == "SidesList" && this->sidesListChunkVersion == 0) {
                const auto start = chunk.header + DataChunkReader::headerBytes;
                this->sidesList = this->file.data.substr(start, chunk.end - start);
                this->sidesListChunkVersion = std::max<std::uint16_t>(chunk.version, 1);
            }
        }
        this->sidesListAsRead = this->sidesList;
        for (const auto& polygon: this->polygonsAsRead) {
            this->nextPolygonId = std::max(this->nextPolygonId, polygon.id + 1);
        }
    }

    const MapDocument::Object* MapDocument::find(std::int64_t id) const {
        const auto index = this->indexOf(id);
        return index < this->entries.size() && !this->entries[index].removed ? &this->entries[index] : nullptr;
    }

    std::size_t MapDocument::indexOf(std::int64_t id) const {
        // Ids grow with the entries, so the entry is at most at index id - 1.
        if (id <= 0) {
            return this->entries.size();
        }
        for (auto i = std::min(std::size_t(id), this->entries.size()); i-- > 0;) {
            if (this->entries[i].id == id) {
                return i;
            }
        }
        return this->entries.size();
    }

    MapDocument::Object* MapDocument::findShown(std::int64_t id) {
        return const_cast<Object*>(std::as_const(*this).find(id));
    }

    std::int32_t MapDocument::waypointId(std::int64_t id) const {
        const auto* entry = this->find(id);
        const auto* value = entry ? findDictValue(entry->object.properties, "waypointID") : nullptr;
        return value && value->integer() ? *value->integer() : 0;
    }

    std::string MapDocument::objectForSide(std::int64_t id) const {
        const auto* entry = this->find(id);
        const auto* value = entry ? findDictValue(entry->object.properties, "objectForSide") : nullptr;
        const auto* text = value ? std::get_if<AsciiText>(&value->data) : nullptr;
        return text ? text->text : std::string();
    }

    std::int64_t MapDocument::waypointObject(std::int32_t waypointId) const {
        for (const auto& entry: this->entries) {
            if (entry.id == 0 || entry.removed) {
                continue;
            }
            const auto* value = findDictValue(entry.object.properties, "waypointID");
            if (value && value->integer() && *value->integer() == waypointId) {
                return entry.id;
            }
        }
        return 0;
    }

    std::int64_t MapDocument::roadPartner(std::int64_t id) const {
        const auto index = this->indexOf(id);
        if (!this->find(id)) {
            return 0;
        }
        const auto flags = this->entries[index].object.flags;
        const bool first = (flags & (mapObjectRoadPoint1 | mapObjectBridgePoint1)) != 0;
        const bool second = (flags & (mapObjectRoadPoint2 | mapObjectBridgePoint2)) != 0;
        if (!first && !second) {
            return 0;
        }
        const auto wanted =
            first ? (mapObjectRoadPoint2 | mapObjectBridgePoint2) : (mapObjectRoadPoint1 | mapObjectBridgePoint1);
        for (auto i = index;;) {
            if (first ? ++i >= this->entries.size() : i-- == 0) {
                return 0;
            }
            const auto& other = this->entries[i];
            if (other.removed || other.id == 0) {
                continue;
            }
            return (other.object.flags & wanted) ? other.id : 0;
        }
    }

    std::uint32_t MapDocument::nameId(const std::string& name) {
        for (const auto& [id, known]: this->file.names) {
            if (known == name) {
                return id;
            }
        }
        const auto id = this->nextNameId++;
        this->file.names[id] = name;
        this->addedNames.push_back(name);
        return id;
    }

    void MapDocument::begin() {
        if (this->depth++ == 0) {
            this->open = Edit{};
        }
    }

    void MapDocument::commit() {
        if (this->depth == 0 || --this->depth > 0) {
            return;
        }
        auto edit = std::move(this->open);
        this->open = Edit{};
        this->lastLayerFiles = nullptr;
        for (auto& change: edit.changes) {
            change.after = this->entries[change.index];
        }
        std::erase_if(edit.changes, [](const Change& change) {
            return change.before.removed == change.after.removed && change.before.chunk == change.after.chunk;
        });
        if (edit.links) {
            edit.linksAfter = this->waypointLinks;
            edit.links = edit.linksAfter != edit.linksBefore;
        }
        if (edit.layer && edit.layer->before == edit.layer->after) {
            edit.layer.reset();
        }
        if (edit.polygons) {
            edit.polygonsAfter = this->file.polygons;
            edit.polygons = edit.polygonsAfter != edit.polygonsBefore;
        }
        if (edit.worldInfo) {
            edit.worldInfoAfter = this->file.worldInfo;
            edit.worldInfo = edit.worldInfoAfter != edit.worldInfoBefore;
        }
        if (edit.sidesList) {
            edit.sidesListAfter = this->sidesList;
            edit.sidesList = edit.sidesListAfter != edit.sidesListBefore;
        }
        if (edit.terrain) {
            const TerrainBlockCopier terrainBlockCopier;
            auto& terrainChange = *edit.terrain;
            std::vector<TerrainBlock> before;
            std::vector<TerrainBlock> after;
            for (auto& terrainBlock: terrainChange.before) {
                TerrainBlock now;
                now.blockX = terrainBlock.blockX;
                now.blockY = terrainBlock.blockY;
                terrainBlockCopier.copy(this->file.terrain, now);
                if (now != terrainBlock) {
                    before.push_back(std::move(terrainBlock));
                    after.push_back(std::move(now));
                }
            }
            terrainChange.textures = false;
            for (std::size_t block = 0; block < before.size() && !terrainChange.textures; ++block) {
                const auto& was = before.at(block);
                const auto& now = after.at(block);
                terrainChange.textures = was.tileIndexes != now.tileIndexes ||
                                         was.blendTileIndexes != now.blendTileIndexes ||
                                         was.extraBlendTileIndexes != now.extraBlendTileIndexes ||
                                         was.cliffInfoIndexes != now.cliffInfoIndexes;
            }
            terrainChange.before = std::move(before);
            terrainChange.after = std::move(after);
            if (terrainChange.tablesBefore) {
                terrainChange.tablesAfter = terrainBlockCopier.copyTables(this->file.terrain);
                if (terrainChange.tablesAfter == terrainChange.tablesBefore) {
                    terrainChange.tablesBefore.reset();
                    terrainChange.tablesAfter.reset();
                } else {
                    terrainChange.textures = true;
                }
            }
            if (terrainChange.before.empty() && !terrainChange.tablesBefore) {
                edit.terrain.reset();
            }
        }
        if (edit.changes.empty() && !edit.links && !edit.layer && !edit.polygons && !edit.worldInfo && !edit.terrain &&
            !edit.sidesList) {
            return;
        }
        this->changed.clear();
        for (const auto& change: edit.changes) {
            this->changed.push_back(this->entries[change.index].id);
        }
        this->changedLinks = edit.links;
        this->changedPolygons = edit.polygons;
        this->changedPolygon = edit.polygons && this->findPolygon(edit.polygon) ? edit.polygon : 0;
        this->changedWorldInfo = edit.worldInfo;
        this->changedSidesList = edit.sidesList;
        this->changedTerrain = edit.terrain.has_value();
        ++this->editRevision;
        this->record(std::move(edit));
    }

    MapDocument::Object& MapDocument::touch(std::size_t index) {
        const bool seen = std::any_of(this->open.changes.begin(), this->open.changes.end(), [&](const Change& change) {
            return change.index == index;
        });
        if (!seen) {
            this->open.changes.push_back(Change{index, this->entries[index], {}});
        }
        return this->entries[index];
    }

    void MapDocument::touchLinks() {
        if (!this->open.links) {
            this->open.links = true;
            this->open.linksBefore = this->waypointLinks;
            const bool hasChunk =
                std::any_of(this->file.chunks.begin(), this->file.chunks.end(), [](const MapChunkSpan& chunk) {
                    return chunk.name == "WaypointsList";
                });
            if (!hasChunk) {
                this->nameId("WaypointsList");  // save() appends the chunk
            }
        }
    }

    void MapDocument::touchPolygons(std::int32_t id) {
        if (!this->open.polygons) {
            this->open.polygons = true;
            this->open.polygonsBefore = this->file.polygons;
            if (this->file.polygonsVersion == 0) {
                this->nameId("PolygonTriggers");  // save() appends the chunk
            }
        }
        this->open.polygon = id;
    }

    void MapDocument::touchWorldInfo() {
        if (!this->open.worldInfo) {
            this->open.worldInfo = true;
            this->open.worldInfoBefore = this->file.worldInfo;
        }
    }

    void MapDocument::changeTerrain(const TerrainRectangle& terrainRectangle,
                                    const std::function<void(MapTerrain&)>& change) {
        Step step(*this);
        if (!this->open.terrain) {
            this->open.terrain.emplace();
        }
        const TerrainBlockCopier terrainBlockCopier;
        auto& before = this->open.terrain->before;
        for (auto& terrainBlock: terrainBlockCopier.blocksCovering(this->file.terrain, terrainRectangle)) {
            const bool seen = std::any_of(before.begin(), before.end(), [&](const TerrainBlock& known) {
                return known.blockX == terrainBlock.blockX && known.blockY == terrainBlock.blockY;
            });
            if (!seen) {
                terrainBlockCopier.copy(this->file.terrain, terrainBlock);
                before.push_back(std::move(terrainBlock));
            }
        }
        this->markTerrain(terrainRectangle);
        change(this->file.terrain);
    }

    void MapDocument::markTerrain(const TerrainRectangle& terrainRectangle) {
        const auto& terrain = this->file.terrain;
        const TerrainRectangle clipped{std::max(terrainRectangle.x0, 0),
                                       std::max(terrainRectangle.y0, 0),
                                       std::min(terrainRectangle.x1, terrain.width),
                                       std::min(terrainRectangle.y1, terrain.height)};
        if (clipped.x0 >= clipped.x1 || clipped.y0 >= clipped.y1) {
            return;
        }
        if (!this->changedTerrainRectangle) {
            this->changedTerrainRectangle = clipped;
            return;
        }
        auto& changed = *this->changedTerrainRectangle;
        changed = TerrainRectangle{std::min(changed.x0, clipped.x0),
                                   std::min(changed.y0, clipped.y0),
                                   std::max(changed.x1, clipped.x1),
                                   std::max(changed.y1, clipped.y1)};
    }

    std::optional<TerrainRectangle> MapDocument::takeChangedTerrain() {
        auto changed = this->changedTerrainRectangle;
        this->changedTerrainRectangle.reset();
        return changed;
    }

    void MapDocument::changeTerrainTables(const std::function<void(MapTerrain&)>& change) {
        Step step(*this);
        if (!this->open.terrain) {
            this->open.terrain.emplace();
        }
        if (!this->open.terrain->tablesBefore) {
            this->open.terrain->tablesBefore = TerrainBlockCopier().copyTables(this->file.terrain);
        }
        change(this->file.terrain);
    }

    void MapDocument::revertOpenTerrain() {
        if (!this->open.terrain) {
            return;
        }
        const TerrainBlockCopier terrainBlockCopier;
        for (const auto& terrainBlock: this->open.terrain->before) {
            terrainBlockCopier.restore(this->file.terrain, terrainBlock);
            const auto size = TerrainBlockCopier::blockSize;
            this->markTerrain(TerrainRectangle{terrainBlock.blockX * size,
                                               terrainBlock.blockY * size,
                                               (terrainBlock.blockX + 1) * size,
                                               (terrainBlock.blockY + 1) * size});
        }
        if (this->open.terrain->tablesBefore) {
            terrainBlockCopier.restoreTables(this->file.terrain, *this->open.terrain->tablesBefore);
        }
        this->open.terrain.reset();
    }

    bool MapDocument::texturesEdited() const {
        return std::any_of(this->done.begin(), this->done.end(), [](const Edit& edit) {
            return edit.terrain.has_value() && edit.terrain->textures;
        });
    }

    bool MapDocument::terrainEdited() const {
        return std::any_of(this->done.begin(), this->done.end(), [](const Edit& edit) {
            return edit.terrain.has_value();
        });
    }

    bool MapDocument::hasWorldInfoChunk() const {
        return std::any_of(this->file.chunks.begin(), this->file.chunks.end(), [](const MapChunkSpan& chunk) {
            return chunk.name == "WorldInfo";
        });
    }

    bool MapDocument::setWorldInfo(const DictValue& value) {
        auto& worldInfo = this->file.worldInfo;
        const auto found = std::find_if(worldInfo.begin(), worldInfo.end(), [&](const DictValue& known) {
            return known.key == value.key;
        });
        if ((found != worldInfo.end() && *found == value) || !this->hasWorldInfoChunk()) {
            return false;
        }
        Step step(*this);
        this->touchWorldInfo();
        this->nameId(value.key);  // its id in the table of contents, for save()
        if (found != worldInfo.end()) {
            *found = value;
        } else {
            worldInfo.push_back(value);
        }
        return true;
    }

    bool MapDocument::removeWorldInfo(std::string_view key) {
        auto& worldInfo = this->file.worldInfo;
        const auto found = std::find_if(worldInfo.begin(), worldInfo.end(), [&](const DictValue& known) {
            return known.key == key;
        });
        if (found == worldInfo.end()) {
            return false;
        }
        Step step(*this);
        this->touchWorldInfo();
        worldInfo.erase(found);
        return true;
    }

    std::uint32_t MapDocument::knownNameId(std::string_view name) const {
        for (const auto& [id, known]: this->file.names) {
            if (known == name) {
                return id;
            }
        }
        return 0;
    }

    std::string MapDocument::encodeWorldInfo() const {
        // MapObject's WriteWorldDictDataChunk: the Dict (DataChunkOutput::writeDict).
        return this->encodeDict(this->file.worldInfo);
    }

    std::string MapDocument::encodeDict(const Dict& dict) const {
        std::string data;
        putU16(data, std::uint16_t(dict.size()));
        for (const auto& value: dict) {
            putU32(data, (this->knownNameId(value.key) << 8) | value.typeCode());
            std::visit(Overloaded{[&](bool flag) {
                                      data.push_back(char(flag ? 1 : 0));
                                  },
                                  [&](std::int32_t number) {
                                      putU32(data, std::uint32_t(number));
                                  },
                                  [&](float number) {
                                      putFloat(data, number);
                                  },
                                  [&](const AsciiText& text) {
                                      putAscii(data, text.text);
                                  },
                                  [&](const UnicodeText& text) {
                                      putUnicode(data, text.text);
                                  }},
                       value.data);
        }
        return data;
    }

    std::uint32_t MapDocument::sidesListNameId(const std::string& name) {
        this->sidesListNames.insert(name);
        return this->nameId(name);
    }

    std::string MapDocument::encodeSidesListDict(const Dict& dict) {
        for (const auto& value: dict) {
            this->sidesListNameId(value.key);
        }
        return this->encodeDict(dict);
    }

    void MapDocument::readSidesList(const std::string& data) {
        const SingleChunkFile singleChunkFile;
        parseSidesList(singleChunkFile.make(this->file.names, "SidesList", this->sidesListChunkVersion, data),
                       this->file);
    }

    void MapDocument::changeSidesList(std::string data) {
        if (this->sidesListChunkVersion == 0) {
            throw ChunkError("the map has no SidesList");
        }
        if (data == this->sidesList) {
            return;
        }
        this->readSidesList(data);  // throws before anything changed
        Step step(*this);
        if (!this->open.sidesList) {
            this->open.sidesList = true;
            this->open.sidesListBefore = this->sidesList;
        }
        this->sidesList = std::move(data);
    }

    std::size_t MapDocument::polygonIndex(std::int32_t id) const {
        const auto& polygons = this->file.polygons;
        const auto found = std::find_if(polygons.begin(), polygons.end(), [id](const MapPolygon& polygon) {
            return polygon.id == id;
        });
        return std::size_t(found - polygons.begin());
    }

    const MapPolygon* MapDocument::findPolygon(std::int32_t id) const {
        const auto index = this->polygonIndex(id);
        return index < this->file.polygons.size() ? &this->file.polygons.at(index) : nullptr;
    }

    std::int32_t MapDocument::addPolygon(MapPolygon polygon) {
        Step step(*this);
        polygon.id = this->nextPolygonId++;
        this->touchPolygons(polygon.id);
        this->file.polygons.push_back(std::move(polygon));
        return this->file.polygons.back().id;
    }

    bool MapDocument::setPolygon(std::int32_t id, MapPolygon polygon) {
        const auto index = this->polygonIndex(id);
        if (index >= this->file.polygons.size()) {
            return false;
        }
        polygon.id = id;
        if (this->file.polygons.at(index) == polygon) {
            return false;
        }
        Step step(*this);
        this->touchPolygons(id);
        this->file.polygons.at(index) = std::move(polygon);
        return true;
    }

    bool MapDocument::removePolygon(std::int32_t id) {
        const auto index = this->polygonIndex(id);
        if (index >= this->file.polygons.size()) {
            return false;
        }
        Step step(*this);
        this->touchPolygons(id);
        this->file.polygons.erase(this->file.polygons.begin() + std::ptrdiff_t(index));
        return true;
    }

    bool MapDocument::polygonAdded(std::int32_t id) const {
        return std::none_of(this->polygonsAsRead.begin(), this->polygonsAsRead.end(), [id](const MapPolygon& polygon) {
            return polygon.id == id;
        });
    }

    bool MapDocument::polygonChanged(const MapPolygon& polygon) const {
        return std::none_of(this->polygonsAsRead.begin(), this->polygonsAsRead.end(), [&](const MapPolygon& read) {
            return read == polygon;
        });
    }

    std::uint16_t MapDocument::polygonsWriteVersion() const {
        // The map's version; Zero Hour's (K_TRIGGERS_VERSION_4, what WorldBuilder writes) for a new
        // chunk, and for a version 1 chunk once it holds a water area (version 1 has no water flag).
        if (this->file.polygonsVersion == 0) {
            return 4;
        }
        const bool water =
            std::any_of(this->file.polygons.begin(), this->file.polygons.end(), [](const MapPolygon& polygon) {
                return polygon.water;
            });
        if (this->file.polygonsVersion < 2 && water) {
            return 4;
        }
        return this->file.polygonsVersion;
    }

    std::string MapDocument::encodePolygons() const {
        // PolygonTrigger::WritePolygonTriggersDataChunk, in the layout its reader gives the chunk's
        // version: the layer name from version 4, the water flag from 2, the river from 3.
        const auto version = this->polygonsWriteVersion();
        std::string data;
        putU32(data, std::uint32_t(this->file.polygons.size()));
        for (const auto& polygon: this->file.polygons) {
            putAscii(data, polygon.name);
            if (version >= 4) {
                putAscii(data, polygon.layer);
            }
            putU32(data, std::uint32_t(polygon.id));
            if (version >= 2) {
                data.push_back(char(polygon.water ? 1 : 0));
            }
            if (version >= 3) {
                data.push_back(char(polygon.river ? 1 : 0));
                putU32(data, std::uint32_t(polygon.riverStart));
            }
            putU32(data, std::uint32_t(polygon.points.size()));
            for (const auto& point: polygon.points) {
                for (const auto coordinate: point) {
                    putU32(data, std::uint32_t(coordinate));
                }
            }
        }
        return data;
    }

    std::string MapDocument::encodeObject(const MapObject& object) {
        // Object version 3: x y z angle, flags, template name, properties.
        std::string data;
        putFloat(data, object.x);
        putFloat(data, object.y);
        putFloat(data, object.z);
        putFloat(data, object.angle);
        putU32(data, std::uint32_t(object.flags));
        putAscii(data, object.templateName);
        putU16(data, std::uint16_t(object.properties.size()));
        for (const auto& value: object.properties) {
            putU32(data, (this->nameId(value.key) << 8) | value.typeCode());
            std::visit(Overloaded{[&](bool flag) {
                                      data.push_back(char(flag ? 1 : 0));
                                  },
                                  [&](std::int32_t number) {
                                      putU32(data, std::uint32_t(number));
                                  },
                                  [&](float number) {
                                      putFloat(data, number);
                                  },
                                  [&](const AsciiText& text) {
                                      putAscii(data, text.text);
                                  },
                                  [&](const UnicodeText& text) {
                                      putUnicode(data, text.text);
                                  }},
                       value.data);
        }
        std::string chunk;
        chunk.reserve(DataChunkReader::headerBytes + data.size());
        putU32(chunk, this->nameId("Object"));
        putU16(chunk, 3);
        putU32(chunk, std::uint32_t(data.size()));
        chunk += data;
        return chunk;
    }

    std::string MapDocument::uniqueId(const std::string& name) {
        return name + " " + std::to_string(this->nextUniqueNumber++);
    }

    std::int64_t MapDocument::add(MapObject object) {
        Step step(*this);
        if (this->file.objectsVersion == 0) {
            this->nameId("ObjectsList");
        }
        Object entry;
        entry.id = this->nextId++;
        entry.object = std::move(object);
        entry.object.chunk = this->entries.size();
        entry.chunk = this->encodeObject(entry.object);
        entry.removed = true;  // the state before this edit
        const auto id = entry.id;
        this->entries.push_back(std::move(entry));
        this->touch(this->entries.size() - 1).removed = false;
        return id;
    }

    std::int64_t MapDocument::place(const std::string& templateName,
                                    float x,
                                    float y,
                                    float angle,
                                    const std::string& team,
                                    std::int32_t flags,
                                    float z,
                                    const Dict* properties) {
        MapObject object;
        object.x = x;
        object.y = y;
        object.z = isPlausibleObjectHeight(z) ? z : 0;
        object.angle = normalizeAngle(angle);
        object.flags = flags;
        object.templateName = templateName;
        if (properties) {
            object.properties = *properties;
        } else {
            // MapObject's defaults, the owner and a uniqueID like WorldBuilder's.
            object.properties = defaultProperties();
            object.properties.push_back(ascii("originalOwner", team));
        }
        setValue(object.properties, ascii("uniqueID", this->uniqueId(templateName)));
        return this->add(std::move(object));
    }

    std::int64_t MapDocument::placeWaypoint(float x, float y) {
        // WaypointTool: the next waypointID, "Waypoint <n>" made unique.
        auto number = this->nextWaypointId;
        const auto taken = [&](const std::string& name) {
            return std::any_of(this->entries.begin(), this->entries.end(), [&](const Object& entry) {
                const auto* value = findDictValue(entry.object.properties, "waypointName");
                return !entry.removed && value && value->text() == name;
            });
        };
        while (taken("Waypoint " + std::to_string(number))) {
            ++number;
        }
        return this->placeNamedWaypoint(x, y, "Waypoint " + std::to_string(number));
    }

    std::int64_t MapDocument::placeNamedWaypoint(float x, float y, std::string_view name) {
        // WaypointTool: the next waypointID, the neutral team.
        const auto waypoint = this->nextWaypointId++;
        MapObject object;
        object.x = x;
        object.y = y;
        object.templateName = waypointTemplate;
        object.properties = defaultProperties();
        object.properties.push_back(integer("waypointID", waypoint));
        object.properties.push_back(ascii("waypointName", std::string(name)));
        object.properties.push_back(ascii("originalOwner", "team"));
        object.properties.push_back(
            ascii("uniqueID", this->uniqueId(std::string(name))));  // verifyValidUniqueID names waypoints so
        return this->add(std::move(object));
    }

    std::int64_t MapDocument::startWaypoint(int start) const {
        for (const auto& entry: this->entries) {
            if (entry.id != 0 && !entry.removed && startPositionOf(entry.object) == start) {
                return entry.id;
            }
        }
        return 0;
    }

    int MapDocument::startPositions() const {
        unsigned found = 0;  // bit n - 1: a "Player_<n>_Start" waypoint
        for (const auto& entry: this->entries) {
            if (entry.id == 0 || entry.removed) {
                continue;
            }
            if (const int start = startPositionOf(entry.object)) {
                found |= 1u << (start - 1);
            }
        }
        int positions = 0;
        while (positions < maxSlots && (found & (1u << positions))) {
            ++positions;
        }
        return positions;
    }

    std::int64_t MapDocument::placeRoad(const std::string& roadType,
                                        bool bridge,
                                        float x0,
                                        float y0,
                                        float x1,
                                        float y1,
                                        std::int32_t cornerFlags) {
        // RoadTool: two objects of the road type, one after the other in the list (the engine pairs
        // them that way), on the ground, angle 0, owned by the neutral team.
        Step step(*this);
        const auto point = [&](float x, float y, std::int32_t flag) {
            MapObject object;
            object.x = x;
            object.y = y;
            object.templateName = roadType;
            object.flags = flag | (bridge ? 0 : cornerFlags & (mapObjectRoadCornerAngled | mapObjectRoadCornerTight));
            object.properties = defaultProperties();
            object.properties.push_back(ascii("originalOwner", "team"));
            object.properties.push_back(ascii("uniqueID", this->uniqueId(roadType)));
            return this->add(std::move(object));
        };
        const auto first = point(x0, y0, bridge ? mapObjectBridgePoint1 : mapObjectRoadPoint1);
        point(x1, y1, bridge ? mapObjectBridgePoint2 : mapObjectRoadPoint2);
        return first;
    }

    void MapDocument::setTransform(Object& entry, float x, float y, float angle) {
        entry.object.x = x;
        entry.object.y = y;
        entry.object.angle = angle;
        // Every Object version starts with x, y, z, angle (floats) after the chunk header.
        const auto at = DataChunkReader::headerBytes;
        if (entry.chunk.size() >= at + 16) {
            std::memcpy(&entry.chunk[at], &x, 4);
            std::memcpy(&entry.chunk[at + 4], &y, 4);
            std::memcpy(&entry.chunk[at + 12], &angle, 4);
        }
    }

    bool MapDocument::move(std::int64_t id, float x, float y) {
        const auto index = this->indexOf(id);
        if (!this->find(id) || !std::isfinite(x) || !std::isfinite(y)) {
            return false;
        }
        Step step(*this);
        auto& entry = this->touch(index);
        this->setTransform(entry, x, y, entry.object.angle);
        return true;
    }

    bool MapDocument::rotate(std::int64_t id, float angle) {
        const auto index = this->indexOf(id);
        if (!this->find(id)) {
            return false;
        }
        Step step(*this);
        auto& entry = this->touch(index);
        this->setTransform(entry, entry.object.x, entry.object.y, normalizeAngle(angle));
        return true;
    }

    bool MapDocument::setHeight(std::int64_t id, float z) {
        const auto index = this->indexOf(id);
        if (!this->find(id) || !std::isfinite(z) || !isPlausibleObjectHeight(z)) {
            return false;
        }
        Step step(*this);
        auto& entry = this->touch(index);
        entry.object.z = z;
        const auto at = DataChunkReader::headerBytes;
        if (chunkVersion(entry.chunk) == 3 && entry.chunk.size() >= at + 16) {
            std::memcpy(&entry.chunk[at + 8], &z, 4);
        } else {
            entry.chunk = this->encodeObject(entry.object);  // older versions have no height the engine reads
        }
        return true;
    }

    bool MapDocument::setProperty(std::int64_t id, const DictValue& value) {
        const auto index = this->indexOf(id);
        if (!this->find(id) || value.key.empty()) {
            return false;
        }
        const auto* existing = findDictValue(this->entries[index].object.properties, value.key);
        if (existing && existing->data == value.data) {
            return true;  // as it is: the bytes stay
        }
        Step step(*this);
        auto& entry = this->touch(index);
        setValue(entry.object.properties, value);
        entry.chunk = this->encodeObject(entry.object);
        return true;
    }

    bool MapDocument::removeProperty(std::int64_t id, const std::string& key) {
        const auto index = this->indexOf(id);
        if (!this->find(id) || !findDictValue(this->entries[index].object.properties, key)) {
            return false;
        }
        Step step(*this);
        auto& entry = this->touch(index);
        std::erase_if(entry.object.properties, [&](const DictValue& value) {
            return value.key == key;
        });
        entry.chunk = this->encodeObject(entry.object);
        return true;
    }

    bool MapDocument::remove(std::int64_t id) {
        const auto index = this->indexOf(id);
        if (!this->find(id)) {
            return false;
        }
        Step step(*this);
        if (const auto waypoint = this->waypointId(id); waypoint != 0) {
            const bool linked =
                std::any_of(this->waypointLinks.begin(), this->waypointLinks.end(), [&](const Link& link) {
                    return link[0] == waypoint || link[1] == waypoint;
                });
            if (linked) {
                this->touchLinks();
                std::erase_if(this->waypointLinks, [&](const Link& link) {
                    return link[0] == waypoint || link[1] == waypoint;
                });
            }
        }
        // A road or bridge point goes with the other end of its segment.
        if (const auto partner = this->roadPartner(id); partner != 0) {
            this->touch(this->indexOf(partner)).removed = true;
        }
        this->touch(index).removed = true;
        return true;
    }

    bool MapDocument::toggleLink(std::int64_t from, std::int64_t to) {
        const auto a = this->waypointId(from), b = this->waypointId(to);
        if (a == 0 || b == 0 || a == b) {
            return false;
        }
        Step step(*this);
        this->touchLinks();
        const auto at = std::find(this->waypointLinks.begin(), this->waypointLinks.end(), Link{a, b});
        if (at != this->waypointLinks.end()) {
            this->waypointLinks.erase(at);
        } else {
            this->waypointLinks.push_back(Link{a, b});
        }
        return true;
    }

    void MapDocument::recordLayer(LayerFiles before, LayerFiles after, const std::string& what) {
        if (before == after) {
            return;
        }
        Step step(*this);
        if (!this->open.layer) {
            this->open.layer = LayerChange{std::move(before), {}, what};
        }
        this->open.layer->after = std::move(after);
        if (!what.empty()) {
            this->open.layer->what = what;
        }
    }

    void MapDocument::pointAtLayer(const Edit& edit, bool forward) {
        this->lastLayerFiles = edit.layer ? (forward ? &edit.layer->after : &edit.layer->before) : nullptr;
        this->lastLayerLabel = edit.layer ? edit.layer->what : std::string();
    }

    void MapDocument::record(Edit edit) {
        if (this->done.size() < this->savedAt) {
            this->savedAtValid = false;  // the saved state can no longer be reached by redo
        }
        this->done.push_back(std::move(edit));
        this->undone.clear();
    }

    void MapDocument::apply(const Edit& edit, bool forward) {
        this->changed.clear();
        for (const auto& change: edit.changes) {
            this->entries[change.index] = forward ? change.after : change.before;
            this->changed.push_back(this->entries[change.index].id);
        }
        if (edit.links) {
            this->waypointLinks = forward ? edit.linksAfter : edit.linksBefore;
        }
        if (edit.polygons) {
            this->file.polygons = forward ? edit.polygonsAfter : edit.polygonsBefore;
        }
        if (edit.worldInfo) {
            this->file.worldInfo = forward ? edit.worldInfoAfter : edit.worldInfoBefore;
        }
        if (edit.sidesList) {
            this->sidesList = forward ? edit.sidesListAfter : edit.sidesListBefore;
            this->readSidesList(this->sidesList);  // it was read once already: it reads again
        }
        if (edit.terrain) {
            const TerrainBlockCopier terrainBlockCopier;
            for (const auto& terrainBlock: forward ? edit.terrain->after : edit.terrain->before) {
                terrainBlockCopier.restore(this->file.terrain, terrainBlock);
                const auto size = TerrainBlockCopier::blockSize;
                this->markTerrain(TerrainRectangle{terrainBlock.blockX * size,
                                                   terrainBlock.blockY * size,
                                                   (terrainBlock.blockX + 1) * size,
                                                   (terrainBlock.blockY + 1) * size});
            }
            if (edit.terrain->tablesBefore) {
                // Only the texture classes change how cells look (the atlas); other table changes come with
                // the cells that use them, which are in the blocks.
                if (edit.terrain->tablesBefore->textureClasses != edit.terrain->tablesAfter->textureClasses) {
                    this->markTerrain(TerrainRectangle{0, 0, this->file.terrain.width, this->file.terrain.height});
                }
                terrainBlockCopier.restoreTables(this->file.terrain,
                                                 forward ? *edit.terrain->tablesAfter : *edit.terrain->tablesBefore);
            }
        }
        this->changedTerrain = edit.terrain.has_value();
        this->changedWorldInfo = edit.worldInfo;
        this->changedSidesList = edit.sidesList;
        this->changedLinks = edit.links;
        this->changedPolygons = edit.polygons;
        this->changedPolygon = edit.polygons && this->findPolygon(edit.polygon) ? edit.polygon : 0;
        ++this->editRevision;
    }

    bool MapDocument::undo() {
        if (this->done.empty() || this->depth > 0) {
            return false;
        }
        auto edit = std::move(this->done.back());
        this->done.pop_back();
        this->apply(edit, false);
        this->undone.push_back(std::move(edit));
        this->pointAtLayer(this->undone.back(), false);
        return true;
    }

    bool MapDocument::redo() {
        if (this->undone.empty() || this->depth > 0) {
            return false;
        }
        auto edit = std::move(this->undone.back());
        this->undone.pop_back();
        this->apply(edit, true);
        this->done.push_back(std::move(edit));
        this->pointAtLayer(this->done.back(), true);
        return true;
    }

    void MapDocument::markSaved() {
        this->savedAt = this->done.size();
        this->savedAtValid = true;
    }

    std::string MapDocument::save() const {
        return this->save(this->file.terrain);
    }

    std::string MapDocument::save(const MapTerrain& savedTerrain) const {
        const auto& data = this->file.data;
        std::string out;
        out.reserve(data.size() + 4096);
        const bool linksChanged = this->waypointLinks != this->file.waypointLinks;
        const bool polygonsChanged = this->file.polygons != this->polygonsAsRead;
        const bool worldInfoChanged = this->file.worldInfo != this->worldInfoAsRead;
        const bool sidesListChanged = this->sidesList != this->sidesListAsRead;
        const bool terrainChanged = this->terrainEdited();
        const auto has = [&](const char* name) {
            return std::any_of(this->file.chunks.begin(), this->file.chunks.end(), [&](const MapChunkSpan& chunk) {
                return chunk.name == name;
            });
        };
        const bool anyShown = std::any_of(this->entries.begin(), this->entries.end(), [](const Object& entry) {
            return !entry.removed;
        });
        // Table of contents: as it was, plus the added names the file uses now (an undone
        // placement leaves the file as it was).
        std::vector<std::string> used;
        for (const auto& name: this->addedNames) {
            bool needed = (name == "ObjectsList" && anyShown && !has("ObjectsList")) ||
                          (name == "WaypointsList" && linksChanged && !has("WaypointsList")) ||
                          (name == "PolygonTriggers" && polygonsChanged && !has("PolygonTriggers")) ||
                          (worldInfoChanged && findDictValue(this->file.worldInfo, name) != nullptr) ||
                          (sidesListChanged && this->sidesListNames.count(name) != 0);
            for (std::size_t i = this->file.objectChunks.size(); i < this->entries.size() && !needed; ++i) {
                needed = !this->entries[i].removed && name == "Object";
            }
            for (const auto& entry: this->entries) {
                if (needed) {
                    break;
                }
                // Original objects with names that are not in the table: only through edits.
                needed = !entry.removed && findDictValue(entry.object.properties, name) != nullptr;
            }
            if (needed) {
                used.push_back(name);
            }
        }
        if (used.empty()) {
            out.append(data, 0, this->file.tableEnd);
        } else {
            std::int32_t count = 0;
            std::memcpy(&count, data.data() + 4, 4);
            out.append("CkMp");
            putU32(out, std::uint32_t(count) + std::uint32_t(used.size()));
            out.append(data, 8, this->file.tableEnd - 8);
            for (const auto& name: used) {
                for (const auto& [id, known]: this->file.names) {
                    if (known == name) {
                        out.push_back(char(name.size()));
                        out.append(name);
                        putU32(out, id);
                        break;
                    }
                }
            }
        }
        const auto idOf = [&](const char* name) {
            for (const auto& [id, known]: this->file.names) {
                if (known == name) {
                    return id;
                }
            }
            return 0u;
        };

        // ObjectsList: the children kept, then the placed objects; bytes after the last child of
        // the original (none in the shipped maps) stay.
        // Written straight into `out`: the size in the header is counted first.
        const auto writeObjects = [&](std::uint32_t nameId, std::uint16_t version, std::string_view tail) {
            std::size_t size = tail.size();
            for (const auto& entry: this->entries) {
                if (!entry.removed) {
                    size += entry.chunk.size();
                }
            }
            putU32(out, nameId);
            putU16(out, version);
            putU32(out, std::uint32_t(size));
            for (const auto& entry: this->entries) {
                if (!entry.removed) {
                    out += entry.chunk;
                }
            }
            out += tail;
        };
        const auto writeLinks = [&](std::uint32_t nameId, std::uint16_t version) {
            putU32(out, nameId);
            putU16(out, version);
            putU32(out, std::uint32_t(4 + 8 * this->waypointLinks.size()));
            putU32(out, std::uint32_t(this->waypointLinks.size()));
            for (const auto& link: this->waypointLinks) {
                putU32(out, std::uint32_t(link[0]));
                putU32(out, std::uint32_t(link[1]));
            }
        };
        const auto writePolygons = [&](std::uint32_t nameId, std::uint16_t version) {
            const auto polygons = this->encodePolygons();
            putU32(out, nameId);
            putU16(out, version);
            putU32(out, std::uint32_t(polygons.size()));
            out += polygons;
        };
        const auto writeWorldInfo = [&](std::uint32_t nameId, std::uint16_t version) {
            const auto worldInfo = this->encodeWorldInfo();
            putU32(out, nameId);
            putU16(out, version);
            putU32(out, std::uint32_t(worldInfo.size()));
            out += worldInfo;
        };
        const TerrainEncoder terrainEncoder;
        const auto writeChunk = [&](std::uint32_t nameId, std::uint16_t version, const std::string& chunkData) {
            putU32(out, nameId);
            putU16(out, version);
            putU32(out, std::uint32_t(chunkData.size()));
            out += chunkData;
        };
        std::size_t at = this->file.tableEnd;
        bool wroteHeightMapData = false;
        bool wroteBlendTileData = false;
        bool wroteWorldInfo = false;
        bool wroteSidesList = false;
        bool wroteObjects = false;
        bool wroteLinks = false;
        bool wrotePolygons = false;
        for (const auto& chunk: this->file.chunks) {
            out.append(data, at, chunk.header - at);  // nothing, unless the file has gaps
            std::uint32_t nameId = 0;
            std::memcpy(&nameId, data.data() + chunk.header, 4);
            if (chunk.name == "ObjectsList" && !wroteObjects) {
                const auto childrenEnd = this->file.objectChunks.empty() ? chunk.header + DataChunkReader::headerBytes
                                                                         : this->file.objectChunks.back().end;
                writeObjects(nameId,
                             chunk.version,
                             std::string_view(data).substr(childrenEnd, chunk.end - childrenEnd));
                wroteObjects = true;
            } else if (chunk.name == "WaypointsList" && linksChanged && !wroteLinks) {
                writeLinks(nameId, chunk.version);
                wroteLinks = true;
            } else if (chunk.name == "PolygonTriggers" && polygonsChanged && !wrotePolygons) {
                writePolygons(nameId, this->polygonsWriteVersion());
                wrotePolygons = true;
            } else if (chunk.name == "SidesList" && sidesListChanged && !wroteSidesList) {
                writeChunk(nameId, chunk.version, this->sidesList);
                wroteSidesList = true;
            } else if (chunk.name == "WorldInfo" && worldInfoChanged && !wroteWorldInfo) {
                writeWorldInfo(nameId, chunk.version);
                wroteWorldInfo = true;
            } else if (chunk.name == "HeightMapData" && terrainChanged && !wroteHeightMapData) {
                // WorldBuilder's versions (TerrainEncoder), whatever version the map had.
                writeChunk(nameId, TerrainEncoder::heightMapVersion, terrainEncoder.encodeHeightMapData(savedTerrain));
                wroteHeightMapData = true;
            } else if (chunk.name == "BlendTileData" && terrainChanged && !wroteBlendTileData &&
                       savedTerrain.blendTileVersion != 0) {
                writeChunk(nameId, TerrainEncoder::blendTileVersion, terrainEncoder.encodeBlendTileData(savedTerrain));
                wroteBlendTileData = true;
            } else {
                out.append(data, chunk.header, chunk.end - chunk.header);
            }
            at = chunk.end;
        }
        out.append(data, at, data.size() - at);
        if (!wroteObjects && anyShown) {
            // The map had no ObjectsList: one at the end, after SidesList as the engine needs
            // (add() put its name in the table).
            writeObjects(idOf("ObjectsList"), 3, {});
        }
        if (linksChanged && !has("WaypointsList")) {
            writeLinks(idOf("WaypointsList"), 1);  // K_WAYPOINTS_VERSION_1, last like WorldBuilder writes it
        }
        if (polygonsChanged && !has("PolygonTriggers")) {
            writePolygons(idOf("PolygonTriggers"), this->polygonsWriteVersion());  // K_TRIGGERS_VERSION_4
        }
        return out;
    }
}
