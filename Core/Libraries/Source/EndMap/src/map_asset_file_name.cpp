#include "end_map/map_asset_file_name.h"

namespace end_map {

    bool MapAssetFileName::isAnimationFileName(std::string_view name) const {
        if (name.size() <= animationFolder.size() + animationExtension.size()) {
            return false;
        }
        if (!name.starts_with(animationFolder) || !name.ends_with(animationExtension)) {
            return false;
        }
        const std::string_view clip =
            name.substr(animationFolder.size(), name.size() - animationFolder.size() - animationExtension.size());
        if (clip.empty() || clip.size() > maximumClipNameLength) {
            return false;
        }
        for (const char character: clip) {
            const bool isLetter = character >= 'a' && character <= 'z';
            const bool isDigit = character >= '0' && character <= '9';
            if (!isLetter && !isDigit && character != '_') {
                return false;
            }
        }
        return true;
    }

    std::string_view MapAssetFileName::clipName(std::string_view name) const {
        if (!this->isAnimationFileName(name)) {
            return {};
        }
        return name.substr(animationFolder.size(), name.size() - animationFolder.size() - animationExtension.size());
    }
}
