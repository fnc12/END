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
// Reads DepotDownloader's output (its standard output and standard error together) as it comes and tells what it
// says: the QR code to show, a question to answer on its standard input, the download's progress, how it ended.
// The lines are from DepotDownloader 3.4.0 (Program.cs, Steam3Session.cs, ConsoleAuthenticator.cs,
// ContentDownloader.cs). The text is never kept or logged: the QR code is a login.

#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Common/DepotDownloaderEvent.h"

class DepotDownloaderOutputReader {
  public:
    // A piece of the output, as the pipe gives it: a line may come in parts, and a question comes without its end of
    // line (the tool waits for the answer on the same line).
    std::vector<DepotDownloaderEvent> read(std::string_view output);

  private:
    // A question and how long it is: the answer, and what the tool says after it, follow on the same line.
    struct Question {
        DepotDownloaderEvent asked;
        size_t length = 0;
    };

    void readLine(std::string_view line, std::vector<DepotDownloaderEvent>& events);

    void readQrLine(std::string_view line, std::vector<DepotDownloaderEvent>& events);

    // nullopt until the question is whole, up to its ": ".
    std::optional<Question> question(std::string_view text) const;

    std::optional<DepotDownloaderEvent> progress(std::string_view line) const;

    std::optional<DepotDownloaderEvent> failure(std::string_view line) const;

    // The modules of one QR line ("██" dark, two spaces light); nullopt when it is not one.
    std::optional<std::vector<bool>> qrRow(std::string_view line) const;

    std::string pendingText;
    bool pendingQuestionTold = false;
    size_t pendingQuestionLength = 0;

    bool readingQr = false;
    int qrSize = 0;
    std::vector<bool> qrModules;
};
