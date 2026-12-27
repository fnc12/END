/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 fnc12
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

#pragma once

class Pathfinder;
class TemporaryFile;

// Saves and loads a Pathfinder the way a save game does (Pathfinder::xfer), for the tests.
class PathfinderXfer {
  public:
    explicit PathfinderXfer(Pathfinder& pathfinder);

    void save(const TemporaryFile& saveFile);
    void load(const TemporaryFile& saveFile);

    /// A save of an older build (Pathfinder::xfer version 2): an empty queue of path requests and no cells of units.
    void saveVersion2(const TemporaryFile& saveFile) const;

  private:
    Pathfinder& pathfinder;
};
