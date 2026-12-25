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

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/TestMapFrameCrcReport.h"

#include "Common/PlayerList.h"
#include "Common/RandomValue.h"
#include "Common/TestMapCrcTraceXfer.h"
#include "Common/ThingTemplate.h"
#include "Common/XferCRC.h"
#include "GameLogic/AI.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#if RTS_ZEROHOUR
#include "GameLogic/EndTriggers.h"
#endif

#include <cstdlib>
#include <format>
#include <iostream>
#include <string>

TestMapFrameCrcReport::TestMapFrameCrcReport(const AsciiString& crcLog, Int crcTraceFrame) :
    crcLog(crcLog),
    crcTraceFrame(crcTraceFrame) {}

std::string_view TestMapFrameCrcReport::sectionName(TestMapLogicCrcSection section) const {
    switch (section) {
        case TestMapLogicCrcSection::Objects:
            return "objects";
        case TestMapLogicCrcSection::Seed:
            return "seed";
        case TestMapLogicCrcSection::Partition:
            return "partition";
        case TestMapLogicCrcSection::Players:
            return "players";
        case TestMapLogicCrcSection::AI:
            return "ai";
        case TestMapLogicCrcSection::EndTriggers:
            return "end_triggers";
        default:
            return "-";
    }
}

void TestMapFrameCrcReport::xferSection(XferCRC& xferCRC, TestMapLogicCrcSection section) const {
    switch (section) {
        case TestMapLogicCrcSection::Objects:
            for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
                xferCRC.xferSnapshot(object);
            }
            break;
        case TestMapLogicCrcSection::Seed: {
            UnsignedInt seed = GetGameLogicRandomSeedCRC();
            xferCRC.xferUnsignedInt(&seed);
            break;
        }
        case TestMapLogicCrcSection::Partition:
            xferCRC.xferSnapshot(ThePartitionManager);
            break;
        case TestMapLogicCrcSection::Players:
            xferCRC.xferSnapshot(ThePlayerList);
            break;
        case TestMapLogicCrcSection::AI:
            xferCRC.xferSnapshot(TheAI);
            break;
        case TestMapLogicCrcSection::EndTriggers:
#if RTS_ZEROHOUR
            if (TheEndTriggers->isActive()) {
                xferCRC.xferSnapshot(TheEndTriggers);
            }
#endif
            break;
        default:
            break;
    }
}

Bool TestMapFrameCrcReport::isCrcLogFrame(UnsignedInt frame) const {
    const std::string_view range(this->crcLog.str());
    if (range.empty()) {
        return FALSE;
    }
    const size_t dash = range.find('-');
    const UnsignedInt first = UnsignedInt(std::atoi(std::string(range.substr(0, dash)).c_str()));
    const UnsignedInt last =
        dash == std::string_view::npos ? first : UnsignedInt(std::atoi(std::string(range.substr(dash + 1)).c_str()));
    return frame >= first && frame <= last;
}

// A frame's -testMapCrcLog lines (one per object) are put together and written to stderr at once: a write a frame, not
// a write a line into the unbuffered stderr (the update-order test's 100000 lines took minutes on a hard disk).
void TestMapFrameCrcReport::print() const {
    const UnsignedInt frame = TheGameLogic->getFrame();
    if (this->isCrcLogFrame(frame)) {
        std::string sections;
        for (Int index = 0; index < Int(TestMapLogicCrcSection::Count); ++index) {
            const TestMapLogicCrcSection section = TestMapLogicCrcSection(index);
            XferCRC xferCRC;
            xferCRC.open("TestMapCrcLog");
            this->xferSection(xferCRC, section);
            xferCRC.close();
            sections += std::format(" {}={:08X}", this->sectionName(section), xferCRC.getCRC());
        }
        std::string frameLines = std::format("TEST_MAP frame_crc frame={} crc={:08X}{}\n",
                                             frame,
                                             TheGameLogic->getCRC(CRC_RECALC),
                                             sections);
#if RTS_ZEROHOUR
        // The order of the sleepy updates (GameLogic::getUpdateOrderCRC).
        frameLines +=
            std::format("TEST_MAP update_order frame={} crc={:08X}\n", frame, TheGameLogic->getUpdateOrderCRC());
#endif
        for (Object* object = TheGameLogic->getFirstObject(); object; object = object->getNextObject()) {
            XferCRC xferCRC;
            xferCRC.open("TestMapCrcLog");
            xferCRC.xferSnapshot(object);
            xferCRC.close();
            frameLines += std::format("TEST_MAP object_crc frame={} id={} template={} crc={:08X}\n",
                                      frame,
                                      UnsignedInt(object->getID()),
                                      object->getTemplate()->getName().str(),
                                      xferCRC.getCRC());
        }
        std::cerr << frameLines;
    }
    if (this->crcTraceFrame > 0 && frame == UnsignedInt(this->crcTraceFrame)) {
        TestMapCrcTraceXfer crcTraceXfer;
        crcTraceXfer.open("TestMapCrcTrace");
        for (Int index = 0; index < Int(TestMapLogicCrcSection::Count); ++index) {
            const TestMapLogicCrcSection section = TestMapLogicCrcSection(index);
            crcTraceXfer.setSection(this->sectionName(section));
            this->xferSection(crcTraceXfer, section);
        }
        crcTraceXfer.close();
    }
}
