#include "map_strings.h"

#include "ini_text.h"

#include <algorithm>

namespace end_editor {

    namespace {
        // The string between the first quote and the next one that is not escaped; the line ends
        // inside it become spaces (readToEndOfQuote), the escapes are read (translateCopy).
        std::string readQuoted(std::string_view raw) {
            std::string text;
            const auto open = raw.find('"');
            if (open == std::string_view::npos) {
                return text;
            }
            bool slash = false;
            for (std::size_t i = open + 1; i < raw.size(); ++i) {
                const char c = raw[i];
                if (slash) {
                    slash = false;
                    text += c == 'n' ? '\n' : c == 't' ? '\t' : c;
                    continue;
                }
                if (c == '\\') {
                    slash = true;
                } else if (c == '"') {
                    break;
                } else if (c == '\r') {
                    continue;
                } else {
                    text += c == '\n' || c == '\t' ? ' ' : c;
                }
            }
            return text;
        }
    }

    std::string MapStrings::quote(std::string_view text) {
        std::string out = "\"";
        for (const char c: text) {
            if (c == '"' || c == '\\') {
                out += '\\';
                out += c;
            } else if (c == '\n') {
                out += "\\n";
            } else if (c != '\r') {
                out += c;
            }
        }
        out += '"';
        return out;
    }

    MapStrings MapStrings::parse(std::string_view text) {
        MapStrings strings;
        if (const auto lf = text.find('\n'); lf != std::string_view::npos && lf > 0 && text[lf - 1] == '\r') {
            strings.lineEnd = "\r\n";
        }
        std::size_t position = 0;
        Part* entry = nullptr;  // the entry being read (its END not seen yet)
        bool inQuote = false;
        while (position < text.size()) {
            auto end = text.find('\n', position);
            end = end == std::string_view::npos ? text.size() : end + 1;
            const auto raw = text.substr(position, end - position);
            position = end;
            const auto line = ini::trim(raw);
            if (entry) {
                entry->raw.append(raw);
                if (inQuote) {
                    // A quoted string runs on until its closing quote.
                    bool slash = false;
                    for (const char c: raw) {
                        if (slash) {
                            slash = false;
                        } else if (c == '\\') {
                            slash = true;
                        } else if (c == '"') {
                            inQuote = false;
                        }
                    }
                    continue;
                }
                if (!line.empty() && line.front() == '"') {
                    // Count the quotes: an odd number leaves the string open.
                    bool slash = false;
                    int quotes = 0;
                    for (const char c: line) {
                        if (slash) {
                            slash = false;
                        } else if (c == '\\') {
                            slash = true;
                        } else if (c == '"') {
                            ++quotes;
                        }
                    }
                    inQuote = quotes % 2 == 1;
                } else if (ini::equalsNoCase(line, "END")) {
                    entry->text = readQuoted(entry->raw.substr(entry->raw.find('\n') + 1));
                    entry = nullptr;
                }
                continue;
            }
            if (line.empty() || line.substr(0, 2) == "//") {
                if (strings.parts.empty() || !strings.parts.back().label.empty()) {
                    strings.parts.emplace_back();
                }
                strings.parts.back().raw.append(raw);
                continue;
            }
            strings.parts.push_back(Part{std::string(line), std::string(), std::string(raw)});
            entry = &strings.parts.back();
        }
        if (entry) {
            entry->text = readQuoted(entry->raw.substr(std::min(entry->raw.size(), entry->raw.find('\n') + 1)));
        }
        return strings;
    }

    std::string MapStrings::render() const {
        std::string out;
        for (const auto& part: this->parts) {
            out += part.raw;
        }
        return out;
    }

    bool MapStrings::empty() const {
        return std::none_of(this->parts.begin(), this->parts.end(), [](const Part& part) {
            return !part.label.empty();
        });
    }

    const std::string* MapStrings::find(std::string_view label) const {
        for (const auto& part: this->parts) {
            if (!part.label.empty() && ini::equalsNoCase(part.label, label)) {
                return &part.text;
            }
        }
        return nullptr;
    }

    void MapStrings::set(std::string_view label, std::string_view text) {
        auto raw = std::string(label) + this->lineEnd + quote(text) + this->lineEnd + "END" + this->lineEnd;
        for (auto& part: this->parts) {
            if (!part.label.empty() && ini::equalsNoCase(part.label, label)) {
                if (part.text != text) {
                    part.text = std::string(text);
                    part.raw = std::move(raw);
                }
                return;
            }
        }
        // After the last entry, which may lack its final line end.
        if (!this->parts.empty() && !this->parts.back().raw.empty() && this->parts.back().raw.back() != '\n') {
            this->parts.back().raw += this->lineEnd;
        }
        if (!this->empty()) {
            raw.insert(0, this->lineEnd);
        }
        this->parts.push_back(Part{std::string(label), std::string(text), std::move(raw)});
    }

    bool MapStrings::remove(std::string_view label) {
        const auto found = std::find_if(this->parts.begin(), this->parts.end(), [&](const Part& part) {
            return !part.label.empty() && ini::equalsNoCase(part.label, label);
        });
        if (found == this->parts.end()) {
            return false;
        }
        this->parts.erase(found);
        return true;
    }
}
