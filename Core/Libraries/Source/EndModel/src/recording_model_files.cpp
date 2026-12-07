#include "recording_model_files.h"

namespace end_model {

    RecordingModelFiles::RecordingModelFiles(const ModelFiles& modelFiles) : modelFiles(modelFiles) {}

    bool RecordingModelFiles::exists(std::string_view path) const {
        this->note(path);
        return this->modelFiles.exists(path);
    }

    bool RecordingModelFiles::read(std::string_view path, std::string& out) const {
        this->note(path);
        return this->modelFiles.read(path, out);
    }

    bool RecordingModelFiles::readPrefix(std::string_view path, std::uint32_t maxBytes, std::string& out) const {
        this->note(path);
        return this->modelFiles.readPrefix(path, maxBytes, out);
    }

    void RecordingModelFiles::visitModelPaths(const std::function<void(std::string_view)>& visit) const {
        this->modelFiles.visitModelPaths(visit);
    }

    const std::set<std::string, std::less<>>& RecordingModelFiles::paths() const {
        return this->askedPaths;
    }

    void RecordingModelFiles::note(std::string_view path) const {
        if (this->askedPaths.find(path) == this->askedPaths.end()) {
            this->askedPaths.emplace(path);
        }
    }
}
