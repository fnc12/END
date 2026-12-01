#include "temporary_folder.h"

#include <cstdint>
#include <cstdio>
#include <random>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

namespace end_editor_tests {

    TemporaryFolder::TemporaryFolder(std::string_view name) {
        std::random_device randomDevice;
        std::uniform_int_distribution<std::uint64_t> distribution;
        const auto temporaryDirectory = std::filesystem::temp_directory_path();
        constexpr int attempts = 100;
        for (int attempt = 0; attempt < attempts; ++attempt) {
            char suffix[17];
            std::snprintf(suffix,
                          sizeof suffix,
                          "%016llx",
                          static_cast<unsigned long long>(distribution(randomDevice)));
            auto candidate = temporaryDirectory / ("end-editor-tests-" + std::string(name) + "-" + suffix);
            // false when the folder is there already: it is someone else's and never reused.
            if (std::filesystem::create_directory(candidate)) {
                this->folderPath = std::move(candidate);
                return;
            }
        }
        throw std::runtime_error("no new temporary folder for " + std::string(name));
    }

    TemporaryFolder::~TemporaryFolder() {
        std::error_code errorCode;
        std::filesystem::remove_all(this->folderPath, errorCode);
        if (errorCode) {
            std::fprintf(stderr,
                         "warning: the temporary folder %s was not removed: %s\n",
                         this->folderPath.string().c_str(),
                         errorCode.message().c_str());
        }
    }

    const std::filesystem::path& TemporaryFolder::path() const {
        return this->folderPath;
    }
}
