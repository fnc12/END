#include "render/gl_program.h"

#include <glm/gtc/type_ptr.hpp>

#include <stdexcept>
#include <utility>
#include <vector>

namespace end_editor::client {

    namespace {
        GLuint compile(GLenum kind, std::string_view source) {
            const GLuint shader = glCreateShader(kind);
            const GLchar* text = source.data();
            const auto length = GLint(source.size());
            glShaderSource(shader, 1, &text, &length);
            glCompileShader(shader);
            GLint compiled = 0;
            glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
            if (!compiled) {
                GLint logLength = 0;
                glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
                std::vector<char> log(std::size_t(std::max(logLength, 1)));
                glGetShaderInfoLog(shader, logLength, nullptr, log.data());
                glDeleteShader(shader);
                throw std::runtime_error("shader: " + std::string(log.data()));
            }
            return shader;
        }
    }

    GlProgram::GlProgram(std::string_view vertexSource, std::string_view fragmentSource) {
        const GLuint vertex = compile(GL_VERTEX_SHADER, vertexSource);
        const GLuint fragment = compile(GL_FRAGMENT_SHADER, fragmentSource);
        this->program = glCreateProgram();
        glAttachShader(this->program, vertex);
        glAttachShader(this->program, fragment);
        glLinkProgram(this->program);
        glDeleteShader(vertex);
        glDeleteShader(fragment);
        GLint linked = 0;
        glGetProgramiv(this->program, GL_LINK_STATUS, &linked);
        if (!linked) {
            GLint logLength = 0;
            glGetProgramiv(this->program, GL_INFO_LOG_LENGTH, &logLength);
            std::vector<char> log(std::size_t(std::max(logLength, 1)));
            glGetProgramInfoLog(this->program, logLength, nullptr, log.data());
            glDeleteProgram(this->program);
            this->program = 0;
            throw std::runtime_error("program: " + std::string(log.data()));
        }
    }

    GlProgram::GlProgram(GlProgram&& other) noexcept : program(std::exchange(other.program, 0)) {}

    GlProgram& GlProgram::operator=(GlProgram&& other) noexcept {
        if (this != &other) {
            if (this->program != 0) {
                glDeleteProgram(this->program);
            }
            this->program = std::exchange(other.program, 0);
        }
        return *this;
    }

    GlProgram::~GlProgram() {
        if (this->program != 0) {
            glDeleteProgram(this->program);
        }
    }

    void GlProgram::use() const {
        glUseProgram(this->program);
    }

    GLint GlProgram::uniform(const char* name) const {
        return glGetUniformLocation(this->program, name);
    }

    void GlProgram::set(const char* name, const glm::mat4& value) const {
        glUniformMatrix4fv(this->uniform(name), 1, GL_FALSE, glm::value_ptr(value));
    }

    void GlProgram::set(const char* name, const glm::vec4& value) const {
        glUniform4fv(this->uniform(name), 1, glm::value_ptr(value));
    }

    void GlProgram::set(const char* name, const glm::ivec4& value) const {
        glUniform4iv(this->uniform(name), 1, glm::value_ptr(value));
    }

    void GlProgram::set(const char* name, int value) const {
        glUniform1i(this->uniform(name), value);
    }

    void GlProgram::set(const char* name, float value) const {
        glUniform1f(this->uniform(name), value);
    }

    GLuint GlProgram::name() const {
        return this->program;
    }
}
