#pragma once

#include "end_model/model_files.h"

#include <set>
#include <string>
#include <string_view>

namespace end_model {

    // A ModelFiles that passes every call on and notes each path asked for (read or only looked for):
    // the files a drawing depends on.
    class RecordingModelFiles : public ModelFiles {
      public:
        explicit RecordingModelFiles(const ModelFiles& modelFiles);

        bool exists(std::string_view path) const override;

        bool read(std::string_view path, std::string& out) const override;

        bool readPrefix(std::string_view path, std::uint32_t maxBytes, std::string& out) const override;

        void visitModelPaths(const std::function<void(std::string_view)>& visit) const override;

        const std::set<std::string, std::less<>>& paths() const;

      private:
        void note(std::string_view path) const;

        const ModelFiles& modelFiles;
        mutable std::set<std::string, std::less<>> askedPaths;
    };
}
