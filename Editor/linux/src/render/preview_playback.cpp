#include "render/preview_playback.h"

#include <algorithm>

namespace end_editor::client {

    PreviewPlayback::PreviewPlayback() : clockStart(std::chrono::steady_clock::now()) {}

    double PreviewPlayback::now() const {
        return std::chrono::duration<double>(std::chrono::steady_clock::now() - this->clockStart).count();
    }

    void PreviewPlayback::restart() {
        this->startTime = this->now();
        this->pausedFrame = 0;
    }

    int PreviewPlayback::frame(int count, int rate) const {
        if (count <= 1) {
            return 0;
        }
        if (!this->playing) {
            return std::min(this->pausedFrame, count - 1);
        }
        return int((this->now() - this->startTime) * std::max(rate, 1)) % count;
    }

    void PreviewPlayback::toggle(int count, int rate) {
        if (this->playing) {
            this->pausedFrame = this->frame(count, rate);
        } else {
            this->startTime = this->now() - double(this->pausedFrame) / std::max(rate, 1);
        }
        this->playing = !this->playing;
    }
}
