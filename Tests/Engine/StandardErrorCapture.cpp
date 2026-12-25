#include "StandardErrorCapture.h"

#include <iostream>

StandardErrorCapture::StandardErrorCapture() : originalBuffer(std::cerr.rdbuf(this->capturedStream.rdbuf())) {}

StandardErrorCapture::~StandardErrorCapture() {
    std::cerr.rdbuf(this->originalBuffer);
}

std::string StandardErrorCapture::text() const {
    return this->capturedStream.str();
}
