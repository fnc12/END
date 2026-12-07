#pragma once

#include "end_model/texture.h"

#include <string>

namespace end_model {

    // Writes an Image as a file: an uncompressed 32-bit TGA (rows from the top, what decodeTga reads
    // back) or a PNG (8-bit RGBA, stored deflate blocks: no compression library needed).
    class ImageEncoder {
      public:
        std::string tga(const Image& image) const;

        std::string png(const Image& image) const;
    };
}
