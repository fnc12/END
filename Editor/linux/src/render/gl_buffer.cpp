#include "render/gl_buffer.h"

#include <utility>

namespace end_editor::client {

    GlBuffer::GlBuffer(GLenum target, const void* data, std::size_t size, GLenum usage) :
        bufferTarget(target), usage(usage), capacity(size) {
        glGenBuffers(1, &this->buffer);
        glBindBuffer(target, this->buffer);
        glBufferData(target, GLsizeiptr(size), data, usage);
    }

    GlBuffer::GlBuffer(GlBuffer&& other) noexcept :
        buffer(std::exchange(other.buffer, 0)), bufferTarget(other.bufferTarget), usage(other.usage),
        capacity(other.capacity) {}

    GlBuffer& GlBuffer::operator=(GlBuffer&& other) noexcept {
        if (this != &other) {
            this->release();
            this->buffer = std::exchange(other.buffer, 0);
            this->bufferTarget = other.bufferTarget;
            this->usage = other.usage;
            this->capacity = other.capacity;
        }
        return *this;
    }

    GlBuffer::~GlBuffer() {
        this->release();
    }

    void GlBuffer::release() {
        if (this->buffer != 0) {
            glDeleteBuffers(1, &this->buffer);
            this->buffer = 0;
        }
    }

    void GlBuffer::write(const void* data, std::size_t size) {
        if (this->buffer == 0) {
            glGenBuffers(1, &this->buffer);
        }
        glBindBuffer(this->bufferTarget, this->buffer);
        if (size > this->capacity) {
            this->capacity = size * 2;
            glBufferData(this->bufferTarget, GLsizeiptr(this->capacity), nullptr, this->usage);
        }
        glBufferSubData(this->bufferTarget, 0, GLsizeiptr(size), data);
    }

    GLuint GlBuffer::name() const {
        return this->buffer;
    }

    GLenum GlBuffer::target() const {
        return this->bufferTarget;
    }

    bool GlBuffer::valid() const {
        return this->buffer != 0;
    }
}
