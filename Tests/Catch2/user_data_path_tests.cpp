// GeneralsX @bugfix fnc12 07/12/2026 Windows: a user data folder with letters outside ASCII
// (docs/WORKDIR/planning/WINDOWS-UTF8-PATHS.md). The owner's Documents folder is OneDrive's, named in
// Russian; the game made its path as UTF-8 and the narrow file functions read it in code page 1251, so the
// game used another folder and SQLite (which takes UTF-8) and the file functions disagreed. This test
// program embeds the game's own manifest (GeneralsMD/Code/Main/app.manifest, see CMakeLists.txt), so it
// runs as the game does. Without the manifest's UTF-8 code page these checks fail.
#include <catch2/catch_all.hpp>

#ifdef _WIN32

#include "LegacyUserDataFolderMigration.h"

#include <sqlite3.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace {
    // "Dokumenty" in Cyrillic (Documents in Russian) and the CJK "chizu" (map), as UTF-8 bytes and as UTF-16: one
    // name no legacy code page holds whole, so the check fails in any of them.
    const std::string documentsUtf8 = "\xD0\x94\xD0\xBE\xD0\xBA\xD1\x83\xD0\xBC\xD0\xB5\xD0\xBD\xD1\x82\xD1\x8B";
    const std::wstring documentsWide = L"\u0414\u043E\u043A\u0443\u043C\u0435\u043D\u0442\u044B";
    const std::string cjkUtf8 = "\xE5\x9C\xB0\xE5\x9B\xB3";
    const std::wstring cjkWide = L"\u5730\u56F3";

    std::string utf8(const std::wstring& text) {
        const int length =
            ::WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0, nullptr, nullptr);
        std::string narrow(std::size_t(length), '\0');
        ::WideCharToMultiByte(CP_UTF8, 0, text.data(), int(text.size()), narrow.data(), length, nullptr, nullptr);
        return narrow;
    }

    // A new empty folder of this test under the temporary folder (an ASCII path on CI).
    std::filesystem::path scratchFolder(const wchar_t* name) {
        const std::filesystem::path folder =
            std::filesystem::temp_directory_path() /
            (std::wstring(L"end-user-data-tests-") + std::to_wstring(::GetCurrentProcessId())) / name;
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
        return folder;
    }

    std::string readAll(const std::filesystem::path& path) {
        std::ifstream file(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }

    void writeAll(const std::filesystem::path& path, const std::string& text) {
        std::filesystem::create_directories(path.parent_path());
        std::ofstream file(path, std::ios::binary);
        file << text;
    }
}

TEST_CASE("User data paths: the game's manifest gives the process the UTF-8 code page") {
    CHECK(::GetACP() == CP_UTF8);
}

TEST_CASE(
    "User data paths: a narrow UTF-8 path names the same folder for the A functions, the CRT, SQLite and getenv") {
    const std::filesystem::path base = scratchFolder(L"narrow");
    const std::string baseUtf8 = utf8(base.native());
    const std::string folderUtf8 =
        baseUtf8 + "\\" + documentsUtf8 + " " + cjkUtf8 + "\\Command and Conquer Generals Zero Hour Data";
    const std::filesystem::path folderWide =
        base / (documentsWide + L" " + cjkWide) / L"Command and Conquer Generals Zero Hour Data";

    // What GlobalData's constructor and the engine's file layer do with the user data folder.
    REQUIRE(::CreateDirectoryA((baseUtf8 + "\\" + documentsUtf8 + " " + cjkUtf8).c_str(), nullptr));
    REQUIRE(::CreateDirectoryA(folderUtf8.c_str(), nullptr));
    CHECK(std::filesystem::is_directory(folderWide));

    // Options.ini and MapCache.ini are written with fopen.
    FILE* options = std::fopen((folderUtf8 + "\\Options.ini").c_str(), "wb");
    REQUIRE(options != nullptr);
    std::fputs("Resolution = 800 600\n", options);
    std::fclose(options);
    CHECK(readAll(folderWide / L"Options.ini") == "Resolution = 800 600\n");

    // A file the engine opens with CreateFileA (saves, replays, crash dumps).
    HANDLE handle = ::CreateFileA((folderUtf8 + "\\Options.ini").c_str(),
                                  GENERIC_READ,
                                  FILE_SHARE_READ,
                                  nullptr,
                                  OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL,
                                  nullptr);
    CHECK(handle != INVALID_HANDLE_VALUE);
    if (handle != INVALID_HANDLE_VALUE) {
        ::CloseHandle(handle);
    }

    // A narrow std::filesystem::path is read in the same code page.
    CHECK(std::filesystem::exists(std::filesystem::path(folderUtf8 + "\\Options.ini")));

    // SQLite takes UTF-8 on every platform: the same file as the narrow functions see.
    sqlite3* database = nullptr;
    const std::string databasePath = folderUtf8 + "\\Maps\\Test.endmap";
    REQUIRE(::CreateDirectoryA((folderUtf8 + "\\Maps").c_str(), nullptr));
    REQUIRE(sqlite3_open_v2(databasePath.c_str(), &database, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) ==
            SQLITE_OK);
    CHECK(sqlite3_exec(database, "CREATE TABLE map_strings(label TEXT, text TEXT)", nullptr, nullptr, nullptr) ==
          SQLITE_OK);
    sqlite3_close(database);
    CHECK(std::filesystem::file_size(folderWide / L"Maps" / L"Test.endmap") > 0);
    FILE* endMap = std::fopen(databasePath.c_str(), "rb");
    CHECK(endMap != nullptr);
    if (endMap != nullptr) {
        std::fclose(endMap);
    }

    // GENERALSX_USER_DATA_DIR (the editor's Play, the test scripts) is read with getenv.
    REQUIRE(::_wputenv_s(L"END_USER_DATA_PATH_TEST", folderWide.c_str()) == 0);
    const char* value = std::getenv("END_USER_DATA_PATH_TEST");
    REQUIRE(value != nullptr);
    CHECK(std::string(value) == utf8(folderWide.native()));

    std::filesystem::remove_all(base);
}

TEST_CASE("User data paths: the old builds' folder is the UTF-8 path read in the system's code page") {
    const LegacyUserDataFolderMigration legacyUserDataFolderMigration;
    const std::string userDataFolder =
        "C:\\Users\\fnc12\\OneDrive\\" + documentsUtf8 + "\\Command and Conquer Generals Zero Hour Data\\";

    // The folder the game made on the owner's PC (code page 1251): its name's UTF-16 code units.
    const std::optional<std::filesystem::path> legacy =
        legacyUserDataFolderMigration.legacyFolder(userDataFolder, 1251);
    REQUIRE(legacy.has_value());
    const std::wstring expectedName{wchar_t(1056),
                                    wchar_t(8221),
                                    wchar_t(1056),
                                    wchar_t(1109),
                                    wchar_t(1056),
                                    wchar_t(1108),
                                    wchar_t(1057),
                                    wchar_t(1107),
                                    wchar_t(1056),
                                    wchar_t(1112),
                                    wchar_t(1056),
                                    wchar_t(181),
                                    wchar_t(1056),
                                    wchar_t(1029),
                                    wchar_t(1057),
                                    wchar_t(8218),
                                    wchar_t(1057),
                                    wchar_t(8249)};
    CHECK(legacy->native() ==
          L"C:\\Users\\fnc12\\OneDrive\\" + expectedName + L"\\Command and Conquer Generals Zero Hour Data");

    // An ASCII path was the same folder; in the UTF-8 code page there was no other folder.
    CHECK_FALSE(legacyUserDataFolderMigration
                    .legacyFolder("C:\\Users\\fnc12\\Documents\\Command and Conquer Generals Zero Hour Data\\", 1251)
                    .has_value());
    CHECK_FALSE(legacyUserDataFolderMigration.legacyFolder(userDataFolder, CP_UTF8).has_value());
}

TEST_CASE("User data paths: the old folder's files are copied, nothing replaced or deleted, once") {
    const LegacyUserDataFolderMigration legacyUserDataFolderMigration;
    const std::filesystem::path base = scratchFolder(L"migrate");
    const std::filesystem::path legacy = base / L"\u0420\u201D\u0420\u0455 old";
    const std::filesystem::path folder =
        base / (documentsWide + L" " + cjkWide) / L"Command and Conquer Generals Zero Hour Data";
    writeAll(legacy / L"Options.ini", "old options");
    writeAll(legacy / L"Save" / L"00000000.sav", "a save");
    writeAll(legacy / L"Replays" / L"Last Replay.rep", "a replay");
    writeAll(legacy / L"Maps" / L"My Map" / L"My Map.map", "a map");
    writeAll(folder / L"Options.ini", "new options");
    writeAll(folder / L"Maps" / L"Strait of Hormuz" / L"Strait of Hormuz.endmap", "the owner's map");

    const std::optional<std::size_t> copied = legacyUserDataFolderMigration.migrate(legacy, folder);
    REQUIRE(copied.has_value());
    CHECK(*copied == 3);
    CHECK(readAll(folder / L"Options.ini") == "new options");
    CHECK(readAll(folder / L"Save" / L"00000000.sav") == "a save");
    CHECK(readAll(folder / L"Replays" / L"Last Replay.rep") == "a replay");
    CHECK(readAll(folder / L"Maps" / L"My Map" / L"My Map.map") == "a map");
    CHECK(readAll(folder / L"Maps" / L"Strait of Hormuz" / L"Strait of Hormuz.endmap") == "the owner's map");

    // The old folder is as it was, plus the note.
    CHECK(readAll(legacy / L"Options.ini") == "old options");
    CHECK(readAll(legacy / L"Save" / L"00000000.sav") == "a save");
    CHECK(std::filesystem::exists(legacy / LegacyUserDataFolderMigration::noteFileName));
    CHECK_FALSE(std::filesystem::exists(folder / LegacyUserDataFolderMigration::noteFileName));

    // Done once: a save the player deletes later does not come back.
    std::filesystem::remove(folder / L"Save" / L"00000000.sav");
    const std::optional<std::size_t> again = legacyUserDataFolderMigration.migrate(legacy, folder);
    REQUIRE(again.has_value());
    CHECK(*again == 0);
    CHECK_FALSE(std::filesystem::exists(folder / L"Save" / L"00000000.sav"));

    // No old folder: nothing to do.
    const std::optional<std::size_t> none = legacyUserDataFolderMigration.migrate(base / L"missing", folder);
    REQUIRE(none.has_value());
    CHECK(*none == 0);

    std::filesystem::remove_all(base);
}

#endif
