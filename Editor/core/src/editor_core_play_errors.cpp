// The END trigger runtime errors of the last test play in the editor (END-TRIGGERS-DESIGN.md 10.3):
// the game writes one TRIGGER_ERROR line per failed trigger and kind of error into its output, the
// play.log map.play captures (or a file play.read_log names); the core follows it in its tick, reads
// those lines and writes them into the store with the triggers they name.
#include "editor_core.h"

namespace end_editor {

    namespace {
        // A log could repeat a line any number of times; the game writes one per trigger and kind.
        constexpr std::size_t mostPlayTriggerErrors = 1000;

        constexpr std::chrono::milliseconds playLogInterval(250);
    }

    void EditorCore::runReadPlayLog(const commands::ReadPlayLog& readPlayLog) {
        if (!this->document) {
            return;
        }
        this->followPlayLog(readPlayLog.path);
        const bool published = this->readPlayLog(true);
        const auto count = this->playTriggerErrors.size();
        const auto message = "Read " + std::to_string(count) + (count == 1 ? " trigger error" : " trigger errors") +
                             " from " + std::filesystem::path(readPlayLog.path).filename().string();
        this->storage->transaction([&] {
            // Also when it has none: the errors there were are gone.
            if (!published) {
                this->publishTriggers();
            }
            this->editor.setNote(message, "info");
            this->publishEditor();
            return true;
        });
    }

    void EditorCore::followPlayLog(std::string logPath) {
        this->playLogReader.follow(std::move(logPath));
        this->playTriggerErrors.clear();
        this->playLogReadAt.reset();
        this->playLogHasMore = false;
    }

    bool EditorCore::readPlayLog(bool now) {
        if (!this->playLogReader.following() || !this->document) {
            return false;
        }
        const auto time = std::chrono::steady_clock::now();
        if (!now && !this->playLogHasMore && this->playLogReadAt && time - *this->playLogReadAt < playLogInterval) {
            return false;
        }
        this->playLogReadAt = time;
        // While the game runs its last line may still be written; once it ended, it is whole.
        const bool ended = this->play.state != "running";
        const std::size_t before = this->playTriggerErrors.size();
        this->playLogHasMore = this->playLogReader.read(ended, [this](std::string_view line) {
            if (!line.starts_with("TRIGGER_ERROR") || this->playTriggerErrors.size() >= mostPlayTriggerErrors) {
                return;
            }
            // A refused line (cut, or of another game) is skipped.
            auto triggerErrorLineResult = this->triggerErrorLineParser.parse(line);
            if (auto* playTriggerError = std::get_if<PlayTriggerError>(&triggerErrorLineResult)) {
                this->playTriggerErrors.push_back(std::move(*playTriggerError));
            }
        });
        if (this->playTriggerErrors.size() == before) {
            return false;
        }
        this->storage->transaction([&] {
            this->publishTriggers();
            return true;
        });
        return true;
    }
}
