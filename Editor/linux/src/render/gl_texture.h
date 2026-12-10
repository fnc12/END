#pragma once

#include <epoxy/gl.h>

#include <vector>

namespace end_editor::client {

    // How a texture is sampled.
    enum class TextureSampling {
        // Models and water: repeated, mipmapped.
        repeat,
        // The terrain atlas: clamped, only the first mip levels (its classes have 4 pixel borders that larger mips
        // would bleed over).
        atlas,
        // Labels: texel for pixel.
        exact,
    };

    // An OpenGL RGBA8 texture, deleted with it (move only).
    class GlTexture {
      public:
        GlTexture() = default;

        // RGBA8 rows from the top, as the core writes them.
        GlTexture(int width, int height, const std::vector<char>& rgba, TextureSampling textureSampling);

        GlTexture(GlTexture&& other) noexcept;

        GlTexture& operator=(GlTexture&& other) noexcept;

        GlTexture(const GlTexture&) = delete;

        GlTexture& operator=(const GlTexture&) = delete;

        ~GlTexture();

        GLuint name() const;

        bool valid() const;

      private:
        GLuint texture = 0;
    };
}
