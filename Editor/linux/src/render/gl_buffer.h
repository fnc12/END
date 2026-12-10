#pragma once

#include <epoxy/gl.h>

#include <cstddef>

namespace end_editor::client {

    // An OpenGL buffer object, deleted with it (move only). Made and used while the view's GL context is current.
    class GlBuffer {
      public:
        GlBuffer() = default;

        // A buffer of `target` (GL_ARRAY_BUFFER, GL_ELEMENT_ARRAY_BUFFER) holding the bytes.
        GlBuffer(GLenum target, const void* data, std::size_t size, GLenum usage = GL_STATIC_DRAW);

        GlBuffer(GlBuffer&& other) noexcept;

        GlBuffer& operator=(GlBuffer&& other) noexcept;

        GlBuffer(const GlBuffer&) = delete;

        GlBuffer& operator=(const GlBuffer&) = delete;

        ~GlBuffer();

        // Replaces its bytes (grows it when needed).
        void write(const void* data, std::size_t size);

        GLuint name() const;

        GLenum target() const;

        bool valid() const;

      private:
        void release();

        GLuint buffer = 0;
        GLenum bufferTarget = GL_ARRAY_BUFFER;
        GLenum usage = GL_STATIC_DRAW;
        std::size_t capacity = 0;
    };
}
