// The open map's polygon triggers in the store (map_polygons, map_polygon_points, the water areas of
// map_water, their "?" help in polygon_trigger_terms): written when the map opens and after every
// edit, undo or redo that changed them. The edits themselves are the map editor's (MapEditor,
// PolygonTriggerEditor).
#include "editor_core.h"

#include "polygons/polygon_trigger_help.h"

#include <algorithm>
#include <cstring>

namespace end_editor {

    namespace {
        template<class T>
        std::vector<char> toBytes(const std::vector<T>& values) {
            std::vector<char> bytes(values.size() * sizeof(T));
            if (!values.empty()) {
                std::memcpy(bytes.data(), values.data(), bytes.size());
            }
            return bytes;
        }

        std::string kindOf(const MapPolygon& polygon) {
            if (!polygon.water) {
                return "area";
            }
            return polygon.river ? "river" : "water";
        }
    }

    void EditorCore::writePolygonTerms() {
        this->storage->remove_all<PolygonTriggerTermRow>();
        for (auto& term: PolygonTriggerHelp().terms()) {
            this->storage->insert(
                PolygonTriggerTermRow{0, std::move(term.term), std::move(term.title), std::move(term.help)});
        }
    }

    void EditorCore::publishPolygons(bool water) {
        this->storage->remove_all<MapPolygonRow>();
        this->storage->remove_all<MapPolygonPointRow>();
        if (water) {
            this->storage->remove_all<MapWaterRow>();
        }
        if (!this->document) {
            return;
        }
        const auto& polygons = this->document->map().polygons;
        int position = 0;
        for (const auto& polygon: polygons) {
            MapPolygonRow row;
            row.triggerId = polygon.id;
            row.position = position++;
            row.name = polygon.name;
            row.layer = polygon.layer;
            row.kind = kindOf(polygon);
            row.water = polygon.water;
            row.river = polygon.river;
            row.riverStart = polygon.riverStart;
            row.pointCount = int(polygon.points.size());
            row.added = this->document->polygonAdded(polygon.id);
            row.changed = row.added || this->document->polygonChanged(polygon);
            if (!polygon.points.empty()) {
                row.x0 = row.x1 = polygon.points.front()[0];
                row.y0 = row.y1 = polygon.points.front()[1];
            }
            std::vector<std::array<float, 2>> outline;
            outline.reserve(polygon.points.size());
            for (const auto& point: polygon.points) {
                outline.push_back({float(point[0]), float(point[1])});
            }
            row.indices = toBytes(triangulatePolygon(outline));
            int pointPosition = 0;
            for (const auto& point: polygon.points) {
                row.x0 = std::min(row.x0, double(point[0]));
                row.y0 = std::min(row.y0, double(point[1]));
                row.x1 = std::max(row.x1, double(point[0]));
                row.y1 = std::max(row.y1, double(point[1]));
                this->storage->insert(MapPolygonPointRow{0, polygon.id, pointPosition++, point[0], point[1], point[2]});
            }
            this->storage->insert(row);
            if (water) {
                if (const auto area = waterAreaOf(polygon)) {
                    this->storage->insert(MapWaterRow{0,
                                                      area->name,
                                                      area->river,
                                                      area->height,
                                                      toBytes(area->vertices),
                                                      toBytes(area->indices)});
                }
            }
        }
        using namespace sqlite_orm;
        this->storage->update_all(set(c(&MapRow::polygonRevision) = ++this->revision,
                                      c(&MapRow::polygonCount) = int(polygons.size()),
                                      c(&MapRow::lastPolygon) = std::int64_t(this->document->lastPolygonId())),
                                  where(c(&MapRow::id) == 1));
    }

    void EditorCore::publishPolygonDraft() {
        const auto& draft = this->editor.state().polygonTriggerState.draft;
        if (draft == this->publishedDraft) {
            return;
        }
        this->storage->remove_all<MapPolygonDraftRow>();
        for (const auto& point: draft) {
            this->storage->insert(MapPolygonDraftRow{0, point.x, point.y});
        }
        this->publishedDraft = draft;
    }
}
