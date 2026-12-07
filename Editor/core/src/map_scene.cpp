#include "map_scene.h"

#include "map_document.h"
#include "terrain_atlas_builder.h"
#include "terrain_chunk_builder.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace end_editor {

    namespace {
        std::string lower(std::string text) {
            for (auto& c: text) {
                if (c >= 'A' && c <= 'Z') {
                    c = char(c - 'A' + 'a');
                }
            }
            return text;
        }

        class TerrainBuilder {
          public:
            TerrainBuilder(const MapFile& map, const GameFiles& files, MapScene& scene) :
                map(map), files(files), scene(scene) {}

            void buildAtlas() {
                auto terrainAtlas = TerrainAtlasBuilder().build(this->map.terrain, this->files);
                this->scene.atlas = std::move(terrainAtlas.atlas);
                this->scene.atlasLayout = std::move(terrainAtlas.atlasLayout);
                this->scene.tileColors = std::move(terrainAtlas.tileColors);
                for (auto& warning: terrainAtlas.warnings) {
                    this->scene.warnings.push_back(std::move(warning));
                }
            }

            void buildChunks() {
                const TerrainChunkBuilder terrainChunkBuilder;
                const int cellsX = this->map.terrain.width - 1, cellsY = this->map.terrain.height - 1;
                int missingTiles = 0;
                for (int y0 = 0; y0 < cellsY; y0 += terrainChunkCells) {
                    for (int x0 = 0; x0 < cellsX; x0 += terrainChunkCells) {
                        this->scene.chunks.push_back(terrainChunkBuilder.build(this->map.terrain,
                                                                               this->scene.atlasLayout,
                                                                               x0,
                                                                               y0,
                                                                               missingTiles));
                    }
                }
                if (missingTiles > 0) {
                    this->scene.warnings.push_back(std::to_string(missingTiles) +
                                                   " cells use tiles of no texture class");
                }
            }

          private:
            const MapFile& map;
            const GameFiles& files;
            MapScene& scene;
        };

        float cross(const std::array<float, 2>& o, const std::array<float, 2>& a, const std::array<float, 2>& b) {
            return (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0]);
        }

        // Player color (0xRRGGBB) of the side that owns `team`; a start position's team that no side
        // owns, its start position's color; white when none.
        std::uint32_t ownerColor(const MapFile& map, const std::string& team) {
            if (team.empty()) {
                return 0xFFFFFF;
            }
            std::string owner;
            bool found = false;
            for (const auto& dict: map.teams) {
                const auto* name = findDictValue(dict, "teamName");
                const auto* teamOwner = findDictValue(dict, "teamOwner");
                if (name && teamOwner && name->text() == team) {
                    owner = teamOwner->text();
                    found = true;
                    break;
                }
            }
            if (!found) {
                return startPositionColor(startPositionOfTeam(team));
            }
            for (const auto& side: map.sides) {
                const auto* name = findDictValue(side.player, "playerName");
                const auto* color = findDictValue(side.player, "playerColor");
                if (name && color && name->text() == owner && color->integer()) {
                    return std::uint32_t(*color->integer()) & 0xFFFFFF;
                }
            }
            return 0xFFFFFF;
        }
    }

    std::vector<std::uint32_t> triangulatePolygon(const std::vector<std::array<float, 2>>& points) {
        std::vector<std::uint32_t> result;
        if (points.size() < 3) {
            return result;
        }
        float area = 0;
        for (std::size_t i = 0; i < points.size(); ++i) {
            const auto& a = points[i];
            const auto& b = points[(i + 1) % points.size()];
            area += a[0] * b[1] - b[0] * a[1];
        }
        std::vector<std::uint32_t> left(points.size());
        for (std::size_t i = 0; i < left.size(); ++i) {
            left[i] = std::uint32_t(area >= 0 ? i : left.size() - 1 - i);  // counter-clockwise
        }
        const auto inside = [&](const auto& p, const auto& a, const auto& b, const auto& c) {
            return cross(a, b, p) >= 0 && cross(b, c, p) >= 0 && cross(c, a, p) >= 0;
        };
        std::size_t guard = 0;
        std::size_t i = 0;
        while (left.size() > 3 && guard < left.size() * 2) {
            const auto n = left.size();
            const auto ia = left[(i + n - 1) % n], ib = left[i % n], ic = left[(i + 1) % n];
            const auto &a = points[ia], &b = points[ib], &c = points[ic];
            bool ear = cross(a, b, c) > 0;
            for (std::size_t k = 0; ear && k < n; ++k) {
                const auto ip = left[k];
                if (ip != ia && ip != ib && ip != ic && inside(points[ip], a, b, c)) {
                    ear = false;
                }
            }
            if (ear) {
                result.insert(result.end(), {ia, ib, ic});
                left.erase(left.begin() + std::ptrdiff_t(i % n));
                guard = 0;
                if (i >= left.size()) {
                    i = 0;
                }
            } else {
                i = (i + 1) % n;
                ++guard;
            }
        }
        // Three left, or an outline that cannot be clipped: close it with a fan.
        for (std::size_t k = 1; k + 1 < left.size(); ++k) {
            result.insert(result.end(), {left[0], left[k], left[k + 1]});
        }
        return result;
    }

    end_model::Image shrinkImage(end_model::Image image, std::uint32_t maxSize) {
        while ((image.width > maxSize || image.height > maxSize) && image.width >= 2 && image.height >= 2) {
            end_model::Image half;
            half.width = image.width / 2;
            half.height = image.height / 2;
            half.rgba.resize(std::size_t(half.width) * half.height * 4);
            for (std::uint32_t y = 0; y < half.height; ++y) {
                for (std::uint32_t x = 0; x < half.width; ++x) {
                    for (int c = 0; c < 4; ++c) {
                        const auto at = [&](std::uint32_t sx, std::uint32_t sy) {
                            return unsigned(image.rgba[(std::size_t(sy) * image.width + sx) * 4 + std::size_t(c)]);
                        };
                        const unsigned sum =
                            at(2 * x, 2 * y) + at(2 * x + 1, 2 * y) + at(2 * x, 2 * y + 1) + at(2 * x + 1, 2 * y + 1);
                        half.rgba[(std::size_t(y) * half.width + x) * 4 + std::size_t(c)] = std::uint8_t((sum + 2) / 4);
                    }
                }
            }
            image = std::move(half);
        }
        return image;
    }

    bool readGameTexture(const GameFiles& files,
                         const std::string& folder,
                         const std::string& name,
                         end_model::Image& out,
                         std::string& error) {
        const auto file = lower(name);
        const auto dot = file.rfind('.');
        const auto stem = folder + (dot == std::string::npos ? file : file.substr(0, dot));
        for (const auto* extension: {".dds", ".tga"}) {
            std::string bytes;
            if (!files.read(stem + extension, bytes)) {
                continue;
            }
            const bool ok = std::string_view(extension) == ".dds" ? end_model::decodeDds(bytes, out, error)
                                                                  : end_model::decodeTga(bytes, out, error);
            if (ok) {
                return true;
            }
            error = name + ": " + error;
            return false;
        }
        error = name + " not found";
        return false;
    }

    PlacedObject resolveObject(const MapFile& map, const MapObject& object, const ObjectLookup& findObject) {
        PlacedObject placed;
        placed.templateName = object.templateName;
        placed.x = object.x;
        placed.y = object.y;
        placed.z = groundHeight(map, object.x, object.y) + object.z;
        placed.angle = object.angle;
        placed.flags = object.flags;
        if (const auto* owner = findDictValue(object.properties, "originalOwner")) {
            placed.owner = owner->text();
        }
        placed.color = ownerColor(map, placed.owner);
        const auto* info = findObject ? findObject(object.templateName) : nullptr;
        if (object.flags & mapObjectRoadFlags) {
            placed.kind = "road";
        } else if (object.flags & mapObjectBridgeFlags) {
            placed.kind = "bridge";
        } else if (findDictValue(object.properties, "waypointID")) {
            placed.kind = "waypoint";
            placed.start = startPositionOf(object);
            if (placed.start != 0) {
                placed.color = startPositionColor(placed.start);
            }
        } else if (info && !info->model.empty()) {
            placed.kind = "model";
            placed.model = info->model;
            placed.muzzleFlashes = info->muzzleFlashes;
            placed.hiddenSubObjects = info->hiddenSubObjects;
            placed.modelOffset = info->modelOffset;
            placed.pieces = info->pieces;
        } else {
            placed.kind = "marker";
        }
        return placed;
    }

    MapScene buildMapScene(const MapFile& map, const GameFiles& files) {
        MapScene scene;
        TerrainBuilder terrain(map, files, scene);
        terrain.buildAtlas();
        terrain.buildChunks();

        if (!map.terrain.boundaries.empty()) {
            scene.playable = {0,
                              0,
                              float(map.terrain.boundaries[0].x) * mapXYFactor,
                              float(map.terrain.boundaries[0].y) * mapXYFactor};
        }

        // Water.
        std::string text;
        if (files.read("data/ini/water.ini", text)) {
            scene.waterLook = parseWaterLook(text, map.lighting.timeOfDay);
        }
        std::string error;
        for (const auto* name: {&scene.waterLook.standingTexture, &scene.waterLook.texture}) {
            if (!name->empty() && readGameTexture(files, "art/textures/", *name, scene.waterTexture, error)) {
                scene.waterTexture = shrinkImage(std::move(scene.waterTexture), 512);
                break;
            }
        }
        for (const auto& polygon: map.polygons) {
            if (auto area = waterAreaOf(polygon)) {
                scene.water.push_back(std::move(*area));
            }
        }
        return scene;
    }

    std::optional<WaterArea> waterAreaOf(const MapPolygon& polygon) {
        if (!polygon.water || polygon.points.size() < 3) {
            return std::nullopt;
        }
        WaterArea area;
        area.name = polygon.name;
        area.river = polygon.river;
        area.height = float(polygon.points.front()[2]);
        std::vector<std::array<float, 2>> outline;
        outline.reserve(polygon.points.size());
        area.vertices.reserve(polygon.points.size() * 3);
        for (const auto& point: polygon.points) {
            outline.push_back({float(point[0]), float(point[1])});
            area.vertices.insert(area.vertices.end(),
                                 {float(point[0]), float(point[1]), polygon.river ? float(point[2]) : area.height});
        }
        area.indices = triangulatePolygon(outline);
        return area;
    }
}
