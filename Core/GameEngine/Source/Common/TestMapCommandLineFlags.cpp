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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapCommandLineFlags.h"

#include "Common/CommandLineArguments.h"
#include "Common/CommandLineFlagName.h"
#include "Common/CommandLineMemberFlag.h"
#include "Common/GlobalData.h"
#include "GameClient/ClientInstance.h"

#include <array>

TestMapCommandLineFlags::TestMapCommandLineFlags(GlobalData& globalData) :
    globalData(globalData), testMapSettings(globalData.m_commandLineData.testMapSettings) {}

bool TestMapCommandLineFlags::parse(std::string_view flag, CommandLineArguments& arguments) {
    static constexpr auto flags = std::to_array<CommandLineMemberFlag<TestMapCommandLineFlags>>({
        // Start a map at once, as a skirmish or a mission (Common/TestMap.h)
        {"-testMap", &TestMapCommandLineFlags::parseTestMap},
        {"-testMapFaction", &TestMapCommandLineFlags::parseTestMapFaction},
        {"-testMapAI", &TestMapCommandLineFlags::parseTestMapAI},
        {"-testMapAIDifficulty", &TestMapCommandLineFlags::parseTestMapAIDifficulty},
        {"-testMapStart", &TestMapCommandLineFlags::parseTestMapStart},
        {"-testMapColor", &TestMapCommandLineFlags::parseTestMapColor},
        {"-testMapFrames", &TestMapCommandLineFlags::parseTestMapFrames},
        {"-testMapSeed", &TestMapCommandLineFlags::parseTestMapSeed},
        {"-testMapObject", &TestMapCommandLineFlags::parseTestMapObject},
        {"-testMapSaveFrame", &TestMapCommandLineFlags::parseTestMapSaveFrame},
        {"-testMapLoadFile", &TestMapCommandLineFlags::parseTestMapLoadFile},
        {"-testMapCells", &TestMapCommandLineFlags::parseTestMapCells},
        {"-testMapListObjects", &TestMapCommandLineFlags::parseTestMapListObjects},
        {"-testMapRallyPoint", &TestMapCommandLineFlags::parseTestMapRallyPoint},
        {"-testMapBuild", &TestMapCommandLineFlags::parseTestMapBuild},
        {"-testMapLookAt", &TestMapCommandLineFlags::parseTestMapLookAt},
        {"-testMapCameraAt", &TestMapCommandLineFlags::parseTestMapCameraAt},
        {"-testMapRoads", &TestMapCommandLineFlags::parseTestMapRoads},
        {"-testMapCamera", &TestMapCommandLineFlags::parseTestMapCamera},
        {"-testMapAIFaction", &TestMapCommandLineFlags::parseTestMapAIFaction},
        {"-testMapAIStart", &TestMapCommandLineFlags::parseTestMapAIStart},
        {"-testMapAITeam", &TestMapCommandLineFlags::parseTestMapAITeam},
        {"-testMapAttack", &TestMapCommandLineFlags::parseTestMapAttack},
        {"-testMapAttackGround", &TestMapCommandLineFlags::parseTestMapAttackGround},
        {"-testMapGuard", &TestMapCommandLineFlags::parseTestMapGuard},
        {"-testMapShots", &TestMapCommandLineFlags::parseTestMapShots},
        {"-testMapProjectiles", &TestMapCommandLineFlags::parseTestMapProjectiles},
        {"-testMapFirstMap", &TestMapCommandLineFlags::parseTestMapFirstMap},
        {"-testMapTrackObjects", &TestMapCommandLineFlags::parseTestMapTrackObjects},
        {"-testMapRealTime", &TestMapCommandLineFlags::parseTestMapRealTime},
        {"-testMapMusicScripts", &TestMapCommandLineFlags::parseTestMapMusicScripts},
        {"-testMapAnimations", &TestMapCommandLineFlags::parseTestMapAnimations},
        {"-testMapAudioEvents", &TestMapCommandLineFlags::parseTestMapAudioEvents},
        {"-testMapThen", &TestMapCommandLineFlags::parseTestMapThen},
        {"-testMapSelect", &TestMapCommandLineFlags::parseTestMapSelect},
        {"-testMapMove", &TestMapCommandLineFlags::parseTestMapMove},
        {"-testMapAgent", &TestMapCommandLineFlags::parseTestMapAgent},
        {"-testMapAgentCounters", &TestMapCommandLineFlags::parseTestMapAgentCounters},
        {"-testMapAudioLog", &TestMapCommandLineFlags::parseTestMapAudioLog},
        {"-testMapFloatingTextLog", &TestMapCommandLineFlags::parseTestMapFloatingTextLog},
        {"-testMapKill", &TestMapCommandLineFlags::parseTestMapKill},
        {"-testMapPurchaseScience", &TestMapCommandLineFlags::parseTestMapPurchaseScience},
        {"-testMapTeam", &TestMapCommandLineFlags::parseTestMapTeam},
        {"-testMapResult", &TestMapCommandLineFlags::parseTestMapResult},
        {"-testMapDeathLog", &TestMapCommandLineFlags::parseTestMapDeathLog},
        {"-testMapFollow", &TestMapCommandLineFlags::parseTestMapFollow},
        {"-testMapCrcLog", &TestMapCommandLineFlags::parseTestMapCrcLog},
        {"-testMapCrcTrace", &TestMapCommandLineFlags::parseTestMapCrcTrace},
    });
    for (const CommandLineMemberFlag<TestMapCommandLineFlags>& memberFlag: flags) {
        if (CommandLineFlagName::matches(flag, memberFlag.name)) {
            (this->*memberFlag.handler)(arguments);
            return true;
        }
    }
    return false;
}

// -testMap and its options: start a map straight from the
// command line (see Common/TestMap.h). Parsed at startup: a test run may start while the game
// already runs, so it is a second instance.
void TestMapCommandLineFlags::parseTestMap(CommandLineArguments& arguments) {
    if (arguments.readText(this->testMapSettings.map)) {
        this->globalData.m_shellMapOn = FALSE;
        this->globalData.m_playIntro = FALSE;
        this->globalData.m_playSizzle = FALSE;
        rts::ClientInstance::setMultiInstance(TRUE);
    }
}

void TestMapCommandLineFlags::parseTestMapFaction(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.faction);
}

void TestMapCommandLineFlags::parseTestMapAI(CommandLineArguments& arguments) {
    arguments.readInteger(this->testMapSettings.aiCount);
}

void TestMapCommandLineFlags::parseTestMapStart(CommandLineArguments& arguments) {
    arguments.readInteger(this->testMapSettings.startPosition);
}

void TestMapCommandLineFlags::parseTestMapColor(CommandLineArguments& arguments) {
    arguments.readInteger(this->testMapSettings.color);
}

void TestMapCommandLineFlags::parseTestMapSeed(CommandLineArguments& arguments) {
    arguments.readInteger(this->testMapSettings.seed);
}

// -testMapObject <template> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapObject(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.reportObject);
}

// -testMapCells <x,y;x,y;...> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapCells(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.cells);
}

// -testMapListObjects <template;template;...> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapListObjects(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.listObjects);
}

// -testMapRallyPoint <name,x,y,frame> or <name,target,frame> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapRallyPoint(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.rallyPoint);
}

// -testMapBuild <name,button,frame;...> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapBuild(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.build);
}

// -testMapLookAt <name,frame;...> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapLookAt(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.lookAt);
}

// -testMapAIFaction, -testMapAIStart, -testMapAITeam, -testMapAIDifficulty, -testMapAttack, -testMapAttackGround and
// -testMapShots (Common/TestMap.h): each takes one argument, kept as written.
void TestMapCommandLineFlags::parseTestMapAIFaction(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.aiFactions);
}

void TestMapCommandLineFlags::parseTestMapAIStart(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.aiStarts);
}

void TestMapCommandLineFlags::parseTestMapAITeam(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.aiTeams);
}

void TestMapCommandLineFlags::parseTestMapAIDifficulty(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.aiDifficulty);
}

void TestMapCommandLineFlags::parseTestMapAttack(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.attack);
}

void TestMapCommandLineFlags::parseTestMapAttackGround(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.attackGround);
}

// -testMapGuard <name,x,y,frame[,mode];...> (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapGuard(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.guard);
}

void TestMapCommandLineFlags::parseTestMapShots(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.shots);
}

// -testMapProjectiles <template;...> (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapProjectiles(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.projectiles);
}

// -testMapFirstMap <map> (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapFirstMap(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.firstMap);
}

// -testMapTrackObjects <frames> (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapTrackObjects(CommandLineArguments& arguments) {
    arguments.readInteger(this->testMapSettings.trackObjectsFrames);
}

// -testMapCrcLog <first>-<last> and -testMapCrcTrace <frame> (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapCrcLog(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.crcLog);
}

void TestMapCommandLineFlags::parseTestMapCrcTrace(CommandLineArguments& arguments) {
    arguments.readInteger(this->testMapSettings.crcTraceFrame);
}

// -testMapSelect, -testMapMove, -testMapAudioLog, -testMapFloatingTextLog (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapSelect(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.select);
}

void TestMapCommandLineFlags::parseTestMapMove(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.move);
}

void TestMapCommandLineFlags::parseTestMapAgent(CommandLineArguments& arguments) {
    arguments.readInteger(this->testMapSettings.agentFrames);
}

void TestMapCommandLineFlags::parseTestMapAgentCounters(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.agentCounters);
}

void TestMapCommandLineFlags::parseTestMapAudioLog(CommandLineArguments& arguments) {
    this->testMapSettings.audioLog = TRUE;
}

void TestMapCommandLineFlags::parseTestMapFloatingTextLog(CommandLineArguments& arguments) {
    this->testMapSettings.floatingTextLog = true;
}

// -testMapKill <name,DEATH_TYPE,frame;...> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapKill(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.kill);
}

// -testMapPurchaseScience <science,frame;...> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapPurchaseScience(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.purchaseScience);
}

// -testMapFollow <frame;...> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapFollow(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.follow);
}

// -testMapTeam <n> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapTeam(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.team);
}

// -testMapResult and -testMapDeathLog (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapResult(CommandLineArguments& arguments) {
    this->testMapSettings.result = TRUE;
}

void TestMapCommandLineFlags::parseTestMapDeathLog(CommandLineArguments& arguments) {
    this->testMapSettings.deathLog = TRUE;
}

// -testMapCameraAt <x,y,frame[,zoom[,angle]];...> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapCameraAt(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.cameraAt);
}

// -testMapRoads: the drawn road segments (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapRoads(CommandLineArguments& arguments) {
    this->testMapSettings.roads = TRUE;
}

// -testMapCamera: the point the local player's camera looks at (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapCamera(CommandLineArguments& arguments) {
    this->testMapSettings.camera = true;
}

// -testMapMusicScripts: the music scripts after the run (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapMusicScripts(CommandLineArguments& arguments) {
    this->testMapSettings.musicScripts = TRUE;
}

// -testMapThen <map> (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapThen(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.thenMap);
}

// -testMapAnimations <skeleton.clip;...> (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapAnimations(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.animations);
}

// -testMapAudioEvents <event;...> (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapAudioEvents(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.audioEvents);
}

// -testMapRealTime: headless frames at the game's speed (Common/TestMap.h).
void TestMapCommandLineFlags::parseTestMapRealTime(CommandLineArguments& arguments) {
    this->testMapSettings.realTime = TRUE;
}

// -testMapSaveFrame <frame> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapSaveFrame(CommandLineArguments& arguments) {
    arguments.readInteger(this->testMapSettings.saveFrame);
}

// -testMapLoadFile <save> (Common/TestMap.h)
void TestMapCommandLineFlags::parseTestMapLoadFile(CommandLineArguments& arguments) {
    arguments.readText(this->testMapSettings.loadFile);
}

void TestMapCommandLineFlags::parseTestMapFrames(CommandLineArguments& arguments) {
    arguments.readInteger(this->testMapSettings.frames);
}
