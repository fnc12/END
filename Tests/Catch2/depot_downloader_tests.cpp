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
// The DepotDownloader commands that download Zero Hour from the player's Steam account
// (Common/DepotDownloaderCommands.h) and the reading of its output (Common/DepotDownloaderOutputReader.h). The output
// lines are DepotDownloader 3.4.0's own; no tool is run.

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>
#include <vector>

#include "Common/DepotDownloaderCommands.h"
#include "Common/DepotDownloaderOutputReader.h"

namespace {
    DepotDownloaderEvent event(DepotDownloaderEventKind kind) {
        DepotDownloaderEvent depotDownloaderEvent;
        depotDownloaderEvent.kind = kind;
        return depotDownloaderEvent;
    }

    DepotDownloaderEvent progressEvent(double percent) {
        DepotDownloaderEvent depotDownloaderEvent = event(DepotDownloaderEventKind::progress);
        depotDownloaderEvent.percent = percent;
        return depotDownloaderEvent;
    }

    // QRCoder's AsciiQRCode.GetLineByLineGraphic(1): "██" a dark module, two spaces a light one, a line a row.
    std::string qrLines(const std::vector<std::vector<bool>>& rows) {
        std::string text;
        for (const std::vector<bool>& row: rows) {
            for (const bool dark: row) {
                text += dark ? "\xE2\x96\x88\xE2\x96\x88" : "  ";
            }
            text += "\n";
        }
        return text;
    }

    const std::vector<std::vector<bool>> qrRows = {
        {false, false, false, false},
        {false, true, true, false},
        {false, true, false, false},
        {false, false, false, false},
    };

    DepotDownloaderEvent qrEvent() {
        DepotDownloaderEvent depotDownloaderEvent = event(DepotDownloaderEventKind::qrCode);
        depotDownloaderEvent.qrSize = 4;
        for (const std::vector<bool>& row: qrRows) {
            depotDownloaderEvent.qrModules.insert(depotDownloaderEvent.qrModules.end(), row.begin(), row.end());
        }
        return depotDownloaderEvent;
    }
}

TEST_CASE("DepotDownloaderCommands", "[qrLogin]") {
    const DepotDownloaderCommands depotDownloaderCommands("/tools/DepotDownloader", "/tmp/end-steam-home");

    const SteamDownloadCommand steamDownloadCommand =
        depotDownloaderCommands.qrLogin("/Users/player/GeneralsX/GeneralsZH");

    REQUIRE(steamDownloadCommand.program == "/tools/DepotDownloader");
    REQUIRE(steamDownloadCommand.arguments == std::vector<std::string>{"-app",
                                                                       "2732960",
                                                                       "-os",
                                                                       "windows",
                                                                       "-dir",
                                                                       "/Users/player/GeneralsX/GeneralsZH",
                                                                       "-qr"});
    REQUIRE(steamDownloadCommand.homeFolder == "/tmp/end-steam-home");
}

TEST_CASE("DepotDownloaderCommands", "[passwordLogin]") {
    const DepotDownloaderCommands depotDownloaderCommands("/tools/DepotDownloader", "/tmp/end-steam-home");

    const SteamDownloadCommand steamDownloadCommand =
        depotDownloaderCommands.passwordLogin("player_name", "/home/player/GeneralsX/GeneralsZH");

    // The password is asked on the standard input: no -password in the command.
    REQUIRE(steamDownloadCommand.program == "/tools/DepotDownloader");
    REQUIRE(steamDownloadCommand.arguments == std::vector<std::string>{"-app",
                                                                       "2732960",
                                                                       "-os",
                                                                       "windows",
                                                                       "-dir",
                                                                       "/home/player/GeneralsX/GeneralsZH",
                                                                       "-username",
                                                                       "player_name"});
    REQUIRE(steamDownloadCommand.homeFolder == "/tmp/end-steam-home");
}

TEST_CASE("DepotDownloaderOutputReader", "[read]") {
    DepotDownloaderOutputReader depotDownloaderOutputReader;

    SECTION("lines that say nothing for the player") {
        REQUIRE(depotDownloaderOutputReader
                    .read("Connecting to Steam3... Done!\nLogging in with QR code...\nGot 12 licenses for account!\n"
                          "Processing depot 2732961\n")
                    .empty());
    }

    SECTION("the QR code, and its refresh") {
        const std::string output = "Logging in with QR code...\n"
                                   "Use the Steam Mobile App to sign in with this QR code:\n" +
                                   qrLines(qrRows) + "\nThe QR code has changed:\n" +
                                   "Use the Steam Mobile App to sign in with this QR code:\n" + qrLines(qrRows);

        REQUIRE(depotDownloaderOutputReader.read(output) == std::vector<DepotDownloaderEvent>{qrEvent(), qrEvent()});
    }

    SECTION("a QR code that comes in pieces") {
        const std::string output = "Use the Steam Mobile App to sign in with this QR code:\r\n" + qrLines(qrRows);
        std::vector<DepotDownloaderEvent> events;
        for (size_t position = 0; position < output.size(); position += 5) {
            const std::vector<DepotDownloaderEvent> piece =
                depotDownloaderOutputReader.read(std::string_view(output).substr(position, 5));
            events.insert(events.end(), piece.begin(), piece.end());
        }

        REQUIRE(events == std::vector<DepotDownloaderEvent>{qrEvent()});
    }

    SECTION("a QR code cut short is not shown, and the line after it is read") {
        const std::string output = "Use the Steam Mobile App to sign in with this QR code:\n" +
                                   qrLines({qrRows.at(0), qrRows.at(1)}) +
                                   "Failed to authenticate with Steam: Expired\n";

        REQUIRE(depotDownloaderOutputReader.read(output) ==
                std::vector<DepotDownloaderEvent>{event(DepotDownloaderEventKind::loginFailed)});
    }

    SECTION("a question waits on its line, and is told once") {
        const auto [question, kind] = GENERATE(
            std::pair{"Enter account password for \"player_name\": ", DepotDownloaderEventKind::askedForPassword},
            std::pair{"STEAM GUARD! Please enter your 2-factor auth code from your authenticator app: ",
                      DepotDownloaderEventKind::askedForAuthenticatorCode},
            std::pair{"Please enter your 2 factor auth code from your authenticator app: ",
                      DepotDownloaderEventKind::askedForAuthenticatorCode},
            std::pair{"STEAM GUARD! Please enter the auth code sent to the email at p***@mail.ru: ",
                      DepotDownloaderEventKind::askedForEmailCode},
            std::pair{"Please enter the authentication code sent to your email address: ",
                      DepotDownloaderEventKind::askedForEmailCode});

        REQUIRE(depotDownloaderOutputReader.read(question) == std::vector<DepotDownloaderEvent>{event(kind)});
        REQUIRE(depotDownloaderOutputReader.read("").empty());
        REQUIRE(depotDownloaderOutputReader.read("\n").empty());
        REQUIRE(depotDownloaderOutputReader.read("Logging 'player_name' into Steam3...\n").empty());
    }

    SECTION("the line after an answered code is read, though no end of line came after the answer") {
        const auto [question, asked] =
            GENERATE(std::pair{"STEAM GUARD! Please enter the auth code sent to the email at p***@mail.ru: ",
                               DepotDownloaderEventKind::askedForEmailCode},
                     std::pair{"STEAM GUARD! Please enter your 2-factor auth code from your authenticator app: ",
                               DepotDownloaderEventKind::askedForAuthenticatorCode});

        REQUIRE(depotDownloaderOutputReader.read(question) == std::vector<DepotDownloaderEvent>{event(asked)});

        SECTION("the code was wrong, and the tool asks again") {
            REQUIRE(depotDownloaderOutputReader.read(
                        std::string("The previous 2-factor auth code you have provided is incorrect.\n") + question) ==
                    std::vector<DepotDownloaderEvent>{event(DepotDownloaderEventKind::wrongCode), event(asked)});
        }

        SECTION("Steam turned the login down") {
            REQUIRE(depotDownloaderOutputReader.read("Unable to login to Steam3: InvalidLoginAuthCode\n") ==
                    std::vector<DepotDownloaderEvent>{event(DepotDownloaderEventKind::wrongCode)});
        }

        SECTION("the game is not on the account") {
            REQUIRE(depotDownloaderOutputReader.read(
                        "App 2732960 (Command & Conquer Generals Zero Hour) is not available from this account.\n") ==
                    std::vector<DepotDownloaderEvent>{event(DepotDownloaderEventKind::notOwned)});
        }
    }

    SECTION("a question and what came after it, in one piece") {
        REQUIRE(depotDownloaderOutputReader.read(
                    "STEAM GUARD! Please enter the auth code sent to the email at p***@mail.ru: "
                    "The previous 2-factor auth code you have provided is incorrect.\n") ==
                std::vector<DepotDownloaderEvent>{event(DepotDownloaderEventKind::askedForEmailCode),
                                                  event(DepotDownloaderEventKind::wrongCode)});
    }

    SECTION("a question that comes in pieces is told once it is whole") {
        REQUIRE(depotDownloaderOutputReader.read("Enter account password for ").empty());
        REQUIRE(depotDownloaderOutputReader.read("\"player_name\": ") ==
                std::vector<DepotDownloaderEvent>{event(DepotDownloaderEventKind::askedForPassword)});
        REQUIRE(depotDownloaderOutputReader.read("\nLogging 'player_name' into Steam3...\n").empty());
    }

    SECTION("a question that comes as a whole line") {
        REQUIRE(depotDownloaderOutputReader.read("Enter account password for \"player_name\": \n") ==
                std::vector<DepotDownloaderEvent>{event(DepotDownloaderEventKind::askedForPassword)});
    }

    SECTION("the download's progress") {
        REQUIRE(depotDownloaderOutputReader.read(" 00.42% /Users/player/GeneralsX/GeneralsZH/INIZH.big\n"
                                                 " 57.08% /Users/player/GeneralsX/GeneralsZH/W3DZH.big\n"
                                                 "100.00% /Users/player/GeneralsX/GeneralsZH/WindowZH.big\n") ==
                std::vector<DepotDownloaderEvent>{progressEvent(0.42), progressEvent(57.08), progressEvent(100)});
    }

    SECTION("lines that only look like progress") {
        const std::string line = GENERATE(std::string(" 12.5% file\n"),
                                          std::string("1234.00% file\n"),
                                          std::string("12.34%file\n"),
                                          std::string(".50% file\n"),
                                          std::string("Depot 2732961 - Downloaded 10 bytes (20 bytes uncompressed)\n"));

        REQUIRE(depotDownloaderOutputReader.read(line).empty());
    }

    SECTION("how it ends") {
        const auto [line, kind] = GENERATE(
            std::pair{"Total downloaded: 100 bytes (200 bytes uncompressed) from 2 depots\n",
                      DepotDownloaderEventKind::finished},
            std::pair{"App 2732960 (Command & Conquer Generals Zero Hour) is not available from this account.\n",
                      DepotDownloaderEventKind::notOwned},
            std::pair{"Depot 2732961 is not available from this account.\n", DepotDownloaderEventKind::notOwned},
            std::pair{"Failed to authenticate with Steam: InvalidPassword\n", DepotDownloaderEventKind::wrongPassword},
            std::pair{"Unable to login to Steam3: InvalidPassword\n", DepotDownloaderEventKind::wrongPassword},
            std::pair{"Unable to login to Steam3: InvalidLoginAuthCode\n", DepotDownloaderEventKind::wrongCode},
            std::pair{"Unable to login to Steam3: TwoFactorCodeMismatch\n", DepotDownloaderEventKind::wrongCode},
            std::pair{"The previous 2-factor auth code you have provided is incorrect.\n",
                      DepotDownloaderEventKind::wrongCode},
            std::pair{"Unable to login to Steam3: ServiceUnavailable\n", DepotDownloaderEventKind::loginFailed},
            std::pair{"STEAM GUARD! Use the Steam Mobile App to confirm your sign in...\n",
                      DepotDownloaderEventKind::confirmOnPhone},
            std::pair{"Could not connect to Steam after 10 tries\n", DepotDownloaderEventKind::networkFailed},
            std::pair{"Failed to find any server with chunk 0a1b for depot 2732961. Aborting.\n",
                      DepotDownloaderEventKind::networkFailed},
            std::pair{"Error: Unable to create install directories!\n", DepotDownloaderEventKind::diskFailed},
            std::pair{"Failed to allocate file /x/INIZH.big: No space left on device\n",
                      DepotDownloaderEventKind::diskFailed});

        REQUIRE(depotDownloaderOutputReader.read(line) == std::vector<DepotDownloaderEvent>{event(kind)});
    }
}
