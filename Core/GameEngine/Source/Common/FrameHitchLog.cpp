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

// GeneralsX @feature fnc12 07/12/2026 The frame hitch log (see FrameHitchLog.h).

#include "PreRTS.h"  // This must go first in EVERY cpp file in the GameEngine

#include "Common/FrameHitchLog.h"

#include "Common/GlobalData.h"

#include <algorithm>
#include <ctime>

FrameHitchLog TheFrameHitchLog;

namespace {
    constexpr std::string_view unscopedPhase = "Other";

    double toMilliseconds(FrameHitchLog::Clock::duration duration) {
        return std::chrono::duration<double, std::milli>(duration).count();
    }

    double toSeconds(FrameHitchLog::Clock::duration duration) {
        return std::chrono::duration<double>(duration).count();
    }

    // typeid names: "class W3DDisplay" (MSVC) or "10W3DDisplay" (GCC, Clang) -> "W3DDisplay".
    std::string_view readablePhase(std::string_view phase) {
        constexpr std::string_view classPrefix = "class ";
        if (phase.substr(0, classPrefix.size()) == classPrefix) {
            phase.remove_prefix(classPrefix.size());
        }
        while (!phase.empty() && phase.front() >= '0' && phase.front() <= '9') {
            phase.remove_prefix(1);
        }
        return phase;
    }
}

FrameHitchLog::FrameHitchLog() :
    commandLineThreshold(0), optionsThreshold(0), commandLineSet(false), frameRunning(false), openFailed(false),
    file(nullptr), currentPhase(unscopedPhase), phaseTimes(), phaseCount(0),
    slowestFileDuration(Clock::duration::zero()), fileOpens(0), summaryFrames(0), summaryHitches(0),
    summaryLongest(Clock::duration::zero()), runFrames(0), runHitches(0), runLongest(Clock::duration::zero()) {}

FrameHitchLog::~FrameHitchLog() {
    close();
}

void FrameHitchLog::setCommandLineThreshold(std::uint32_t milliseconds) {
    this->commandLineThreshold = milliseconds;
    this->commandLineSet = true;
}

void FrameHitchLog::setOptionsThreshold(std::uint32_t milliseconds) {
    this->optionsThreshold = milliseconds;
}

bool FrameHitchLog::isEnabled() const {
    return getThresholdMilliseconds() > 0 && !this->openFailed;
}

std::uint32_t FrameHitchLog::getThresholdMilliseconds() const {
    if (this->commandLineSet) {
        return this->commandLineThreshold;
    }
    return this->optionsThreshold;
}

const std::string& FrameHitchLog::getPath() const {
    return this->path;
}

bool FrameHitchLog::isTimingThisThread() const {
    return this->frameRunning && std::this_thread::get_id() == this->mainThread;
}

void FrameHitchLog::open() {
    if (TheGlobalData == nullptr) {
        return;
    }
    this->path = TheGlobalData->getPath_UserData().str();
    this->path += "FrameHitches.log";
    this->file = std::fopen(this->path.c_str(), "a");
    if (this->file == nullptr) {
        std::fprintf(stderr, "FrameHitchLog: cannot write %s\n", this->path.c_str());
        this->openFailed = true;
        return;
    }
    this->mainThread = std::this_thread::get_id();
    this->runStart = Clock::now();
    this->lastHitch = this->runStart;
    this->lastSummary = this->runStart;
    writeTimestamp(this->runStart);
    std::fprintf(this->file, "start threshold=%ums\n", getThresholdMilliseconds());
    std::fflush(this->file);
    std::fprintf(stderr, "FrameHitchLog: frames over %ums go to %s\n", getThresholdMilliseconds(), this->path.c_str());
}

void FrameHitchLog::beginFrame() {
    if (!isEnabled()) {
        return;
    }
    if (this->file == nullptr) {
        open();
        if (this->file == nullptr) {
            return;
        }
    }
    const Clock::time_point now = Clock::now();
    this->frameStart = now;
    this->phaseStart = now;
    this->currentPhase = unscopedPhase;
    this->phaseCount = 0;
    this->fileOpens = 0;
    this->slowestFileDuration = Clock::duration::zero();
    this->slowestFileName.clear();
    this->frameRunning = true;
}

void FrameHitchLog::chargeCurrentPhase(Clock::time_point now) {
    const Clock::duration elapsed = now - this->phaseStart;
    this->phaseStart = now;
    for (std::size_t index = 0; index < this->phaseCount; ++index) {
        PhaseTime& phaseTime = this->phaseTimes.at(index);
        if (phaseTime.phase == this->currentPhase) {
            phaseTime.duration += elapsed;
            return;
        }
    }
    if (this->phaseCount < this->phaseTimes.size()) {
        this->phaseTimes.at(this->phaseCount) = PhaseTime{this->currentPhase, elapsed, 0};
        ++this->phaseCount;
    }
}

std::string_view FrameHitchLog::enterPhase(std::string_view phase) {
    chargeCurrentPhase(Clock::now());
    const std::string_view previousPhase = this->currentPhase;
    this->currentPhase = phase;
    return previousPhase;
}

void FrameHitchLog::leavePhase(std::string_view previousPhase) {
    chargeCurrentPhase(Clock::now());
    for (std::size_t index = 0; index < this->phaseCount; ++index) {
        PhaseTime& phaseTime = this->phaseTimes.at(index);
        if (phaseTime.phase == this->currentPhase) {
            ++phaseTime.count;
            break;
        }
    }
    this->currentPhase = previousPhase;
}

void FrameHitchLog::noteFileOpen(std::string_view fileName, Clock::duration duration) {
    if (!isTimingThisThread()) {
        return;
    }
    ++this->fileOpens;
    if (duration > this->slowestFileDuration) {
        this->slowestFileDuration = duration;
        this->slowestFileName.assign(fileName.data(), fileName.size());
    }
}

void FrameHitchLog::endFrame(std::uint32_t logicFrame, bool inGame) {
    if (!this->frameRunning) {
        return;
    }
    const Clock::time_point now = Clock::now();
    chargeCurrentPhase(now);
    this->frameRunning = false;
    const Clock::duration frameDuration = now - this->frameStart;

    ++this->summaryFrames;
    ++this->runFrames;
    this->summaryLongest = std::max(this->summaryLongest, frameDuration);
    this->runLongest = std::max(this->runLongest, frameDuration);
    if (frameDuration >= std::chrono::milliseconds(getThresholdMilliseconds())) {
        ++this->summaryHitches;
        ++this->runHitches;
        writeHitch(now, frameDuration, logicFrame, inGame);
    }
    if (now - this->lastSummary >= std::chrono::seconds(60)) {
        writeSummary(now, "minute");
        this->lastSummary = now;
        this->summaryFrames = 0;
        this->summaryHitches = 0;
        this->summaryLongest = Clock::duration::zero();
    }
}

void FrameHitchLog::writeTimestamp(Clock::time_point now) {
    const std::chrono::system_clock::time_point wallClock = std::chrono::system_clock::now();
    const std::time_t seconds = std::chrono::system_clock::to_time_t(wallClock);
    const long long milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(wallClock.time_since_epoch()).count() % 1000;
    std::array<char, 32> text{};
    const std::tm* localTime = std::localtime(&seconds);
    if (localTime == nullptr || std::strftime(text.data(), text.size(), "%Y-%m-%d %H:%M:%S", localTime) == 0) {
        text.at(0) = '\0';
    }
    std::fprintf(this->file, "%s.%03lld t=%.3f ", text.data(), milliseconds, toSeconds(now - this->runStart));
}

void FrameHitchLog::writeHitch(Clock::time_point now,
                               Clock::duration frameDuration,
                               std::uint32_t logicFrame,
                               bool inGame) {
    std::sort(this->phaseTimes.begin(),
              this->phaseTimes.begin() + this->phaseCount,
              [](const PhaseTime& left, const PhaseTime& right) {
                  return left.duration > right.duration;
              });

    writeTimestamp(now);
    std::fprintf(this->file,
                 "hitch frame=%u ms=%.1f since_last=%.2fs %s |",
                 logicFrame,
                 toMilliseconds(frameDuration),
                 toSeconds(now - this->lastHitch),
                 inGame ? "game" : "shell");
    this->lastHitch = now;
    // The phases that took a millisecond or more, longest first, at least the first three.
    for (std::size_t index = 0; index < this->phaseCount; ++index) {
        const PhaseTime& phaseTime = this->phaseTimes.at(index);
        if (index >= 3 && phaseTime.duration < std::chrono::milliseconds(1)) {
            break;
        }
        const std::string_view phase = readablePhase(phaseTime.phase);
        std::fprintf(this->file,
                     " %.*s=%.1f",
                     static_cast<int>(phase.size()),
                     phase.data(),
                     toMilliseconds(phaseTime.duration));
    }
    if (this->fileOpens > 0) {
        std::fprintf(this->file,
                     " | file_opens=%u slowest=%.1fms %s",
                     this->fileOpens,
                     toMilliseconds(this->slowestFileDuration),
                     this->slowestFileName.c_str());
    }
    std::fputc('\n', this->file);
    std::fflush(this->file);
}

void FrameHitchLog::writeSummary(Clock::time_point now, std::string_view kind) {
    const bool run = kind == "run";
    const std::uint64_t frames = run ? this->runFrames : this->summaryFrames;
    const std::uint64_t hitches = run ? this->runHitches : this->summaryHitches;
    const Clock::duration longest = run ? this->runLongest : this->summaryLongest;
    writeTimestamp(now);
    std::fprintf(this->file,
                 "summary %.*s frames=%llu hitches=%llu longest_ms=%.1f\n",
                 static_cast<int>(kind.size()),
                 kind.data(),
                 static_cast<unsigned long long>(frames),
                 static_cast<unsigned long long>(hitches),
                 toMilliseconds(longest));
    std::fflush(this->file);
}

void FrameHitchLog::close() {
    if (this->file == nullptr) {
        return;
    }
    writeSummary(Clock::now(), "run");
    std::fclose(this->file);
    this->file = nullptr;
    this->frameRunning = false;
}
