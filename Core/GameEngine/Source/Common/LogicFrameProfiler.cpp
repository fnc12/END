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

#include "Common/LogicFrameProfiler.h"

#include <algorithm>
#include <cstdio>

LogicFrameProfiler TheLogicFrameProfiler;

namespace {
    constexpr std::array<std::string_view, static_cast<size_t>(LogicFramePart::Count)> partNames = {
        "scripts",
        "terrain",
        "crc",
        "recorder",
        "commands",
        "objects",
        "pathQueue",
        "players",
        "production",
        "partition",
        "destroy",
        "stores",
        "disabled",
    };

    constexpr size_t printedPathRequests = 6;

    constexpr size_t printedObjects = 6;
}

void LogicFrameProfiler::start(double thresholdMilliseconds) {
    this->on = true;
    this->thresholdMilliseconds = thresholdMilliseconds;
    std::printf("[LogicProfile] on: frames slower than %.1f ms are printed\n", thresholdMilliseconds);
    std::fflush(stdout);
}

bool LogicFrameProfiler::isOn() const {
    return this->on;
}

void LogicFrameProfiler::beginFrame(unsigned int frame) {
    if (!this->on) {
        return;
    }
    this->inFrame = true;
    this->frame = frame;
    this->partMilliseconds.fill(0.0);
    this->pathRequests.clear();
    this->objectUpdates.clear();
    this->frameStart = this->now();
}

void LogicFrameProfiler::endFrame() {
    if (!this->on || !this->inFrame) {
        return;
    }
    this->inFrame = false;
    const double frameMilliseconds = this->millisecondsSince(this->frameStart);
    ++this->frameCount;
    this->totalMilliseconds += frameMilliseconds;
    if (frameMilliseconds > 16.0) {
        ++this->framesOver16;
    }
    if (frameMilliseconds > 33.0) {
        ++this->framesOver33;
    }
    if (frameMilliseconds > this->worstMilliseconds) {
        this->worstMilliseconds = frameMilliseconds;
        this->worstFrame = this->frame;
    }
    if (frameMilliseconds > this->thresholdMilliseconds) {
        ++this->framesOverThreshold;
        this->printFrame(frameMilliseconds);
    }
}

void LogicFrameProfiler::addPart(LogicFramePart logicFramePart, double milliseconds) {
    if (this->inFrame) {
        this->partMilliseconds.at(static_cast<size_t>(logicFramePart)) += milliseconds;
    }
}

void LogicFrameProfiler::addPathRequest(LogicFramePathRequest logicFramePathRequest) {
    if (this->inFrame) {
        this->pathRequests.push_back(std::move(logicFramePathRequest));
    }
}

void LogicFrameProfiler::addObjectUpdate(std::string_view objectName, double milliseconds) {
    if (!this->inFrame) {
        return;
    }
    std::pair<double, int>& objectUpdate = this->objectUpdates[std::string(objectName)];
    objectUpdate.first += milliseconds;
    ++objectUpdate.second;
}

void LogicFrameProfiler::printSummary() {
    if (!this->on || this->frameCount == 0) {
        return;
    }
    std::printf(
        "[LogicProfile] summary: %u frames, logic %.2f s (mean %.2f ms), worst %.1f ms at frame %u, over 16 ms: %u, "
        "over 33 ms: %u, over the threshold (%.1f ms): %u\n",
        this->frameCount,
        this->totalMilliseconds / 1000.0,
        this->totalMilliseconds / this->frameCount,
        this->worstMilliseconds,
        this->worstFrame,
        this->framesOver16,
        this->framesOver33,
        this->thresholdMilliseconds,
        this->framesOverThreshold);
    std::fflush(stdout);
    this->frameCount = 0;
    this->framesOver16 = 0;
    this->framesOver33 = 0;
    this->framesOverThreshold = 0;
    this->totalMilliseconds = 0.0;
    this->worstMilliseconds = 0.0;
    this->worstFrame = 0;
}

std::chrono::steady_clock::time_point LogicFrameProfiler::now() const {
    return std::chrono::steady_clock::now();
}

double LogicFrameProfiler::millisecondsSince(std::chrono::steady_clock::time_point start) const {
    return std::chrono::duration<double, std::milli>(this->now() - start).count();
}

void LogicFrameProfiler::printFrame(double frameMilliseconds) const {
    std::string line = "[LogicProfile] frame " + std::to_string(this->frame);
    char number[64];
    std::snprintf(number, sizeof(number), ": %.2f ms", frameMilliseconds);
    line += number;
    double timedMilliseconds = 0.0;
    for (size_t part = 0; part < partNames.size(); ++part) {
        const double milliseconds = this->partMilliseconds.at(part);
        timedMilliseconds += milliseconds;
        if (milliseconds >= 0.05) {
            std::snprintf(number, sizeof(number), " %s=%.2f", std::string(partNames.at(part)).c_str(), milliseconds);
            line += number;
        }
    }
    std::snprintf(number, sizeof(number), " other=%.2f", std::max(0.0, frameMilliseconds - timedMilliseconds));
    line += number;
    std::printf("%s\n", line.c_str());

    std::vector<LogicFramePathRequest> slowestPathRequests = this->pathRequests;
    std::sort(slowestPathRequests.begin(),
              slowestPathRequests.end(),
              [](const LogicFramePathRequest& left, const LogicFramePathRequest& right) {
                  return left.milliseconds > right.milliseconds;
              });
    double pathMilliseconds = 0.0;
    for (const LogicFramePathRequest& pathRequest: slowestPathRequests) {
        pathMilliseconds += pathRequest.milliseconds;
    }
    if (!slowestPathRequests.empty()) {
        std::printf("[LogicProfile]   path queue: %zu requests, %.2f ms\n",
                    slowestPathRequests.size(),
                    pathMilliseconds);
    }
    for (size_t index = 0; index < slowestPathRequests.size() && index < printedPathRequests; ++index) {
        const LogicFramePathRequest& pathRequest = slowestPathRequests.at(index);
        std::string pathEnd = "no path";
        if (pathRequest.foundPath) {
            std::snprintf(number, sizeof(number), "path to %.0f,%.0f", pathRequest.pathEndX, pathRequest.pathEndY);
            pathEnd = number;
        }
        std::printf("[LogicProfile]     path %.2f ms, %d cells: %s #%u (player %d) from %.0f,%.0f to %.0f,%.0f: %s\n",
                    pathRequest.milliseconds,
                    pathRequest.cells,
                    pathRequest.objectName.c_str(),
                    pathRequest.objectID,
                    pathRequest.playerIndex,
                    pathRequest.fromX,
                    pathRequest.fromY,
                    pathRequest.goalX,
                    pathRequest.goalY,
                    pathEnd.c_str());
    }

    std::vector<std::pair<std::string, std::pair<double, int>>> slowestObjects(this->objectUpdates.begin(),
                                                                               this->objectUpdates.end());
    std::sort(slowestObjects.begin(), slowestObjects.end(), [](const auto& left, const auto& right) {
        if (left.second.first != right.second.first) {
            return left.second.first > right.second.first;
        }
        return left.first < right.first;
    });
    for (size_t index = 0; index < slowestObjects.size() && index < printedObjects; ++index) {
        const auto& objectUpdate = slowestObjects.at(index);
        if (objectUpdate.second.first < 0.5) {
            break;
        }
        std::printf("[LogicProfile]     updates %.2f ms, %d modules: %s\n",
                    objectUpdate.second.first,
                    objectUpdate.second.second,
                    objectUpdate.first.c_str());
    }
    std::fflush(stdout);
}
