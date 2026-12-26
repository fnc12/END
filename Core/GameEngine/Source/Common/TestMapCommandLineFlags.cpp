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
#include "Common/GlobalData.h"
#include "GameClient/ClientInstance.h"

#include <array>

// -testMap and its options: start a map straight from the
// command line (see Common/TestMap.h). Parsed at startup: a test run may start while the game
// already runs, so it is a second instance.
void parseTestMap(CommandLineArguments& arguments) {
    if (arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.map)) {
        TheWritableGlobalData->m_shellMapOn = FALSE;
        TheWritableGlobalData->m_playIntro = FALSE;
        TheWritableGlobalData->m_playSizzle = FALSE;
        rts::ClientInstance::setMultiInstance(TRUE);
    }
}

void parseTestMapFaction(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.faction);
}

void parseTestMapAI(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.aiCount);
}

void parseTestMapStart(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.startPosition);
}

void parseTestMapColor(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.color);
}

void parseTestMapSeed(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.seed);
}

// -testMapObject <template> (Common/TestMap.h)
void parseTestMapObject(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.reportObject);
}

// -testMapCells <x,y;x,y;...> (Common/TestMap.h)
void parseTestMapCells(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.cells);
}

// -testMapListObjects <template;template;...> (Common/TestMap.h)
void parseTestMapListObjects(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.listObjects);
}

// -testMapRallyPoint <name,x,y,frame> (Common/TestMap.h)
void parseTestMapRallyPoint(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.rallyPoint);
}

// -testMapBuild <name,button,frame;...> (Common/TestMap.h)
void parseTestMapBuild(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.build);
}

// -testMapLookAt <name,frame;...> (Common/TestMap.h)
void parseTestMapLookAt(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.lookAt);
}

// -testMapAIFaction, -testMapAIStart, -testMapAITeam, -testMapAIDifficulty, -testMapAttack, -testMapAttackGround and
// -testMapShots (Common/TestMap.h): each takes one argument, kept as written.
void parseTestMapAIFaction(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.aiFactions);
}

void parseTestMapAIStart(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.aiStarts);
}

void parseTestMapAITeam(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.aiTeams);
}

void parseTestMapAIDifficulty(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.aiDifficulty);
}

void parseTestMapAttack(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.attack);
}

void parseTestMapAttackGround(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.attackGround);
}

void parseTestMapShots(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.shots);
}

// -testMapProjectiles <template;...> (Common/TestMap.h).
void parseTestMapProjectiles(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.projectiles);
}

// -testMapFirstMap <map> (Common/TestMap.h).
void parseTestMapFirstMap(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.firstMap);
}

// -testMapTrackObjects <frames> (Common/TestMap.h).
void parseTestMapTrackObjects(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.trackObjectsFrames);
}

// -testMapCrcLog <first>-<last> and -testMapCrcTrace <frame> (Common/TestMap.h).
void parseTestMapCrcLog(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.crcLog);
}

void parseTestMapCrcTrace(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.crcTraceFrame);
}

// -testMapSelect, -testMapMove, -testMapAudioLog (Common/TestMap.h).
void parseTestMapSelect(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.select);
}

void parseTestMapMove(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.move);
}

void parseTestMapAgent(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.agentFrames);
}

void parseTestMapAgentCounters(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.agentCounters);
}

void parseTestMapAudioLog(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.audioLog = TRUE;
}

// -testMapKill <name,DEATH_TYPE,frame;...> (Common/TestMap.h)
void parseTestMapKill(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.kill);
}

// -testMapFollow <frame;...> (Common/TestMap.h)
void parseTestMapFollow(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.follow);
}

// -testMapTeam <n> (Common/TestMap.h)
void parseTestMapTeam(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.team);
}

// -testMapResult and -testMapDeathLog (Common/TestMap.h)
void parseTestMapResult(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.result = TRUE;
}

void parseTestMapDeathLog(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.deathLog = TRUE;
}

// -testMapCameraAt <x,y,frame[,zoom];...> (Common/TestMap.h)
void parseTestMapCameraAt(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.cameraAt);
}

// -testMapRoads: the drawn road segments (Common/TestMap.h).
void parseTestMapRoads(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.roads = TRUE;
}

// -testMapMusicScripts: the music scripts after the run (Common/TestMap.h).
void parseTestMapMusicScripts(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.musicScripts = TRUE;
}

// -testMapThen <map> (Common/TestMap.h).
void parseTestMapThen(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.thenMap);
}

// -testMapAnimations <skeleton.clip;...> (Common/TestMap.h).
void parseTestMapAnimations(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.animations);
}

// -testMapRealTime: headless frames at the game's speed (Common/TestMap.h).
void parseTestMapRealTime(CommandLineArguments& arguments) {
    TheWritableGlobalData->m_commandLineData.testMapSettings.realTime = TRUE;
}

// -testMapSaveFrame <frame> (Common/TestMap.h)
void parseTestMapSaveFrame(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.saveFrame);
}

// -testMapLoadFile <save> (Common/TestMap.h)
void parseTestMapLoadFile(CommandLineArguments& arguments) {
    arguments.readText(TheWritableGlobalData->m_commandLineData.testMapSettings.loadFile);
}

void parseTestMapFrames(CommandLineArguments& arguments) {
    arguments.readInteger(TheWritableGlobalData->m_commandLineData.testMapSettings.frames);
}

static const auto testMapParameters = std::to_array<CommandLineParam>({
    // Start a map at once, as a skirmish or a mission (Common/TestMap.h)
    {"-testMap", parseTestMap},
    {"-testMapFaction", parseTestMapFaction},
    {"-testMapAI", parseTestMapAI},
    {"-testMapAIDifficulty", parseTestMapAIDifficulty},
    {"-testMapStart", parseTestMapStart},
    {"-testMapColor", parseTestMapColor},
    {"-testMapFrames", parseTestMapFrames},
    {"-testMapSeed", parseTestMapSeed},
    {"-testMapObject", parseTestMapObject},
    {"-testMapSaveFrame", parseTestMapSaveFrame},
    {"-testMapLoadFile", parseTestMapLoadFile},
    {"-testMapCells", parseTestMapCells},
    {"-testMapListObjects", parseTestMapListObjects},
    {"-testMapRallyPoint", parseTestMapRallyPoint},
    {"-testMapBuild", parseTestMapBuild},
    {"-testMapLookAt", parseTestMapLookAt},
    {"-testMapCameraAt", parseTestMapCameraAt},
    {"-testMapRoads", parseTestMapRoads},
    {"-testMapAIFaction", parseTestMapAIFaction},
    {"-testMapAIStart", parseTestMapAIStart},
    {"-testMapAITeam", parseTestMapAITeam},
    {"-testMapAttack", parseTestMapAttack},
    {"-testMapAttackGround", parseTestMapAttackGround},
    {"-testMapShots", parseTestMapShots},
    {"-testMapProjectiles", parseTestMapProjectiles},
    {"-testMapFirstMap", parseTestMapFirstMap},
    {"-testMapTrackObjects", parseTestMapTrackObjects},
    {"-testMapRealTime", parseTestMapRealTime},
    {"-testMapMusicScripts", parseTestMapMusicScripts},
    {"-testMapAnimations", parseTestMapAnimations},
    {"-testMapThen", parseTestMapThen},
    {"-testMapSelect", parseTestMapSelect},
    {"-testMapMove", parseTestMapMove},
    {"-testMapAgent", parseTestMapAgent},
    {"-testMapAgentCounters", parseTestMapAgentCounters},
    {"-testMapAudioLog", parseTestMapAudioLog},
    {"-testMapKill", parseTestMapKill},
    {"-testMapTeam", parseTestMapTeam},
    {"-testMapResult", parseTestMapResult},
    {"-testMapDeathLog", parseTestMapDeathLog},
    {"-testMapFollow", parseTestMapFollow},
    {"-testMapCrcLog", parseTestMapCrcLog},
    {"-testMapCrcTrace", parseTestMapCrcTrace},
});

std::span<const CommandLineParam> testMapParametersForStartup() {
    return testMapParameters;
}
