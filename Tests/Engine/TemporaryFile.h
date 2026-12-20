#pragma once

#include <filesystem>
#include <string>
#include <string_view>

// END @build fnc12 17/12/2026 A file in the system's temporary folder for one test, deleted when the test is done.
class TemporaryFile {
  public:
    explicit TemporaryFile(std::string_view leafName);
    ~TemporaryFile();

    TemporaryFile(const TemporaryFile&) = delete;
    TemporaryFile& operator=(const TemporaryFile&) = delete;

    const std::string& path() const;

  private:
    std::string filePath;
};
