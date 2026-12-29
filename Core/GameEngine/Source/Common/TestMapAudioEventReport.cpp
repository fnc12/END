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

#include "Common/TestMapAudioEventReport.h"

#include "Common/AudioEventInfo.h"
#include "Common/AudioEventRTS.h"
#include "Common/AudioHandleSpecialValues.h"
#include "Common/FileSystem.h"
#include "Common/GameAudio.h"
#include "Common/TestMapListParser.h"
#include "Common/file.h"

#include <format>
#include <iostream>
#include <string>

TestMapAudioEventReport::TestMapAudioEventReport(const TestMapListParser& testMapListParser) :
    testMapListParser(testMapListParser) {}

void TestMapAudioEventReport::print(std::string_view eventNames) const {
    for (const std::string& eventName: this->testMapListParser.items(eventNames)) {
        const AudioEventInfo* audioEventInfo = nullptr;
        if (TheAudio != nullptr) {
            audioEventInfo = TheAudio->findAudioEventInfo(AsciiString(eventName.c_str()));
        }
        if (audioEventInfo == nullptr) {
            std::cerr << std::format("TEST_MAP audio_event name={} known=no\n", eventName);
            continue;
        }
        std::string_view kind = "sound";
        if (audioEventInfo->m_soundType == AT_Music) {
            kind = "music";
        } else if (audioEventInfo->m_soundType == AT_Streaming) {
            kind = "speech";
        }
        AudioEventRTS audioEvent{AsciiString(eventName.c_str())};
        audioEvent.setAudioEventInfo(audioEventInfo);
        audioEvent.generateFilename();
        const AsciiString filePath = audioEvent.getFilename();
        long long fileBytes = -1;
        if (TheFileSystem != nullptr && filePath.isNotEmpty()) {
            if (File* file = TheFileSystem->openFile(filePath.str())) {
                fileBytes = file->size();
                file->close();
            }
        }
        const AudioHandle audioHandle = TheAudio->addAudioEvent(&audioEvent);
        std::string_view start = "started";
        if (audioHandle == AHSV_Error) {
            start = "error";
        } else if (audioHandle == AHSV_NoSound) {
            start = "no_sound";
        } else if (audioHandle == AHSV_Muted) {
            start = "muted";
        } else if (audioHandle == AHSV_NotForLocal) {
            start = "not_for_local";
        }
        std::cerr << std::format("TEST_MAP audio_event name={} known=yes kind={} level_specific={} file={} bytes={:d} "
                                 "start={}\n",
                                 eventName,
                                 kind,
                                 audioEventInfo->isLevelSpecific() ? "yes" : "no",
                                 filePath.isEmpty() ? "-" : filePath.str(),
                                 fileBytes,
                                 start);
    }
}
