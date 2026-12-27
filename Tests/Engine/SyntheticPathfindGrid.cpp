#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "SyntheticPathfindGrid.h"

#include <stdexcept>

SyntheticPathfindGrid::SyntheticPathfindGrid(const std::vector<std::string>& rows) :
    width(static_cast<Int>(rows.at(0).size())), height(static_cast<Int>(rows.size())),
    cells(static_cast<size_t>(this->width * this->height)), columns(static_cast<size_t>(this->width)) {
    this->cellBounds.lo.x = 0;
    this->cellBounds.lo.y = 0;
    this->cellBounds.hi.x = this->width - 1;
    this->cellBounds.hi.y = this->height - 1;
    for (Int cellX = 0; cellX < this->width; ++cellX) {
        this->columns.at(static_cast<size_t>(cellX)) = &this->cells.at(static_cast<size_t>(cellX * this->height));
    }
    for (Int cellY = 0; cellY < this->height; ++cellY) {
        const std::string& row = rows.at(static_cast<size_t>(this->height - 1 - cellY));
        if (static_cast<Int>(row.size()) != this->width) {
            throw std::invalid_argument("SyntheticPathfindGrid: the rows differ in length");
        }
        for (Int cellX = 0; cellX < this->width; ++cellX) {
            PathfindCell& cell = this->columns.at(static_cast<size_t>(cellX))[cellY];
            cell.setLayer(LAYER_GROUND);
            cell.setType(cellTypeOf(row.at(static_cast<size_t>(cellX))));
        }
    }
}

PathfindCell** SyntheticPathfindGrid::map() {
    return this->columns.data();
}

PathfindLayer* SyntheticPathfindGrid::layers() {
    return this->pathfindLayers.data();
}

const IRegion2D& SyntheticPathfindGrid::bounds() const {
    return this->cellBounds;
}

const PathfindCell& SyntheticPathfindGrid::cellAt(Int cellX, Int cellY) const {
    return this->columns.at(static_cast<size_t>(cellX))[cellY];
}

void SyntheticPathfindGrid::markUnitCell(const PathfindUnitCell& unitCell) {
    PathfindCell& cell = this->columns.at(static_cast<size_t>(unitCell.cellX))[unitCell.cellY];
    const ICoord2D cellIndex = {unitCell.cellX, unitCell.cellY};
    if (unitCell.goalUnitID != INVALID_ID) {
        cell.setGoalUnit(unitCell.goalUnitID, cellIndex);
    }
    if (unitCell.positionUnitID != INVALID_ID) {
        cell.setPosUnit(unitCell.positionUnitID, cellIndex);
    }
    if (unitCell.goalAircraftID != INVALID_ID) {
        cell.setGoalAircraft(unitCell.goalAircraftID, cellIndex);
    }
}

std::vector<PathfindUnitCell> SyntheticPathfindGrid::unitCells() const {
    std::vector<PathfindUnitCell> result;
    for (Int cellX = 0; cellX < this->width; ++cellX) {
        for (Int cellY = 0; cellY < this->height; ++cellY) {
            const PathfindCell& cell = this->cellAt(cellX, cellY);
            PathfindUnitCell unitCell;
            unitCell.cellX = cellX;
            unitCell.cellY = cellY;
            unitCell.goalUnitID = cell.getGoalUnit();
            unitCell.positionUnitID = cell.getPosUnit();
            unitCell.goalAircraftID = cell.getGoalAircraft();
            if (unitCell.goalUnitID != INVALID_ID || unitCell.positionUnitID != INVALID_ID ||
                unitCell.goalAircraftID != INVALID_ID) {
                result.push_back(unitCell);
            }
        }
    }
    return result;
}

void SyntheticPathfindGrid::clearUnitCells() {
    for (Int cellX = 0; cellX < this->width; ++cellX) {
        for (Int cellY = 0; cellY < this->height; ++cellY) {
            PathfindCell& cell = this->columns.at(static_cast<size_t>(cellX))[cellY];
            const ICoord2D cellIndex = {cellX, cellY};
            if (cell.getGoalAircraft() != INVALID_ID) {
                cell.setGoalAircraft(INVALID_ID, cellIndex);
            }
            if (cell.getPosUnit() != INVALID_ID) {
                cell.setPosUnit(INVALID_ID, cellIndex);
            }
            if (cell.getGoalUnit() != INVALID_ID) {
                cell.setGoalUnit(INVALID_ID, cellIndex);
            }
        }
    }
}

PathfindCell::CellType SyntheticPathfindGrid::cellTypeOf(char symbol) {
    switch (symbol) {
        case '.':
            return PathfindCell::CELL_CLEAR;
        case '~':
            return PathfindCell::CELL_WATER;
        case '^':
            return PathfindCell::CELL_CLIFF;
        case '#':
            return PathfindCell::CELL_IMPASSABLE;
        default:
            throw std::invalid_argument("SyntheticPathfindGrid: unknown cell symbol");
    }
}
