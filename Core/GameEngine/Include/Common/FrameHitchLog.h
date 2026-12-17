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

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <thread>

// GeneralsX @feature fnc12 07/12/2026 The frame hitch log: every frame of the main loop that takes longer than a
// threshold is written to FrameHitches.log in the user data folder, with the time, the logic frame, how long it took
// and where the time went (the subsystems' update and draw, timed by SubsystemInterface::UPDATE()/DRAW(), and the
// named scopes of FrameHitchScope: the message pump, the frame pacer, file opens, ...). Every minute a summary line
// counts the frames and the hitches. Off by default; on with
//   -frameHitchLog [milliseconds]    (default 50)
// or FrameHitchLogMs = <milliseconds> in Options.ini (0 or missing: off). Made to find periodic stalls ("the game
// hitches every 10 seconds") on a player's machine: the log says which part of the frame took the time.
// Only the main thread is timed; scopes on other threads are ignored. When off, a scope costs one bool check.
class FrameHitchLog {
  public:
    using Clock = std::chrono::steady_clock;

    FrameHitchLog();

    ~FrameHitchLog();

    FrameHitchLog(const FrameHitchLog&) = delete;

    FrameHitchLog& operator=(const FrameHitchLog&) = delete;

    // -frameHitchLog: wins over Options.ini.
    void setCommandLineThreshold(std::uint32_t milliseconds);

    // FrameHitchLogMs in Options.ini (0: off), read with the other options.
    void setOptionsThreshold(std::uint32_t milliseconds);

    bool isEnabled() const;

    std::uint32_t getThresholdMilliseconds() const;

    // The path of the log, empty until the first frame opened it.
    const std::string& getPath() const;

    // The main loop's frame: begin at its top, end after the frame pacer. The log file is opened at the first
    // frame (the user data folder is known by then).
    void beginFrame();

    void endFrame(std::uint32_t logicFrame, bool inGame);

    // The time from here on is charged to `phase` until leavePhase(); returns the phase to give back to
    // leavePhase(). Only called by FrameHitchScope.
    std::string_view enterPhase(std::string_view phase);

    void leavePhase(std::string_view previousPhase);

    // A file open on the main thread and how long it took: the slowest of a frame is named in its line.
    void noteFileOpen(std::string_view fileName, Clock::duration duration);

    // Whether a scope on this thread is timed (enabled, a frame is running, the main thread).
    bool isTimingThisThread() const;

    // The summary of the whole run, then the file is closed.
    void close();

  private:
    struct PhaseTime {
        std::string_view phase;
        Clock::duration duration;
        std::uint32_t count;
    };

    static constexpr std::size_t maximumPhases = 64;

    void chargeCurrentPhase(Clock::time_point now);

    void open();

    void writeHitch(Clock::time_point now, Clock::duration frameDuration, std::uint32_t logicFrame, bool inGame);

    void writeSummary(Clock::time_point now, std::string_view kind);

    void writeTimestamp(Clock::time_point now);

    std::uint32_t commandLineThreshold;
    std::uint32_t optionsThreshold;
    bool commandLineSet;
    bool frameRunning;
    bool openFailed;
    std::FILE* file;
    std::string path;
    std::thread::id mainThread;

    Clock::time_point runStart;
    Clock::time_point frameStart;
    Clock::time_point phaseStart;
    Clock::time_point lastHitch;
    Clock::time_point lastSummary;
    std::string_view currentPhase;
    std::array<PhaseTime, maximumPhases> phaseTimes;
    std::size_t phaseCount;

    std::string slowestFileName;
    Clock::duration slowestFileDuration;
    std::uint32_t fileOpens;

    // Since the last summary, and for the whole run.
    std::uint64_t summaryFrames;
    std::uint64_t summaryHitches;
    Clock::duration summaryLongest;
    std::uint64_t runFrames;
    std::uint64_t runHitches;
    Clock::duration runLongest;
};

extern FrameHitchLog TheFrameHitchLog;
