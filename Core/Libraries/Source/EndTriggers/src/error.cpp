#include "end_triggers/error.h"

namespace etg {

    std::string Error::describe() const {
        std::string out = std::to_string(this->sourceSpan.line);
        out += ':';
        out += std::to_string(this->sourceSpan.column);
        out += ": ";
        out += this->message;
        return out;
    }
}
