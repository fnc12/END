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

#include <string_view>

class TestMapListParser;

// -testMapAudioEvents "event;event" (Common/TestMap.h): after the run, for each audio event whether the audio manager
// knows it, what it is, the file it plays as the audio players open it and its size there, and what starting it
// gives ("TEST_MAP audio_event name=... known=yes kind=sound|music|speech level_specific=yes|no file=... bytes=...
// start=started|no_sound|muted|not_for_local|error"): a map's own audio (MapAudioEvents) is known only while the map
// is loaded, and with the sound off (-noaudio) it is not started but known and found.
class TestMapAudioEventReport {
  public:
    explicit TestMapAudioEventReport(const TestMapListParser& testMapListParser);

    void print(std::string_view eventNames) const;

  private:
    const TestMapListParser& testMapListParser;
};
