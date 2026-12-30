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

#include "Common/CommandLineFlags.h"

#include <string_view>

class GlobalData;
struct TestMapSettings;

// The -testMap flags (Common/TestMap.h), parsed at startup: they fill the -testMap settings of the command line
// data, and a -testMap run skips the shell map and the intro.
class TestMapCommandLineFlags : public CommandLineFlags {
  public:
    explicit TestMapCommandLineFlags(GlobalData& globalData);

    bool parse(std::string_view flag, CommandLineArguments& arguments) override;

  private:
    void parseTestMap(CommandLineArguments& arguments);
    void parseTestMapFaction(CommandLineArguments& arguments);
    void parseTestMapAI(CommandLineArguments& arguments);
    void parseTestMapStart(CommandLineArguments& arguments);
    void parseTestMapColor(CommandLineArguments& arguments);
    void parseTestMapSeed(CommandLineArguments& arguments);
    void parseTestMapObject(CommandLineArguments& arguments);
    void parseTestMapCells(CommandLineArguments& arguments);
    void parseTestMapListObjects(CommandLineArguments& arguments);
    void parseTestMapRallyPoint(CommandLineArguments& arguments);
    void parseTestMapBuild(CommandLineArguments& arguments);
    void parseTestMapLookAt(CommandLineArguments& arguments);
    void parseTestMapAIFaction(CommandLineArguments& arguments);
    void parseTestMapAIStart(CommandLineArguments& arguments);
    void parseTestMapAITeam(CommandLineArguments& arguments);
    void parseTestMapAIDifficulty(CommandLineArguments& arguments);
    void parseTestMapAttack(CommandLineArguments& arguments);
    void parseTestMapAttackGround(CommandLineArguments& arguments);
    void parseTestMapGuard(CommandLineArguments& arguments);
    void parseTestMapShots(CommandLineArguments& arguments);
    void parseTestMapProjectiles(CommandLineArguments& arguments);
    void parseTestMapFirstMap(CommandLineArguments& arguments);
    void parseTestMapTrackObjects(CommandLineArguments& arguments);
    void parseTestMapCrcLog(CommandLineArguments& arguments);
    void parseTestMapCrcTrace(CommandLineArguments& arguments);
    void parseTestMapSelect(CommandLineArguments& arguments);
    void parseTestMapMove(CommandLineArguments& arguments);
    void parseTestMapAgent(CommandLineArguments& arguments);
    void parseTestMapAgentCounters(CommandLineArguments& arguments);
    void parseTestMapAudioLog(CommandLineArguments& arguments);
    void parseTestMapFloatingTextLog(CommandLineArguments& arguments);
    void parseTestMapKill(CommandLineArguments& arguments);
    void parseTestMapPurchaseScience(CommandLineArguments& arguments);
    void parseTestMapFollow(CommandLineArguments& arguments);
    void parseTestMapTeam(CommandLineArguments& arguments);
    void parseTestMapResult(CommandLineArguments& arguments);
    void parseTestMapDeathLog(CommandLineArguments& arguments);
    void parseTestMapCameraAt(CommandLineArguments& arguments);
    void parseTestMapRoads(CommandLineArguments& arguments);
    void parseTestMapCamera(CommandLineArguments& arguments);
    void parseTestMapMusicScripts(CommandLineArguments& arguments);
    void parseTestMapThen(CommandLineArguments& arguments);
    void parseTestMapAnimations(CommandLineArguments& arguments);
    void parseTestMapAudioEvents(CommandLineArguments& arguments);
    void parseTestMapRealTime(CommandLineArguments& arguments);
    void parseTestMapSaveFrame(CommandLineArguments& arguments);
    void parseTestMapLoadFile(CommandLineArguments& arguments);
    void parseTestMapFrames(CommandLineArguments& arguments);

    GlobalData& globalData;
    TestMapSettings& testMapSettings;
};
