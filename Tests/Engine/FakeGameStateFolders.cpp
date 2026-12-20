#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include "FakeGameStateFolders.h"

#include "Lib/PathUtil.h"

#include <filesystem>
#include <string>

FakeGameStateFolders::FakeGameStateFolders() :
    saveDirectory(nativePath({"userdata", "save", ""})), mapDirectory(nativePath({"maps"})),
    userMapDirectory(nativePath({"userdata", "maps"})) {}

AsciiString FakeGameStateFolders::getSaveDirectory() const {
    return this->saveDirectory;
}

AsciiString FakeGameStateFolders::getMapDirectory() const {
    return this->mapDirectory;
}

AsciiString FakeGameStateFolders::getUserMapDirectory() const {
    return this->userMapDirectory;
}

Bool FakeGameStateFolders::isPathInDirectory(const AsciiString& path, const AsciiString& directory) const {
    const std::string normalizedPath = std::filesystem::path(path.str()).lexically_normal().generic_string();
    std::string normalizedDirectory = std::filesystem::path(directory.str()).lexically_normal().generic_string();
    if (!normalizedDirectory.ends_with('/')) {
        normalizedDirectory.push_back('/');
    }
    return normalizedPath.starts_with(normalizedDirectory);
}

AsciiString FakeGameStateFolders::nativePath(std::initializer_list<const char*> parts) {
#ifdef _WIN32
    std::string path = "c:\\endtest";
#else
    std::string path = "/endtest";
#endif
    for (const char* part: parts) {
        path.push_back(getNativePathSeparator());
        path.append(part);
    }
    return AsciiString(path.c_str());
}
