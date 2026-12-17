#pragma once

#include "GameLogic/AIPathfind.h"

#include <array>
#include <string>
#include <vector>

// END @build fnc12 17/12/2026 A small pathfinder cell grid drawn as text, top row first: '.' clear ground, '~' water,
// '^' cliff, '#' impassable. The cells are laid out as the pathfinder's map (map[x][y]) with the ground layer only (no
// bridges), so the pathfinder's classes take it as they take a real map's.
class SyntheticPathfindGrid {
  public:
    explicit SyntheticPathfindGrid(const std::vector<std::string>& rows);

    SyntheticPathfindGrid(const SyntheticPathfindGrid&) = delete;
    SyntheticPathfindGrid& operator=(const SyntheticPathfindGrid&) = delete;

    PathfindCell** map();
    PathfindLayer* layers();
    const IRegion2D& bounds() const;
    const PathfindCell& cellAt(Int cellX, Int cellY) const;

  private:
    static PathfindCell::CellType cellTypeOf(char symbol);

    Int width;
    Int height;
    std::vector<PathfindCell> cells;
    std::vector<PathfindCell*> columns;
    std::array<PathfindLayer, LAYER_LAST + 1> pathfindLayers;
    IRegion2D cellBounds;
};
