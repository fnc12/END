/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapCellReport.h"

#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/PolygonTrigger.h"
#include "GameLogic/TerrainLogic.h"

#include <cstdlib>
#include <format>
#include <iostream>

std::string_view TestMapCellReport::cellTypeName(PathfindCell::CellType cellType) const {
    switch (cellType) {
        case PathfindCell::CELL_CLEAR:
            return "clear";
        case PathfindCell::CELL_WATER:
            return "water";
        case PathfindCell::CELL_CLIFF:
            return "cliff";
        case PathfindCell::CELL_RUBBLE:
            return "rubble";
        case PathfindCell::CELL_OBSTACLE:
            return "obstacle";
        case PathfindCell::CELL_BRIDGE_IMPASSABLE:
            return "bridge_impassable";
        case PathfindCell::CELL_IMPASSABLE:
            return "impassable";
    }
    return "unknown";
}

void TestMapCellReport::printCell(Real x, Real y) const {
    Pathfinder* pathfinder = TheAI ? TheAI->pathfinder() : nullptr;
    if (pathfinder == nullptr || TheTerrainLogic == nullptr) {
        std::cerr << std::format("TEST_MAP cell x={:.1f} y={:.1f} type=none\n", x, y);
        return;
    }
    Coord3D position;
    position.set(x, y, 0.0f);
    ICoord2D cellIndex;
    cellIndex.x = 0;
    cellIndex.y = 0;
    pathfinder->worldToCell(&position, &cellIndex);
    PathfindCell* cell = pathfinder->getCell(LAYER_GROUND, &position);
    Real waterZ = 0.0f;
    Real groundZ = 0.0f;
    const Bool underwater = TheTerrainLogic->isUnderwater(x, y, &waterZ, &groundZ);
    const WaterHandle* waterHandle = TheTerrainLogic->getWaterHandle(x, y);
    std::string_view waterName = "-";
    if (waterHandle != nullptr && waterHandle->m_polygon != nullptr) {
        waterName = waterHandle->m_polygon->getTriggerName().str();
    }
    if (cell == nullptr) {
        std::cerr << std::format(
            "TEST_MAP cell x={:.1f} y={:.1f} type=outside ground_z={:.3f} water='{}' water_z={:.3f} underwater={}\n",
            x,
            y,
            groundZ,
            waterName.data(),
            waterZ,
            underwater ? "yes" : "no");
        return;
    }
    const Bool ground = pathfinder->validMovementPosition(FALSE, LOCOMOTORSURFACE_GROUND, cell);
    const Bool water = pathfinder->validMovementPosition(FALSE, LOCOMOTORSURFACE_WATER, cell);
    std::cerr << std::format(
        "TEST_MAP cell x={:.1f} y={:.1f} cell={:d},{:d} type={} ground_z={:.3f} water='{}' water_z={:.3f} underwater={}"
        " ground_locomotor={} water_locomotor={}\n",
        x,
        y,
        cellIndex.x,
        cellIndex.y,
        this->cellTypeName(cell->getType()).data(),
        groundZ,
        waterName.data(),
        waterZ,
        underwater ? "yes" : "no",
        ground ? "yes" : "no",
        water ? "yes" : "no");
}

std::optional<Coord2D> TestMapCellReport::parsePoint(const std::string& point) const {
    char* end = nullptr;
    const Real x = std::strtof(point.c_str(), &end);
    if (end == point.c_str() || *end != ',') {
        return std::nullopt;
    }
    const char* rest = end + 1;
    const Real y = std::strtof(rest, &end);
    if (end == rest || *end != '\0') {
        return std::nullopt;
    }
    return Coord2D{x, y};
}

void TestMapCellReport::print(std::string_view points) const {
    while (!points.empty()) {
        const size_t semicolon = points.find(';');
        const std::string point(points.substr(0, semicolon));
        points.remove_prefix(semicolon == std::string_view::npos ? points.size() : semicolon + 1);
        if (point.empty()) {
            continue;
        }
        const std::optional<Coord2D> parsedPoint = this->parsePoint(point);
        if (!parsedPoint.has_value()) {
            std::cerr << std::format("TEST_MAP error: -testMapCells point '{}' is not x,y\n", point.c_str());
            continue;
        }
        this->printCell(parsedPoint->x, parsedPoint->y);
    }
}
