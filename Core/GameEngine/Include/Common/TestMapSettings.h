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

#include "Common/AsciiString.h"

// The command line of a -testMap run (Common/TestMap.h): CommandLine fills it at startup in GlobalData's command line
// data, the engine's TestMap gets a copy.
struct TestMapSettings {
    AsciiString map;
    AsciiString faction = "FactionAmerica";
    Int aiCount = 1;
    // -testMapAIDifficulty: "easy", "medium" or "hard" for every AI slot, or "easy;hard" one per AI slot
    // (TestMapAIDifficulties; empty: medium).
    AsciiString aiDifficulty;
    Int startPosition = 1;  // 1-based, 0 random
    Int color = -1;  // MultiplayerColor index, -1 random
    Int frames = 300;
    Int seed = 0;  // 0: the clock
    AsciiString reportObject;  // -testMapObject
    Int saveFrame = 0;  // -testMapSaveFrame: save at this frame, load the save at once and go on (0: no)
    // -testMapLoadFile <save>: at -testMapSaveFrame load this save of the
    // user data's Save folder instead of saving (a save of another build: old saves must still load).
    AsciiString loadFile;
    AsciiString cells;  // -testMapCells: "x,y;x,y" world points whose pathfinder cells are printed
    AsciiString listObjects;  // -testMapListObjects: "template;template" whose objects are printed
    AsciiString rallyPoint;  // -testMapRallyPoint: "name,x,y,frame"
    AsciiString build;  // -testMapBuild: "name,button,frame;name,button,frame"
    AsciiString lookAt;  // -testMapLookAt: "name,frame;name,frame"
    AsciiString cameraAt;  // -testMapCameraAt: "x,y,frame;x,y,frame,zoom"
    Bool roads = FALSE;  // -testMapRoads: the drawn road segments
    bool camera = false;  // -testMapCamera: the point the local player's camera looks at
    AsciiString aiFactions;  // -testMapAIFaction: "FactionX;FactionY", one per AI slot
    AsciiString aiStarts;  // -testMapAIStart: "1;3", one per AI slot
    AsciiString aiTeams;  // -testMapAITeam: "1;2", one per AI slot
    AsciiString attack;  // -testMapAttack: "name,target,frame;..."
    AsciiString attackGround;  // -testMapAttackGround: "name,x,y,frame;..."
    AsciiString guard;  // -testMapGuard: "name,x,y,frame[,mode];..."
    AsciiString shots;  // -testMapShots: "template;template"
    AsciiString projectiles;  // -testMapProjectiles: "template;template"
    AsciiString firstMap;  // -testMapFirstMap: a map played before the test map, as the shell map is
    Bool realTime = FALSE;  // -testMapRealTime: headless frames at the game's speed
    AsciiString crcLog;  // -testMapCrcLog: "first-last" frames whose CRCs are printed
    Int crcTraceFrame = 0;  // -testMapCrcTrace: the frame whose CRC is traced (0: none)
    Int trackObjectsFrames =
        0;  // -testMapTrackObjects: every that many frames the listed objects' track lines (0: none)
    // -testMapMusicScripts: after the run, a line for each music script that
    // follows a finished track ("TEST_MAP music_after_track script=... track=... counter=... value=... timers=
    // 'name=seconds;...'") and for each one that starts a track on a timer with a counter ("TEST_MAP music_on_timer
    // script=... timer=... counter=... value=..."): the skirmish music as SkirmishMusicScripts.h leaves it.
    Bool musicScripts = FALSE;
    // -testMapSelect "name+name,frame;...": the player selects these objects as
    // a drag selection does (MSG_CREATE_SELECTED_GROUP through the command translator: the selection voice). A name
    // no object has: the first object of the template of that name (a unit a trigger made).
    AsciiString select;
    // -testMapMove "x,y,frame;...": the player orders the selection to move
    // there as a right click on the ground does (MSG_DO_MOVETO and the group's voice, as
    // CommandTranslator::issueMoveToLocationCommand).
    AsciiString move;
    // -testMapAudioLog: each sound the game asks for is printed ("TEST_MAP
    // audio frame=... event=... object=... voice=yes|no"), also with the sound off: which voices an action starts.
    Bool audioLog = FALSE;
    // -testMapFloatingTextLog: each floating text this computer is asked to show (a cash bounty's +$45 over the
    // killer) is printed ("TEST_MAP floating_text frame=... viewer=<the observed or local player's name> x=... y=...
    // text='...'"), with or without a screen: what this computer's player gets to see.
    bool floatingTextLog = false;
    // -testMapAnimations "skeleton.clip;...": after the run, whether each animation is
    // found as the models find it ("TEST_MAP animation name=... found=yes|no frames=..."), a clip of the loaded map's
    // own (FileSystem::mountMapFiles) included. -testMapListObjects also prints, for each listed object, the animation
    // each of its Draw modules plays ("TEST_MAP object_animation ...").
    AsciiString animations;
    // -testMapAudioEvents "event;...": after the run, whether the audio manager knows each audio event, its file
    // and what starting it gives ("TEST_MAP audio_event ...", TestMapAudioEventReport), a loaded map's own audio
    // (MapAudioEvents) included.
    AsciiString audioEvents;
    // -testMapThen <map>: with -headless, after the first map's lines the game data is
    // cleared as leaving a game clears it, and this map is played the same way in the same process (its own lines
    // follow, "TEST_MAP then map=..." first): what one map leaves behind (its own animation clips) is seen by the
    // next or not.
    AsciiString thenMap;
    Int agentFrames = 0;  // -testMapAgent: the frames between two views of the playing program (0: none)
    AsciiString agentCounters;  // -testMapAgentCounters: "name;name", the script counters of each view
    AsciiString kill;  // -testMapKill: "name,DEATH_TYPE,frame;..."
    AsciiString purchaseScience;  // -testMapPurchaseScience: "science,frame;..."
    AsciiString follow;  // -testMapFollow: "frame;frame", the frames the follow key is pressed at
    // -testMapTeam: the local player's team as written, 1-based as the lobby shows it (empty or "0": no team;
    // TestMapGameStarter::teamNumberOf).
    AsciiString team;
    Bool result = FALSE;  // -testMapResult: the run ends when the game is decided, and its result line
    Bool deathLog = FALSE;  // -testMapDeathLog: a line for each death
};
