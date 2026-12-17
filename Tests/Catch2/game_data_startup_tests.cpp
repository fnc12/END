// GeneralsX @feature fnc12 10/12/2026 Which Zero Hour folder the game starts with (Common/GameDataStartupFlow.h): the
// remembered folder, the found one, the player's answer in the "Where is Zero Hour?" dialog and the "Can't find the
// Zero Hour files" one; the check of a picked folder (Common/GameDataFolderCheck.h), the settings file
// (Common/GameDataSettings.h) and the dialog's words (Common/GameDataPromptTexts.h). A fake system and a fake dialog:
// no game data, no window.

#include <catch2/catch_test_macros.hpp>

#include <deque>

#include "Common/GameDataFolderCheck.h"
#include "Common/GameDataPathText.h"
#include "Common/GameDataPromptTexts.h"
#include "Common/GameDataSettings.h"
#include "Common/GameDataStartupFlow.h"
#include "FakeGameDataSystem.h"

namespace {
    // The player's answers, in order; every question asked is kept.
    class FakeGameDataPrompt : public GameDataPrompt {
      public:
        std::optional<std::string> askForFolder(const GameDataQuestion& gameDataQuestion) override {
            this->questions.push_back(gameDataQuestion);
            if (this->answers.empty()) {
                return std::nullopt;
            }
            std::optional<std::string> answer = this->answers.front();
            this->answers.pop_front();
            return answer;
        }

        std::string systemLanguage() const override {
            return this->language;
        }

        std::deque<std::optional<std::string>> answers;
        std::vector<GameDataQuestion> questions;
        std::string language = "en-US";
    };

    constexpr const char* macSettingsFile = "/Users/player/Library/Application Support/END/Settings.ini";

    FakeGameDataSystem macSystem() {
        FakeGameDataSystem fakeGameDataSystem;
        fakeGameDataSystem.environment["HOME"] = "/Users/player";
        fakeGameDataSystem.executableFolder = "/Applications/END.app/Contents/MacOS";
        return fakeGameDataSystem;
    }

    bool contains(std::string_view text, std::string_view part) {
        return text.find(part) != std::string_view::npos;
    }

    bool hasLongDash(std::string_view utf8) {
        // U+2014 and U+2013 in UTF-8.
        return contains(utf8, "\xE2\x80\x94") || contains(utf8, "\xE2\x80\x93");
    }
}

TEST_CASE("GameDataPathText joins and splits paths", "[game_data_startup]") {
    const GameDataPathText pathText;
    CHECK(pathText.join("/games", "ZH") == "/games/ZH");
    CHECK(pathText.join("/games/", "ZH") == "/games/ZH");
    CHECK(pathText.join("C:\\Games\\", "ZH") == "C:\\Games\\ZH");
    CHECK(pathText.join("C:\\Games", "ZH") == "C:\\Games\\ZH");
    CHECK(pathText.join("C:/Games", "ZH") == "C:/Games/ZH");
    CHECK(pathText.parent("/games/Zero Hour/") == "/games");
    CHECK(pathText.parent("/games") == "/");
    CHECK(pathText.parent("/") == "");
    CHECK(pathText.parent("games") == "");
    CHECK(pathText.parent("C:\\Games") == "C:\\");
    CHECK(pathText.parent("C:\\Games\\Zero Hour") == "C:\\Games");
    CHECK(pathText.name("/games/Zero Hour/") == "Zero Hour");
    CHECK(pathText.name("C:\\Games\\steamapps") == "steamapps");
}

TEST_CASE("GameDataFolderCheck says which archives a folder lacks", "[game_data_startup]") {
    FakeGameDataSystem fakeGameDataSystem = macSystem();
    const GameDataFolderCheck gameDataFolderCheck(fakeGameDataSystem);

    SECTION("Zero Hour's folder lacks nothing") {
        fakeGameDataSystem.addWholeZeroHour("/games/ZH");
        CHECK(gameDataFolderCheck.missingFiles("/games/ZH").empty());
    }

    SECTION("an empty folder lacks every archive, INIZH.big first") {
        const std::vector<std::string> missing = gameDataFolderCheck.missingFiles("/games/empty");
        REQUIRE(missing.size() == 6);
        CHECK(missing.at(0) == "INIZH.big");
    }

    SECTION("a folder with only INIZH.big lacks the others") {
        fakeGameDataSystem.addZeroHour("/games/half");
        const std::vector<std::string> missing = gameDataFolderCheck.missingFiles("/games/half");
        CHECK(missing ==
              std::vector<std::string>{"W3DZH.big", "TexturesZH.big", "TerrainZH.big", "WindowZH.big", "MapsZH.big"});
    }

    SECTION("archives named in lower case count (Linux tells the cases apart)") {
        for (const char* archive:
             {"inizh.big", "w3dzh.big", "textureszh.big", "terrainzh.big", "windowzh.big", "mapszh.big"}) {
            fakeGameDataSystem.files[std::string("/games/lower/") + archive] = "";
        }
        CHECK(gameDataFolderCheck.missingFiles("/games/lower").empty());
    }
}

TEST_CASE("GameDataFolderCheck finds the Zero Hour folder the player meant", "[game_data_startup]") {
    FakeGameDataSystem fakeGameDataSystem = macSystem();
    const GameDataFolderCheck gameDataFolderCheck(fakeGameDataSystem);
    const std::string steamGame = "/steam/steamapps/common/Command & Conquer Generals - Zero Hour";
    fakeGameDataSystem.addWholeZeroHour(steamGame);
    fakeGameDataSystem.addFolder(steamGame + "/Data");
    fakeGameDataSystem.addFolder("/steam/steamapps/common/Other Game");

    SECTION("the game's folder itself, with or without a separator at the end") {
        CHECK(gameDataFolderCheck.resolve(steamGame).zeroHourPath == steamGame);
        CHECK(gameDataFolderCheck.resolve(steamGame + "/").zeroHourPath == steamGame);
        CHECK(gameDataFolderCheck.resolve(steamGame).holdsZeroHourData());
    }

    SECTION("the folder it is in (Steam's common)") {
        const GameDataFolderChoice choice = gameDataFolderCheck.resolve("/steam/steamapps/common");
        CHECK(choice.holdsZeroHourData());
        CHECK(choice.zeroHourPath == steamGame);
    }

    SECTION("a Steam library, Steam itself or its steamapps folder") {
        CHECK(gameDataFolderCheck.resolve("/steam").zeroHourPath == steamGame);
        CHECK(gameDataFolderCheck.resolve("/steam/steamapps").zeroHourPath == steamGame);
    }

    SECTION("a folder inside the game's folder") {
        CHECK(gameDataFolderCheck.resolve(steamGame + "/Data").zeroHourPath == steamGame);
    }

    SECTION("a folder without Zero Hour: the picked folder with everything it lacks") {
        const GameDataFolderChoice choice = gameDataFolderCheck.resolve("/Users/player/Documents");
        CHECK_FALSE(choice.holdsZeroHourData());
        CHECK(choice.zeroHourPath == "/Users/player/Documents");
        CHECK(choice.missingFiles.size() == 6);
    }

    SECTION("a damaged copy: the folder with INIZH.big and what it lacks") {
        fakeGameDataSystem.addZeroHour("/games/broken/ZH");
        fakeGameDataSystem.addFolder("/games/broken/ZH");
        const GameDataFolderChoice choice = gameDataFolderCheck.resolve("/games/broken");
        CHECK_FALSE(choice.holdsZeroHourData());
        CHECK(choice.zeroHourPath == "/games/broken/ZH");
        CHECK(choice.missingFiles.size() == 5);
    }

    SECTION("no folder at all") {
        CHECK_FALSE(gameDataFolderCheck.resolve("").holdsZeroHourData());
    }
}

TEST_CASE("GameDataSettings keeps its file in the per-user settings folder", "[game_data_startup]") {
    FakeGameDataSystem fakeGameDataSystem;

    SECTION("macOS: Application Support") {
        fakeGameDataSystem.environment["HOME"] = "/Users/player";
        CHECK(GameDataSettings(fakeGameDataSystem, GameDataPlatform::macOSSystem).filePath() == macSettingsFile);
    }

    SECTION("Windows: APPDATA, else the profile's AppData\\Roaming") {
        fakeGameDataSystem.environment["USERPROFILE"] = "C:\\Users\\player";
        CHECK(GameDataSettings(fakeGameDataSystem, GameDataPlatform::windowsSystem).filePath() ==
              "C:\\Users\\player\\AppData\\Roaming\\END\\Settings.ini");
        fakeGameDataSystem.environment["APPDATA"] = "C:\\Users\\player\\AppData\\Roaming";
        CHECK(GameDataSettings(fakeGameDataSystem, GameDataPlatform::windowsSystem).filePath() ==
              "C:\\Users\\player\\AppData\\Roaming\\END\\Settings.ini");
    }

    SECTION("Linux: XDG_CONFIG_HOME (the Flatpak's own), else ~/.config") {
        fakeGameDataSystem.environment["HOME"] = "/home/player";
        CHECK(GameDataSettings(fakeGameDataSystem, GameDataPlatform::linuxSystem).filePath() ==
              "/home/player/.config/END/Settings.ini");
        fakeGameDataSystem.environment["XDG_CONFIG_HOME"] = "/home/player/.var/app/studio.fnc.END/config";
        CHECK(GameDataSettings(fakeGameDataSystem, GameDataPlatform::linuxSystem).filePath() ==
              "/home/player/.var/app/studio.fnc.END/config/END/Settings.ini");
    }

    SECTION("no home folder: no file") {
        CHECK(GameDataSettings(fakeGameDataSystem, GameDataPlatform::linuxSystem).filePath().empty());
        CHECK_FALSE(
            GameDataSettings(fakeGameDataSystem, GameDataPlatform::linuxSystem).rememberZeroHourPath("/games/ZH"));
    }
}

TEST_CASE("GameDataSettings reads and writes the remembered path", "[game_data_startup]") {
    FakeGameDataSystem fakeGameDataSystem = macSystem();
    const GameDataSettings gameDataSettings(fakeGameDataSystem, GameDataPlatform::macOSSystem);

    SECTION("no file: nothing remembered; remembering writes the file") {
        CHECK_FALSE(gameDataSettings.rememberedZeroHourPath());
        REQUIRE(gameDataSettings.rememberZeroHourPath("/Users/player/Games/Zero Hour"));
        CHECK(fakeGameDataSystem.files.at(macSettingsFile) ==
              "[GameData]\nZeroHourPath=/Users/player/Games/Zero Hour\n");
        CHECK(gameDataSettings.rememberedZeroHourPath() == std::optional<std::string>("/Users/player/Games/Zero Hour"));
    }

    SECTION("the path is replaced and the other lines stay") {
        fakeGameDataSystem.files[macSettingsFile] =
            "; mine\r\n[Other]\nKey=1\n[gamedata]\nzerohourpath = /old\nMore=2\n";
        REQUIRE(gameDataSettings.rememberZeroHourPath("/new"));
        CHECK(fakeGameDataSystem.files.at(macSettingsFile) ==
              "; mine\n[Other]\nKey=1\n[gamedata]\nZeroHourPath=/new\nMore=2\n");
    }

    SECTION("a section without the path gets it at its end") {
        const std::string text = gameDataSettings.textWithZeroHourPath("[GameData]\nMore=2\n[Other]\nKey=1\n", "/new");
        CHECK(text == "[GameData]\nMore=2\nZeroHourPath=/new\n[Other]\nKey=1\n");
        CHECK(gameDataSettings.zeroHourPathInText(text) == std::optional<std::string>("/new"));
    }

    SECTION("a file without the section gets one") {
        CHECK(gameDataSettings.textWithZeroHourPath("[Other]\nKey=1\n", "/new") ==
              "[Other]\nKey=1\n\n[GameData]\nZeroHourPath=/new\n");
    }

    SECTION("the key of another section, or an empty value, is no path") {
        CHECK_FALSE(gameDataSettings.zeroHourPathInText("[Other]\nZeroHourPath=/games\n"));
        CHECK_FALSE(gameDataSettings.zeroHourPathInText("[GameData]\nZeroHourPath=\n"));
    }

    SECTION("Windows paths and spaces stay as they are") {
        CHECK(gameDataSettings.zeroHourPathInText(
                  "[GameData]\r\nZeroHourPath=C:\\Program Files (x86)\\EA Games\\Zero Hour\r\n") ==
              std::optional<std::string>("C:\\Program Files (x86)\\EA Games\\Zero Hour"));
    }

    SECTION("a path with a line break is not written") {
        CHECK_FALSE(gameDataSettings.rememberZeroHourPath("/games\n[Evil]"));
        CHECK(fakeGameDataSystem.files.count(macSettingsFile) == 0);
    }
}

TEST_CASE("GameDataPromptTexts speaks the system's language", "[game_data_startup]") {
    CHECK(GameDataPromptTexts::isRussianLanguage("ru"));
    CHECK(GameDataPromptTexts::isRussianLanguage("ru-RU"));
    CHECK(GameDataPromptTexts::isRussianLanguage("ru_RU.UTF-8"));
    CHECK(GameDataPromptTexts::isRussianLanguage("RU"));
    CHECK_FALSE(GameDataPromptTexts::isRussianLanguage("en-US"));
    CHECK_FALSE(GameDataPromptTexts::isRussianLanguage("run"));
    CHECK_FALSE(GameDataPromptTexts::isRussianLanguage(""));

    const GameDataPromptTexts english(false);
    const GameDataQuestion where = english.whereQuestion("/start");
    CHECK(where.title == "Where is Zero Hour?");
    CHECK(where.chooseButton == "Choose folder\xE2\x80\xA6");
    CHECK(where.quitButton == "Quit");
    CHECK(where.startFolder == "/start");
    CHECK(contains(where.message, "your own copy"));
    // The store's address is a button: in the text a message box wrapped it in the middle of a word.
    CHECK(contains(where.message, "You can buy it on Steam."));
    CHECK_FALSE(contains(where.message, "https://"));
    CHECK(where.storePageButton == "Open Steam page");
    CHECK(where.storePageUrl == GameDataPromptTexts::steamStorePage);
    CHECK(english.missingQuestion("/games/ZH", "/games").storePageUrl.empty());
    CHECK(english.invalidFolderQuestion("/docs", {"INIZH.big"}, "/docs").storePageUrl.empty());
    CHECK(english.missingQuestion("/games/ZH", "/games").message ==
          "Can't find the Zero Hour files in /games/ZH. Show where they are.");
    const GameDataQuestion invalid = english.invalidFolderQuestion("/docs", {"INIZH.big", "W3DZH.big"}, "/docs");
    CHECK(contains(invalid.message, "There are no Zero Hour files in /docs. Missing: INIZH.big, W3DZH.big."));

    const GameDataPromptTexts russian(true);
    // "Где Zero Hour?" and "Выйти".
    CHECK(russian.whereQuestion("").title == "\xD0\x93\xD0\xB4\xD0\xB5 Zero Hour?");
    CHECK(russian.whereQuestion("").quitButton == "\xD0\x92\xD1\x8B\xD0\xB9\xD1\x82\xD0\xB8");
    CHECK(contains(russian.missingQuestion("/games/ZH", "").message, "/games/ZH"));
    CHECK_FALSE(contains(russian.whereQuestion("").message, "https://"));
    CHECK(russian.whereQuestion("").storePageUrl == GameDataPromptTexts::steamStorePage);
    // "Открыть страницу в Steam".
    CHECK(russian.whereQuestion("").storePageButton ==
          "\xD0\x9E\xD1\x82\xD0\xBA\xD1\x80\xD1\x8B\xD1\x82\xD1\x8C "
          "\xD1\x81\xD1\x82\xD1\x80\xD0\xB0\xD0\xBD\xD0\xB8\xD1\x86\xD1\x83 \xD0\xB2 Steam");
    CHECK(contains(russian.invalidFolderQuestion("/docs", {"MapsZH.big"}, "").message, "MapsZH.big"));

    for (const GameDataPromptTexts& texts: {english, russian}) {
        for (const GameDataQuestion& question: {texts.whereQuestion(""),
                                                texts.missingQuestion("/a", ""),
                                                texts.invalidFolderQuestion("/a", {"INIZH.big"}, "")}) {
            for (const std::string& text:
                 {question.title, question.message, question.chooseButton, question.quitButton, question.pickerTitle}) {
                CHECK_FALSE(text.empty());
                CHECK_FALSE(hasLongDash(text));
            }
            CHECK_FALSE(hasLongDash(question.storePageButton));
        }
    }
}

TEST_CASE("GameDataStartupFlow starts with the remembered, the found or the picked folder", "[game_data_startup]") {
    FakeGameDataSystem fakeGameDataSystem = macSystem();
    FakeGameDataPrompt fakeGameDataPrompt;
    const GameDataStartupFlow gameDataStartupFlow(fakeGameDataSystem,
                                                  GameDataPlatform::macOSSystem,
                                                  &fakeGameDataPrompt);
    const GameDataSettings gameDataSettings(fakeGameDataSystem, GameDataPlatform::macOSSystem);
    const std::string pickedFolder = "/Users/player/Games/Zero Hour";

    SECTION("the remembered folder: nobody is asked, nothing is written") {
        fakeGameDataSystem.addWholeZeroHour(pickedFolder);
        fakeGameDataSystem.files[macSettingsFile] = "[GameData]\nZeroHourPath=" + pickedFolder + "\n";
        fakeGameDataSystem.addZeroHour("/Users/player/GeneralsX/GeneralsZH");
        const std::optional<GameDataLocation> location = gameDataStartupFlow.run();
        REQUIRE(location);
        CHECK(location->zeroHourPath == pickedFolder);
        CHECK(location->source == GameDataStartupFlow::rememberedSource);
        CHECK(fakeGameDataPrompt.questions.empty());
        CHECK(fakeGameDataSystem.writeCount == 0);
    }

    SECTION("nothing remembered, Zero Hour found: it is remembered, nobody is asked") {
        fakeGameDataSystem.addWholeZeroHour("/Users/player/GeneralsX/GeneralsZH");
        const std::optional<GameDataLocation> location = gameDataStartupFlow.run();
        REQUIRE(location);
        CHECK(location->zeroHourPath == "/Users/player/GeneralsX/GeneralsZH");
        CHECK(fakeGameDataPrompt.questions.empty());
        CHECK(gameDataSettings.rememberedZeroHourPath() ==
              std::optional<std::string>("/Users/player/GeneralsX/GeneralsZH"));
    }

    SECTION("nothing anywhere: \"Where is Zero Hour?\", the picked folder is remembered, the next start asks nothing") {
        fakeGameDataSystem.addWholeZeroHour(pickedFolder);
        fakeGameDataPrompt.answers.push_back(pickedFolder);
        const std::optional<GameDataLocation> location = gameDataStartupFlow.run();
        REQUIRE(location);
        CHECK(location->zeroHourPath == pickedFolder);
        CHECK(location->source == GameDataStartupFlow::pickedSource);
        REQUIRE(fakeGameDataPrompt.questions.size() == 1);
        CHECK(fakeGameDataPrompt.questions.at(0).title == "Where is Zero Hour?");
        CHECK(contains(fakeGameDataPrompt.questions.at(0).message, "your own copy"));
        CHECK(gameDataSettings.rememberedZeroHourPath() == std::optional<std::string>(pickedFolder));

        const std::optional<GameDataLocation> nextStart = gameDataStartupFlow.run();
        REQUIRE(nextStart);
        CHECK(nextStart->zeroHourPath == pickedFolder);
        CHECK(nextStart->source == GameDataStartupFlow::rememberedSource);
        CHECK(fakeGameDataPrompt.questions.size() == 1);
    }

    SECTION("the folder Zero Hour is in is picked: Zero Hour's own folder is remembered") {
        fakeGameDataSystem.addWholeZeroHour(pickedFolder);
        fakeGameDataPrompt.answers.push_back(std::string("/Users/player/Games"));
        const std::optional<GameDataLocation> location = gameDataStartupFlow.run();
        REQUIRE(location);
        CHECK(location->zeroHourPath == pickedFolder);
        CHECK(gameDataSettings.rememberedZeroHourPath() == std::optional<std::string>(pickedFolder));
    }

    SECTION("the picker closed without a folder: the same question again") {
        fakeGameDataSystem.addWholeZeroHour(pickedFolder);
        fakeGameDataPrompt.answers.push_back(std::string());
        fakeGameDataPrompt.answers.push_back(pickedFolder);
        REQUIRE(gameDataStartupFlow.run());
        REQUIRE(fakeGameDataPrompt.questions.size() == 2);
        CHECK(fakeGameDataPrompt.questions.at(1).message == fakeGameDataPrompt.questions.at(0).message);
    }

    SECTION("a folder without Zero Hour: what it lacks, and the question again") {
        fakeGameDataSystem.addWholeZeroHour(pickedFolder);
        fakeGameDataPrompt.answers.push_back(std::string("/Users/player/Documents"));
        fakeGameDataPrompt.answers.push_back(pickedFolder);
        REQUIRE(gameDataStartupFlow.run());
        REQUIRE(fakeGameDataPrompt.questions.size() == 2);
        const GameDataQuestion& second = fakeGameDataPrompt.questions.at(1);
        CHECK(contains(second.message,
                       "There are no Zero Hour files in /Users/player/Documents. Missing: INIZH.big, W3DZH.big"));
        CHECK(second.startFolder == "/Users/player/Documents");
        CHECK(gameDataSettings.rememberedZeroHourPath() == std::optional<std::string>(pickedFolder));
    }

    SECTION("Quit: no folder, nothing written") {
        fakeGameDataPrompt.answers.push_back(std::nullopt);
        CHECK_FALSE(gameDataStartupFlow.run());
        CHECK(fakeGameDataPrompt.questions.size() == 1);
        CHECK(fakeGameDataSystem.writeCount == 0);
    }

    SECTION("the remembered folder lost its files: \"Can't find the Zero Hour files in <path>\", the picker near it") {
        fakeGameDataSystem.addWholeZeroHour(pickedFolder);
        fakeGameDataSystem.files[macSettingsFile] = "[GameData]\nZeroHourPath=" + pickedFolder + "\n";
        fakeGameDataSystem.removeFolder(pickedFolder);
        fakeGameDataSystem.addWholeZeroHour("/Users/player/Games/Zero Hour renamed");
        fakeGameDataPrompt.answers.push_back(std::string("/Users/player/Games/Zero Hour renamed"));
        const std::optional<GameDataLocation> location = gameDataStartupFlow.run();
        REQUIRE(location);
        CHECK(location->zeroHourPath == "/Users/player/Games/Zero Hour renamed");
        REQUIRE(fakeGameDataPrompt.questions.size() == 1);
        CHECK(fakeGameDataPrompt.questions.at(0).message ==
              "Can't find the Zero Hour files in " + pickedFolder + ". Show where they are.");
        CHECK(fakeGameDataPrompt.questions.at(0).startFolder == "/Users/player/Games");
        CHECK(gameDataSettings.rememberedZeroHourPath() ==
              std::optional<std::string>("/Users/player/Games/Zero Hour renamed"));
    }

    SECTION("the remembered folder lost its files but Zero Hour is found elsewhere: that one, nobody is asked") {
        fakeGameDataSystem.files[macSettingsFile] = "[GameData]\nZeroHourPath=/gone\n";
        fakeGameDataSystem.addWholeZeroHour("/Users/player/GeneralsX/GeneralsZH");
        const std::optional<GameDataLocation> location = gameDataStartupFlow.run();
        REQUIRE(location);
        CHECK(location->zeroHourPath == "/Users/player/GeneralsX/GeneralsZH");
        CHECK(fakeGameDataPrompt.questions.empty());
        CHECK(gameDataSettings.rememberedZeroHourPath() ==
              std::optional<std::string>("/Users/player/GeneralsX/GeneralsZH"));
    }

    SECTION("Russian system: the questions in Russian") {
        fakeGameDataPrompt.language = "ru-RU";
        fakeGameDataPrompt.answers.push_back(std::nullopt);
        CHECK_FALSE(gameDataStartupFlow.run());
        REQUIRE(fakeGameDataPrompt.questions.size() == 1);
        CHECK(fakeGameDataPrompt.questions.at(0).title == "\xD0\x93\xD0\xB4\xD0\xB5 Zero Hour?");
    }

    SECTION("the settings file cannot be written: the game still starts with the folder") {
        fakeGameDataSystem.writesFail = true;
        fakeGameDataSystem.addWholeZeroHour(pickedFolder);
        fakeGameDataPrompt.answers.push_back(pickedFolder);
        const std::optional<GameDataLocation> location = gameDataStartupFlow.run();
        REQUIRE(location);
        CHECK(location->zeroHourPath == pickedFolder);
    }
}

TEST_CASE("GameDataStartupFlow asks nobody without a prompt (a headless run)", "[game_data_startup]") {
    FakeGameDataSystem fakeGameDataSystem = macSystem();
    const GameDataStartupFlow gameDataStartupFlow(fakeGameDataSystem, GameDataPlatform::macOSSystem, nullptr);
    CHECK_FALSE(gameDataStartupFlow.run());
    fakeGameDataSystem.files[macSettingsFile] = "[GameData]\nZeroHourPath=/gone\n";
    CHECK_FALSE(gameDataStartupFlow.run());
}
