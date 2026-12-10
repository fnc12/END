#include "core/number_text.h"

#include <array>
#include <charconv>
#include <cmath>

namespace end_editor::client {

    std::string NumberText::format(double value) const {
        if (!std::isfinite(value)) {
            return "0";
        }
        std::array<char, 64> buffer{};
        const auto [end, error] =
            std::to_chars(buffer.data(), buffer.data() + buffer.size(), value, std::chars_format::fixed, 4);
        if (error != std::errc{}) {
            return "0";
        }
        std::string text(buffer.data(), end);
        while (!text.empty() && text.back() == '0') {
            text.pop_back();
        }
        if (!text.empty() && text.back() == '.') {
            text.pop_back();
        }
        if (text == "-0" || text.empty()) {
            return "0";
        }
        return text;
    }

    std::optional<double> NumberText::parse(std::string_view text) const {
        while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
            text.remove_prefix(1);
        }
        while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) {
            text.remove_suffix(1);
        }
        if (!text.empty() && text.front() == '+') {
            text.remove_prefix(1);
        }
        double value = 0;
        const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (text.empty() || error != std::errc{} || end != text.data() + text.size()) {
            return std::nullopt;
        }
        return value;
    }
}
