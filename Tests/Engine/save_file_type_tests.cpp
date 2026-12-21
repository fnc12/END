// SaveFileType in a save file: GameState::xfer writes it with Xfer::xferUser as the 4 bytes of its Int value, as
// the plain enum it was before. Saves written before it became an enum class and saves written after must read the
// same, so each type is written and read back here as GameState::xfer does it, and against a plain Int.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/GameState.h"
#include "Common/XferLoad.h"
#include "Common/XferSave.h"

#include "TemporaryFile.h"

#include <filesystem>

namespace {
    // The type that is not the given one: what a read starts from, so a read that changes nothing is seen.
    SaveFileType otherSaveFileType(SaveFileType saveFileType) {
        if (saveFileType == SaveFileType::normal) {
            return SaveFileType::mission;
        }
        return SaveFileType::normal;
    }
}

TEST_CASE("SaveGameInfo", "[constructor]") {
    const SaveGameInfo saveGameInfo;

    CHECK(saveGameInfo.saveFileType == SaveFileType::normal);
}

// Scenario tests (not one function of a class): the bytes of a save file.
TEST_CASE("SaveFileType", "[xferUser]") {
    // Each type with the Int a save holds for it (the values of the plain enum it was).
    const auto [saveFileType, savedValue] = GENERATE(table<SaveFileType, Int>({
        {SaveFileType::normal, 0},
        {SaveFileType::mission, 1},
    }));
    const TemporaryFile saveFile("save_file_type.sav");

    SECTION("a type is written as the Int of its value and read back as the same type") {
        XferSave xferSave;
        xferSave.open(saveFile.path().c_str());
        SaveFileType writtenType = saveFileType;
        xferSave.xferUser(&writtenType, sizeof(SaveFileType));
        xferSave.close();

        CHECK(std::filesystem::file_size(saveFile.path()) == sizeof(Int));

        XferLoad xferLoadAsInt;
        xferLoadAsInt.open(saveFile.path().c_str());
        Int readValue = -1;
        xferLoadAsInt.xferInt(&readValue);
        xferLoadAsInt.close();
        CHECK(readValue == savedValue);

        XferLoad xferLoadAsType;
        xferLoadAsType.open(saveFile.path().c_str());
        SaveFileType readType = otherSaveFileType(saveFileType);
        xferLoadAsType.xferUser(&readType, sizeof(SaveFileType));
        xferLoadAsType.close();
        CHECK(readType == saveFileType);
    }

    SECTION("the Int a save of the plain enum holds is read as its type") {
        XferSave xferSave;
        xferSave.open(saveFile.path().c_str());
        Int writtenValue = savedValue;
        xferSave.xferInt(&writtenValue);
        xferSave.close();

        XferLoad xferLoad;
        xferLoad.open(saveFile.path().c_str());
        SaveFileType readType = otherSaveFileType(saveFileType);
        xferLoad.xferUser(&readType, sizeof(SaveFileType));
        xferLoad.close();
        CHECK(readType == saveFileType);
    }
}
