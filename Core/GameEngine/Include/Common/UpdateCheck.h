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

// GeneralsX @feature fnc12 15/12/2026 END's own check for a newer version (the owner's decision of 15/12/2026; it
// replaces GeneralsX's, which asked GitHub about GeneralsX). The first time the main menu opens, the game asks
// endrts.com/download/latest.json (website/build_site.py writes it on every release) in the background: libcurl's multi
// interface advanced from the main menu's update (end_online::HttpFileDownload), 5 s to connect, 10 s at most, never
// waiting for it; any failure (offline, a timeout, a wrong file) is only a line in the log. When the published version
// is newer than this build's (Semantic Versioning, end_online::UpdateAvailability), the main menu shows a line in its
// corner that opens the download page in the browser (GameClient/UpdateNoticeLine.h). Nothing is installed. The
// request's User-Agent, "END/<version> (<system>; <architecture>)", is all the site's log keeps of it (no address).
// The check is UI only: nothing of it reaches the game logic, the CRCs or the replays.
//
// Off with "UpdateCheck = no" in Options.ini or -noUpdateCheck; off by itself in headless games and in the test runs
// (-testMap, -lanTest, -campaignTest, replays given on the command line, -shellClicks), so tests and CI never reach
// the network; off in builds with uncommitted changes and in debug builds unless -updateCheckDevBuild.
// -updateCheckUrl <url> asks another address; a file:// path is read from the disk (the UI check's fake latest.json)
// and also works in a test run. Prints "UPDATE_CHECK ..." lines.

#pragma once

#include "Common/AsciiString.h"

#include <string>
#include <string_view>

class UpdateCheck {
  public:
    // -noUpdateCheck.
    void disable();

    // -updateCheckUrl <url>.
    void setSourceOverride(std::string_view url);

    // -updateCheckDevBuild.
    void allowDevelopmentBuild();

    // -shellClicks and the other scripted runs: no check unless -updateCheckUrl names one.
    void markScriptedRun();

    // The main menu's start: the first call starts the check (unless it is off), later calls do nothing.
    void start();

    // Every frame of the main menu: the download's progress.
    void update();

    // A newer release is published (and this build may say so).
    Bool hasNewerRelease() const;

    // The newer release's version as latest.json writes it ("0.1.5"), and its download page (https).
    const std::string& newerVersion() const;

    const std::string& downloadUrl() const;

  private:
    // Why the check does not run here, or empty when it may.
    std::string_view offReason() const;

    std::string sourceUrl() const;

    void finish(std::string_view body);

    Bool disabled = FALSE;

    Bool developmentBuildAllowed = FALSE;

    Bool scriptedRun = FALSE;

    Bool started = FALSE;

    Bool downloading = FALSE;

    Bool newerReleaseFound = FALSE;

    std::string sourceOverride;

    std::string latestVersion;

    std::string latestUrl;
};

extern UpdateCheck TheUpdateCheck;
