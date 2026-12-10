#include "views/trigger_text_highlighter.h"

#include <cstdio>
#include <string>

namespace end_editor::client {

    TriggerTextHighlighter::TriggerTextHighlighter(Glib::RefPtr<Gtk::TextBuffer> textBuffer, bool dark) :
        textBuffer(std::move(textBuffer)) {
        // (kind, light, dark): the colors of the Windows client's TriggerCodeEditor.
        const std::array<std::array<std::uint32_t, 3>, 12> colors = {
            std::array<std::uint32_t, 3>{END_EDITOR_TOKEN_KEYWORD, 0x0000FF, 0x569CD6},
            std::array<std::uint32_t, 3>{END_EDITOR_TOKEN_TYPE, 0x2B91AF, 0x4EC9B0},
            std::array<std::uint32_t, 3>{END_EDITOR_TOKEN_EVENT, 0x8F08C4, 0xD8A0DF},
            std::array<std::uint32_t, 3>{END_EDITOR_TOKEN_CONDITION, 0x74531F, 0xDCDCAA},
            std::array<std::uint32_t, 3>{END_EDITOR_TOKEN_FUNCTION, 0x74531F, 0xDCDCAA},
            std::array<std::uint32_t, 3>{END_EDITOR_TOKEN_ACTION, 0x0451A5, 0x4FC1FF},
            std::array<std::uint32_t, 3>{END_EDITOR_TOKEN_PREDEFINED_VARIABLE, 0x6F008A, 0xBEB7FF},
            std::array<std::uint32_t, 3>{END_EDITOR_TOKEN_VARIABLE, 0x1F377F, 0x9CDCFE},
            std::array<std::uint32_t, 3>{END_EDITOR_TOKEN_TEXT, 0xA31515, 0xD69D85},
            std::array<std::uint32_t, 3>{END_EDITOR_TOKEN_NUMBER, 0x098658, 0xB5CEA8},
            std::array<std::uint32_t, 3>{END_EDITOR_TOKEN_COMMENT, 0x008000, 0x57A64A},
            std::array<std::uint32_t, 3>{END_EDITOR_TOKEN_ERROR, 0xE51400, 0xF44747}};
        for (const auto& [kind, light, darkColor]: colors) {
            const std::uint32_t rgb = dark ? darkColor : light;
            std::array<char, 8> hexadecimal{};
            std::snprintf(hexadecimal.data(), hexadecimal.size(), "#%06X", unsigned(rgb));
            auto tag =
                this->textBuffer->create_tag("token-" + std::string(this->coreLibrary.triggerTokenKindName(kind)));
            tag->property_foreground() = hexadecimal.data();
            if (kind == END_EDITOR_TOKEN_ERROR) {
                tag->property_underline() = Pango::Underline::ERROR;
            }
            this->tags.at(kind) = tag;
        }
    }

    void TriggerTextHighlighter::highlight() {
        this->textBuffer->remove_all_tags(this->textBuffer->begin(), this->textBuffer->end());
        const std::string text = this->textBuffer->get_text();
        this->coloredTokens = 0;
        for (const auto& token: this->coreLibrary.triggerTokens(text)) {
            if (token.kind >= this->tags.size() || !this->tags.at(token.kind)) {
                continue;
            }
            const auto start = this->textBuffer->get_iter_at_offset(int(token.character_start));
            const auto end = this->textBuffer->get_iter_at_offset(int(token.character_start + token.character_length));
            this->textBuffer->apply_tag(this->tags.at(token.kind), start, end);
            ++this->coloredTokens;
        }
    }
}
