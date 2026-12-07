#pragma once

#include "end_model/cameo_picture.h"
#include "end_model/cameo_renderer.h"
#include "end_model/cameo_request.h"
#include "end_model/model_files.h"

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>

namespace end_model {

    // Drawn cameos kept as files in a folder (the game: <the user's cache folder>/cameos/). An entry is
    // <key>.tga, the picture, and <key>.sources, what it was drawn from: the digest of the bytes of every
    // game file the drawing read, the model pixel count, then those files' paths. The key covers the
    // request and the renderer's version. An entry is used only when its picture reads and the files it
    // names still have the stored digest (a patch, a mod or another game folder draws it again). Never
    // shipped: every player's game draws its own from its own game data.
    class CameoCache {
      public:
        CameoCache(std::filesystem::path directory, const ModelFiles& modelFiles);

        // The picture of the request's entry when it is sound (the files it was drawn from unchanged).
        std::optional<CameoPicture> find(const CameoRequest& cameoRequest, const CameoRenderer& cameoRenderer) const;

        // Keeps a picture drawn for the request (nothing when the folder cannot be written: it is drawn again).
        void store(const CameoRequest& cameoRequest,
                   const CameoRenderer& cameoRenderer,
                   const CameoPicture& cameoPicture) const;

        // Where the entry's picture is (whether it exists or not).
        std::filesystem::path picturePath(const CameoRequest& cameoRequest, const CameoRenderer& cameoRenderer) const;

      private:
        std::filesystem::path sourcesPath(const CameoRequest& cameoRequest, const CameoRenderer& cameoRenderer) const;

        std::string key(const CameoRequest& cameoRequest, const CameoRenderer& cameoRenderer) const;

        std::string sourcesDigest(const std::vector<std::string>& sourcePaths) const;

        std::filesystem::path directory;
        const ModelFiles& modelFiles;
    };
}
