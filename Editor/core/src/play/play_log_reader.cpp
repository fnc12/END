#include "play_log_reader.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace end_editor {

    void PlayLogReader::follow(std::string path) {
        this->path = std::move(path);
        this->offset = 0;
        this->pendingLine.clear();
        this->skippingLine = false;
    }

    void PlayLogReader::stop() {
        this->follow("");
    }

    bool PlayLogReader::following() const {
        return !this->path.empty();
    }

    bool PlayLogReader::read(bool ended, const std::function<void(std::string_view)>& visit) {
        if (this->path.empty()) {
            return false;
        }
        std::error_code errorCode;
        const auto size = std::filesystem::file_size(std::filesystem::path(this->path), errorCode);
        if (errorCode) {
            return false;  // not written yet, or gone
        }
        if (size < this->offset) {
            this->follow(std::move(this->path));
        }
        std::string bytes;
        if (size > this->offset) {
            std::ifstream file(std::filesystem::path(this->path), std::ios::binary);
            file.seekg(std::streamoff(this->offset));
            bytes.resize(std::size_t(std::min<std::uint64_t>(size - this->offset, readSize)));
            file.read(bytes.data(), std::streamsize(bytes.size()));
            bytes.resize(std::size_t(file.gcount()));
            this->offset += bytes.size();
        }
        std::string_view rest = bytes;
        while (!rest.empty()) {
            const auto lineBreak = rest.find('\n');
            const std::string_view piece = rest.substr(0, lineBreak);
            if (!this->skippingLine) {
                this->pendingLine.append(piece);
            }
            if (lineBreak == std::string_view::npos) {
                if (this->pendingLine.size() > longestLine) {
                    this->pendingLine.clear();
                    this->skippingLine = true;
                }
                break;
            }
            if (!this->skippingLine && this->pendingLine.size() <= longestLine) {
                visit(this->pendingLine);
            }
            this->pendingLine.clear();
            this->skippingLine = false;
            rest.remove_prefix(lineBreak + 1);
        }
        const bool more = this->offset < size;
        if (ended && !more && !this->pendingLine.empty()) {
            visit(this->pendingLine);
            this->pendingLine.clear();
        }
        return more;
    }
}
