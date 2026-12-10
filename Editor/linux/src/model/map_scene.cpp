#include "model/map_scene.h"

#include <algorithm>

namespace end_editor::client {

    bool MapScene::isEmpty() const {
        return this->heights.empty();
    }

    float MapScene::groundHeight(float x, float y) const {
        if (this->width <= 1 || this->height <= 1 ||
            this->heights.size() < std::size_t(this->width) * std::size_t(this->height)) {
            return 0;
        }
        const float sampleX = std::clamp(x / 10 + float(this->border), 0.0f, float(this->width - 1));
        const float sampleY = std::clamp(y / 10 + float(this->border), 0.0f, float(this->height - 1));
        const int x0 = std::min(int(sampleX), this->width - 2);
        const int y0 = std::min(int(sampleY), this->height - 2);
        const float alongX = sampleX - float(x0);
        const float alongY = sampleY - float(y0);
        const auto at = [this](int column, int row) {
            const auto byte = static_cast<unsigned char>(this->heights.at(std::size_t(row) * this->width + column));
            return float(byte) * 0.625f;
        };
        const float south = at(x0, y0) * (1 - alongX) + at(x0 + 1, y0) * alongX;
        const float north = at(x0, y0 + 1) * (1 - alongX) + at(x0 + 1, y0 + 1) * alongX;
        return south * (1 - alongY) + north * alongY;
    }

    std::array<float, 4> MapScene::extent() const {
        return {float(-this->border) * 10,
                float(-this->border) * 10,
                float(this->width - 1 - this->border) * 10,
                float(this->height - 1 - this->border) * 10};
    }

    std::array<float, 4> MapScene::playableOrWhole() const {
        if (this->playable.at(2) > this->playable.at(0) && this->playable.at(3) > this->playable.at(1)) {
            return this->playable;
        }
        return {0,
                0,
                float(std::max(this->width - 1 - 2 * this->border, 1)) * 10,
                float(std::max(this->height - 1 - 2 * this->border, 1)) * 10};
    }
}
