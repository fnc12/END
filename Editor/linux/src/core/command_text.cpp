#include "core/command_text.h"

#include "core/number_text.h"

namespace end_editor::client {

    CommandText::CommandText(std::string_view name) : line(name) {}

    CommandText& CommandText::argument(std::string_view value) {
        this->line.push_back('\t');
        for (std::size_t at = 0; at < value.size(); ++at) {
            const char character = value.at(at);
            switch (character) {
                case '\\':
                    this->line.append("\\\\");
                    break;
                case '\t':
                    this->line.append("\\t");
                    break;
                case '\n':
                    this->line.append("\\n");
                    break;
                case '\r':
                    this->line.append("\\n");
                    if (at + 1 < value.size() && value.at(at + 1) == '\n') {
                        ++at;
                    }
                    break;
                default:
                    this->line.push_back(character);
                    break;
            }
        }
        return *this;
    }

    CommandText& CommandText::number(double value) {
        this->line.push_back('\t');
        this->line.append(NumberText{}.format(value));
        return *this;
    }

    CommandText& CommandText::integer(long long value) {
        this->line.push_back('\t');
        this->line.append(std::to_string(value));
        return *this;
    }

    CommandText& CommandText::raw(std::string_view value) {
        this->line.push_back('\t');
        this->line.append(value);
        return *this;
    }

    const std::string& CommandText::text() const {
        return this->line;
    }
}
