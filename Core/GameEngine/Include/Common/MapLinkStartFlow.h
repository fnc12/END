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

// GeneralsX @feature fnc12 10/12/2026 Map links from the web: a link that starts the game (a cold start) opens its map
// the way a click on the map's page would, at once: no EA logo, no intro movie, no main menu; the game opens on the
// Skirmish screen with the map (after the box that checks and fetches it). The main menu is still under that screen,
// so Back there shows it as usual. A link while the game already runs (a warm start: the menu was up once) keeps
// the old way: the menu opens the link when it stands still.
//
// A link is cold when it comes before the main menu was ever shown: as a start argument (Windows, Linux), as macOS'
// Apple event during the first frames, or while the intro plays. If its map cannot be had (cancelled, failed), the
// main menu shows.
//
// Standalone (no engine types): unit tested in Tests/Catch2/map_link_start_flow_tests.cpp. MapLinkInbox keeps the
// game's one.

#pragma once

class MapLinkStartFlow {
  public:
    // A map link came in for the menu (not one noted in a battle).
    void linkArrived();

    // The main menu showed itself to the player without a cold link waiting.
    void mainMenuShown();

    // The cold link is done: its Skirmish screen opened, or its map could not be had (then the menu shows).
    void linkFinished();

    // The EA logo and the intro movie are skipped: a link started the game and waits.
    bool skipsIntro() const;

    // The main menu stays hidden and the link opens at once, without waiting for the menu's transitions.
    bool hidesMainMenu() const;

  private:
    bool mainMenuWasShown = false;

    bool coldLinkWaiting = false;
};
