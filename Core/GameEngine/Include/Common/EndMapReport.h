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

#pragma once

// -headless: how the loaded map was read (END-TRIGGERS-DESIGN.md 7.4), one "TEST_MAP end_map ..." line: as an END map
// file or converted from an EA map, its ini rows, strings and files, and its END and legacy identities. Printed by a
// -testMap and a -lanTest run.
class EndMapReport {
  public:
    void print() const;
};
