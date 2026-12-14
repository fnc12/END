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

#include "Common/LogicFramePart.h"
#include "Common/LogicFramePathRequest.h"

#include <array>
#include <chrono>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

// GeneralsX @feature fnc12 14/12/2026 -logicProfile <milliseconds>: the wall time of every logic frame; a frame that took
// longer than the threshold is printed with what it was spent on: the parts of GameLogic::update, the path requests the
// pathfinder's queue served (object, cells, time) and the objects whose updates took longest. At the end of a game or
// replay a summary: frames, how many took longer than 16 and 33 ms, the worst. Only reads clocks and names: the logic and
// its CRC are the same with or without it. Made for playtests: play the replay headless with -logicProfile 16.
class LogicFrameProfiler {
  public:
    /// Prints frames slower than this (milliseconds; 0 or less: every frame).
    void start(double thresholdMilliseconds);

    bool isOn() const;

    void beginFrame(unsigned int frame);

    /// The frame is over: prints it if it was slow.
    void endFrame();

    void addPart(LogicFramePart logicFramePart, double milliseconds);

    void addPathRequest(LogicFramePathRequest logicFramePathRequest);

    void addObjectUpdate(std::string_view objectName, double milliseconds);

    /// Prints the summary of the frames so far and starts counting again (the end of a game or replay).
    void printSummary();

    std::chrono::steady_clock::time_point now() const;

    double millisecondsSince(std::chrono::steady_clock::time_point start) const;

  private:
    void printFrame(double totalMilliseconds) const;

    bool on = false;

    double thresholdMilliseconds = 16.0;

    bool inFrame = false;

    unsigned int frame = 0;

    std::chrono::steady_clock::time_point frameStart;

    std::array<double, static_cast<size_t>(LogicFramePart::Count)> partMilliseconds = {};

    std::vector<LogicFramePathRequest> pathRequests;

    std::unordered_map<std::string, std::pair<double, int>> objectUpdates;

    unsigned int frameCount = 0;

    unsigned int framesOver16 = 0;

    unsigned int framesOver33 = 0;

    unsigned int framesOverThreshold = 0;

    double totalMilliseconds = 0.0;

    double worstMilliseconds = 0.0;

    unsigned int worstFrame = 0;
};

extern LogicFrameProfiler TheLogicFrameProfiler;
