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
// Reads DepotDownloader's output (Common/DepotDownloaderOutputReader.h).

#include "Common/DepotDownloaderOutputReader.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <utility>

namespace {
    bool contains(std::string_view text, std::string_view part) {
        return text.find(part) != std::string_view::npos;
    }

    DepotDownloaderEvent event(DepotDownloaderEventKind kind) {
        DepotDownloaderEvent depotDownloaderEvent;
        depotDownloaderEvent.kind = kind;
        return depotDownloaderEvent;
    }

    constexpr std::string_view qrTitle = "Use the Steam Mobile App to sign in with this QR code:";
    constexpr std::string_view darkModule = "\xE2\x96\x88\xE2\x96\x88";
    constexpr std::string_view lightModule = "  ";
}

std::vector<DepotDownloaderEvent> DepotDownloaderOutputReader::read(std::string_view output) {
    std::vector<DepotDownloaderEvent> events;
    for (const char character: output) {
        if (character != '\n') {
            this->pendingText.push_back(character);
            continue;
        }
        std::string_view line = this->pendingText;
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }
        // The question was told while the tool waited on its line. The answer has no echo through a pipe, and after a
        // Steam Guard code no end of line either, so the rest of the line is what the tool said next.
        if (this->pendingQuestionTold) {
            line.remove_prefix(std::min(this->pendingQuestionLength, line.size()));
        }
        if (!this->pendingQuestionTold || !line.empty()) {
            this->readLine(line, events);
        }
        this->pendingText.clear();
        this->pendingQuestionTold = false;
        this->pendingQuestionLength = 0;
    }
    if (!this->pendingText.empty() && !this->pendingQuestionTold && !this->readingQr) {
        if (std::optional<Question> asked = this->question(this->pendingText)) {
            events.push_back(asked->asked);
            this->pendingQuestionTold = true;
            this->pendingQuestionLength = asked->length;
        }
    }
    return events;
}

void DepotDownloaderOutputReader::readLine(std::string_view line, std::vector<DepotDownloaderEvent>& events) {
    if (this->readingQr) {
        this->readQrLine(line, events);
        return;
    }
    if (contains(line, qrTitle)) {
        this->readingQr = true;
        this->qrSize = 0;
        this->qrModules.clear();
        return;
    }
    if (std::optional<Question> asked = this->question(line)) {
        events.push_back(asked->asked);
        if (asked->length < line.size()) {
            this->readLine(line.substr(asked->length), events);
        }
        return;
    }
    if (std::optional<DepotDownloaderEvent> downloaded = this->progress(line)) {
        events.push_back(*downloaded);
        return;
    }
    if (std::optional<DepotDownloaderEvent> failed = this->failure(line)) {
        events.push_back(*failed);
        return;
    }
    if (contains(line, "Use the Steam Mobile App to confirm your sign in")) {
        events.push_back(event(DepotDownloaderEventKind::confirmOnPhone));
        return;
    }
    if (contains(line, "The previous 2-factor auth code you have provided is incorrect")) {
        events.push_back(event(DepotDownloaderEventKind::wrongCode));
        return;
    }
    if (line.starts_with("Total downloaded: ")) {
        events.push_back(event(DepotDownloaderEventKind::finished));
    }
}

void DepotDownloaderOutputReader::readQrLine(std::string_view line, std::vector<DepotDownloaderEvent>& events) {
    std::optional<std::vector<bool>> row = this->qrRow(line);
    // The first line is the quiet zone: its width is the code's size, and the code is square.
    if (!row || row->empty() || (this->qrSize != 0 && static_cast<int>(row->size()) != this->qrSize)) {
        this->readingQr = false;
        this->readLine(line, events);
        return;
    }
    if (this->qrSize == 0) {
        this->qrSize = static_cast<int>(row->size());
    }
    this->qrModules.insert(this->qrModules.end(), row->begin(), row->end());
    if (static_cast<int>(this->qrModules.size()) == this->qrSize * this->qrSize) {
        DepotDownloaderEvent qrEvent = event(DepotDownloaderEventKind::qrCode);
        qrEvent.qrSize = this->qrSize;
        qrEvent.qrModules = std::move(this->qrModules);
        events.push_back(std::move(qrEvent));
        this->readingQr = false;
        this->qrSize = 0;
        this->qrModules.clear();
    }
}

std::optional<DepotDownloaderOutputReader::Question>
DepotDownloaderOutputReader::question(std::string_view text) const {
    // Program.cs and ConsoleAuthenticator.cs ask in their own words.
    constexpr std::array<std::pair<std::string_view, DepotDownloaderEventKind>, 3> codeQuestions{{
        {"auth code from your authenticator app", DepotDownloaderEventKind::askedForAuthenticatorCode},
        {"authentication code sent to your email address", DepotDownloaderEventKind::askedForEmailCode},
        {"auth code sent to the email", DepotDownloaderEventKind::askedForEmailCode},
    }};
    DepotDownloaderEventKind kind = DepotDownloaderEventKind::askedForPassword;
    size_t start = text.starts_with("Enter account password for ") ? 0 : std::string_view::npos;
    for (const auto& [words, codeKind]: codeQuestions) {
        if (start != std::string_view::npos) {
            break;
        }
        start = text.find(words);
        kind = codeKind;
    }
    if (start == std::string_view::npos) {
        return std::nullopt;
    }
    const size_t end = text.find(": ", start);
    if (end == std::string_view::npos) {
        return std::nullopt;
    }
    Question asked;
    asked.asked = event(kind);
    asked.length = end + 2;
    return asked;
}

std::optional<DepotDownloaderEvent> DepotDownloaderOutputReader::progress(std::string_view line) const {
    // "{0,6:#00.00}% {1}": " 12.34% /path/file", "100.00% /path/file"; the invariant culture's point.
    size_t position = 0;
    while (position < line.size() && line.at(position) == ' ') {
        ++position;
    }
    int whole = 0;
    size_t wholeDigits = 0;
    while (position < line.size() && std::isdigit(static_cast<unsigned char>(line.at(position)))) {
        whole = whole * 10 + (line.at(position) - '0');
        ++wholeDigits;
        ++position;
    }
    if (wholeDigits == 0 || wholeDigits > 3 || line.substr(position, 1) != ".") {
        return std::nullopt;
    }
    ++position;
    if (position + 3 > line.size() || !std::isdigit(static_cast<unsigned char>(line.at(position))) ||
        !std::isdigit(static_cast<unsigned char>(line.at(position + 1))) || line.substr(position + 2, 2) != "% ") {
        return std::nullopt;
    }
    const int hundredths = (line.at(position) - '0') * 10 + (line.at(position + 1) - '0');
    DepotDownloaderEvent progressEvent = event(DepotDownloaderEventKind::progress);
    progressEvent.percent = whole + hundredths / 100.0;
    return progressEvent;
}

std::optional<DepotDownloaderEvent> DepotDownloaderOutputReader::failure(std::string_view line) const {
    if (contains(line, "is not available from this account")) {
        return event(DepotDownloaderEventKind::notOwned);
    }
    if (line.starts_with("Unable to login to Steam3: ") || line.starts_with("Failed to authenticate with Steam: ")) {
        if (contains(line, "InvalidPassword")) {
            return event(DepotDownloaderEventKind::wrongPassword);
        }
        if (contains(line, "InvalidLoginAuthCode") || contains(line, "TwoFactorCodeMismatch")) {
            return event(DepotDownloaderEventKind::wrongCode);
        }
        return event(DepotDownloaderEventKind::loginFailed);
    }
    if (line.starts_with("Could not connect to Steam after ") ||
        line.starts_with("Failed to find any server with chunk")) {
        return event(DepotDownloaderEventKind::networkFailed);
    }
    if (line.starts_with("Error: Unable to create install directories") ||
        line.starts_with("Failed to allocate file") || line.starts_with("Failed to resize file")) {
        return event(DepotDownloaderEventKind::diskFailed);
    }
    return std::nullopt;
}

std::optional<std::vector<bool>> DepotDownloaderOutputReader::qrRow(std::string_view line) const {
    std::vector<bool> row;
    while (!line.empty()) {
        if (line.starts_with(darkModule)) {
            row.push_back(true);
            line.remove_prefix(darkModule.size());
        } else if (line.starts_with(lightModule)) {
            row.push_back(false);
            line.remove_prefix(lightModule.size());
        } else {
            return std::nullopt;
        }
    }
    return row;
}
