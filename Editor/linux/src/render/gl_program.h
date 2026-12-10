#pragma once

#include <epoxy/gl.h>
#include <glm/glm.hpp>

#include <string>
#include <string_view>

namespace end_editor::client {

    // A linked GLSL program, deleted with it (move only); compile and link errors are thrown.
    class GlProgram {
      public:
        GlProgram() = default;

        GlProgram(std::string_view vertexSource, std::string_view fragmentSource);

        GlProgram(GlProgram&& other) noexcept;

        GlProgram& operator=(GlProgram&& other) noexcept;

        GlProgram(const GlProgram&) = delete;

        GlProgram& operator=(const GlProgram&) = delete;

        ~GlProgram();

        void use() const;

        GLint uniform(const char* name) const;

        void set(const char* name, const glm::mat4& value) const;

        void set(const char* name, const glm::vec4& value) const;

        void set(const char* name, const glm::ivec4& value) const;

        void set(const char* name, int value) const;

        void set(const char* name, float value) const;

        GLuint name() const;

      private:
        GLuint program = 0;
    };
}
