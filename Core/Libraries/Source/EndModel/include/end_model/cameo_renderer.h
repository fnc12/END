#pragma once

#include "end_model/cameo_picture.h"
#include "end_model/cameo_request.h"
#include "end_model/model_files.h"

#include <cstdint>

namespace end_model {

    // Draws a cameo in software: the request's models in their bind pose (each with its offset, its
    // hidden sub-objects left out), framed by the camera the request describes, lit by a sun from the
    // viewer's upper left, over a water or ground plane with the models' shadow, supersampled. The same
    // on every platform and without a window or a graphics device (a headless game, CI, the editor).
    class CameoRenderer {
      public:
        explicit CameoRenderer(const ModelFiles& modelFiles);

        CameoPicture render(const CameoRequest& cameoRequest) const;

        // Changes whenever the renderer draws differently (part of a cached picture's key).
        std::uint32_t version() const;

      private:
        const ModelFiles& modelFiles;
    };
}
