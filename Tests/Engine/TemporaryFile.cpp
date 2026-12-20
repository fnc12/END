#include "TemporaryFile.h"

#include <system_error>

TemporaryFile::TemporaryFile(std::string_view leafName) :
    filePath((std::filesystem::temp_directory_path() / ("end_engine_tests_" + std::string(leafName))).string()) {
    std::error_code ignoredError;
    std::filesystem::remove(this->filePath, ignoredError);
}

TemporaryFile::~TemporaryFile() {
    std::error_code ignoredError;
    std::filesystem::remove(this->filePath, ignoredError);
}

const std::string& TemporaryFile::path() const {
    return this->filePath;
}
