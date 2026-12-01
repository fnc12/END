#pragma once

#include <filesystem>
#include <string_view>

namespace end_editor_tests {

    // A folder of a test's own under the temp directory, "end-editor-tests-<name>-<random>": made new
    // when the object is made (never a folder another test, another run of the tests or another
    // checkout running them at the same time uses), removed with everything in it when it goes.
    class TemporaryFolder {
      public:
        explicit TemporaryFolder(std::string_view name);

        TemporaryFolder(const TemporaryFolder&) = delete;

        TemporaryFolder& operator=(const TemporaryFolder&) = delete;

        ~TemporaryFolder();

        const std::filesystem::path& path() const;

      private:
        std::filesystem::path folderPath;
    };
}
