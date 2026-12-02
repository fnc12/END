#include "command_arguments.h"

#include <utility>

namespace end_editor::commands {

    CommandArguments::CommandArguments(std::vector<std::string> values) : values(std::move(values)) {}

    std::size_t CommandArguments::size() const {
        return this->values.size();
    }

    std::string_view CommandArguments::operator[](std::size_t index) const {
        if (index >= this->values.size()) {
            return {};
        }
        return this->values.at(index);
    }

    std::string CommandArguments::rest(std::size_t index) const {
        std::string text;
        for (std::size_t at = index; at < this->values.size(); ++at) {
            if (at > index) {
                text += '\t';
            }
            text += this->values.at(at);
        }
        return text;
    }
}
