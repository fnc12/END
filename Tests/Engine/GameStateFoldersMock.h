#pragma once

#include "Common/GameStateFolders.h"

#include <string>
#include <variant>
#include <vector>

// GameStateFolders for the tests: records every call in `calls` (the arguments copied) and answers with the values
// of its public fields. Nothing is read from or written to the disk.
class GameStateFoldersMock final : public GameStateFolders {
  public:
    struct GetSaveDirectoryCall {
        bool operator==(const GetSaveDirectoryCall&) const = default;
    };

    struct GetMapDirectoryCall {
        bool operator==(const GetMapDirectoryCall&) const = default;
    };

    struct GetUserMapDirectoryCall {
        bool operator==(const GetUserMapDirectoryCall&) const = default;
    };

    struct IsPathInDirectoryCall {
        std::string path;
        std::string directory;

        bool operator==(const IsPathInDirectoryCall&) const = default;
    };

    using Call =
        std::variant<GetSaveDirectoryCall, GetMapDirectoryCall, GetUserMapDirectoryCall, IsPathInDirectoryCall>;

    // The calls in the order they were made; the methods are const (as the interface's), the record is not.
    mutable std::vector<Call> calls;

    // What the methods answer.
    std::string saveDirectory;
    std::string mapDirectory;
    std::string userMapDirectory;
    bool isPathInDirectoryResult = true;

    AsciiString getSaveDirectory() const override;
    AsciiString getMapDirectory() const override;
    AsciiString getUserMapDirectory() const override;
    Bool isPathInDirectory(const AsciiString& path, const AsciiString& directory) const override;
};
