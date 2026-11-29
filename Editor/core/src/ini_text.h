#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// The game's INI text, line by line, as the engine's INI reader sees it (INI.cpp: a line is a
// keyword and its value, ';' or "//" start a comment, "End" closes a block), without its field
// tables: which keywords open a block is known per block type (Object modules and sets, FXList and
// ObjectCreationList nuggets, AIData lists). Two uses:
//   - forEachLine(): one pass over a text with views into it (the game data: objects, buttons,
//     command sets, weapons), nothing copied;
//   - Document: a file the editor changes (a map's map.ini), kept line for line with its comments,
//     spacing and line ends, so an unchanged file renders back byte for byte and an edit changes
//     only the lines it touches.
namespace end_editor::ini {

    bool equalsNoCase(std::string_view a, std::string_view b);
    std::string_view trim(std::string_view s);
    // The line without its comment (';' or "//" up to the end).
    std::string_view stripComment(std::string_view line);
    // "Key = value", "Key value words": the key and the rest (without a leading '=').
    void splitLine(std::string_view line, std::string_view& key, std::string_view& rest);
    std::string_view firstWord(std::string_view s);
    // The words after the first one.
    std::string_view afterFirstWord(std::string_view s);

    enum class LineKind {
        text,  // blank, a comment, or a stray line outside any block (kept as written)
        field,  // "Key = value" inside a block (also RemoveModule <tag>)
        open,  // opens a block: a top-level "Object X", "Body = ActiveBody Tag", "WeaponSet"...
        close,  // "End" (any case)
    };

    enum class LineEnd { none, lf, crlf };

    // One line as forEachLine() reads it; the views point into the text.
    struct LineView {
        int number = 0;  // 1-based
        LineKind kind = LineKind::text;
        int depth = 0;  // open blocks before this line (a block's End has the depth of its opening line)
        std::string_view text;  // without the line end
        std::string_view key, value;  // of fields and opening lines (the comment stripped)
        LineEnd end = LineEnd::none;
        // A "close" line at depth 0 (an End outside any block) or an opening line that started a
        // new top-level block while one was still open (its End is missing).
        bool stray = false;
    };

    // Reads lines and tracks which blocks are open. Feed lines in order; classify() gives each its
    // kind and depth.
    class Scanner {
      public:
        LineView classify(std::string_view text, int number, LineEnd end);
        int depth() const {
            return int(this->stack.size());
        }
        // The keyword of the open block at `level` (0: the top-level type, "Object").
        std::string_view openKey(std::size_t level) const {
            return level < this->stack.size() ? this->stack[level] : std::string_view();
        }

      private:
        bool opens(std::string_view key, std::string_view value) const;
        std::vector<std::string_view> stack;  // keys of the open blocks; views into the caller's text
    };

    // Calls visit(const LineView&) for every line of `text`.
    template<class F>
    void forEachLine(std::string_view text, F&& visit) {
        Scanner scanner;
        std::size_t position = 0;
        int number = 0;
        while (position < text.size()) {
            auto lineEnd = text.find('\n', position);
            LineEnd end = LineEnd::lf;
            if (lineEnd == std::string_view::npos) {
                lineEnd = text.size();
                end = LineEnd::none;
            }
            auto line = text.substr(position, lineEnd - position);
            if (end == LineEnd::lf && !line.empty() && line.back() == '\r') {
                line.remove_suffix(1);
                end = LineEnd::crlf;
            }
            position = lineEnd + 1;
            visit(scanner.classify(line, ++number, end));
        }
    }

    // The engine's top-level block types (INI.cpp theTypeTable); anything else stops its reading of
    // the file.
    bool isBlockType(std::string_view type);

    // A file the editor changes. Lines are owned; `lines[i].text` is the line without its end.
    class Document {
      public:
        struct Line {
            LineKind kind = LineKind::text;
            int depth = 0;
            std::string text;
            LineEnd end = LineEnd::lf;
            bool stray = false;
            bool operator==(const Line&) const = default;
        };

        static Document parse(std::string_view text);
        // The same lines (what render() writes, and how each line is read).
        bool operator==(const Document&) const = default;
        std::string render() const;
        bool empty() const;  // nothing but blank lines and comments

        const std::vector<Line>& lines() const {
            return this->rows;
        }
        std::size_t size() const {
            return this->rows.size();
        }
        std::string_view key(std::size_t line) const;
        std::string_view value(std::size_t line) const;

        // The line of the block's End (or size() when the file ends before it).
        std::size_t blockEnd(std::size_t open) const;
        // Calls visit(index) for each direct child line (fields and opening lines) of a block.
        template<class F>
        void forEachChild(std::size_t open, F&& visit) const {
            const auto end = this->blockEnd(open);
            const int depth = this->rows[open].depth + 1;
            for (std::size_t i = open + 1; i < end; ++i) {
                const auto& line = this->rows[i];
                if (line.depth == depth && (line.kind == LineKind::field || line.kind == LineKind::open)) {
                    visit(i);
                }
            }
        }
        // The last direct child of a block with this key (any case), or none.
        std::optional<std::size_t> findChild(std::size_t open, std::string_view key) const;
        // Top-level blocks: calls visit(index of the opening line) in file order.
        template<class F>
        void forEachBlock(F&& visit) const {
            for (std::size_t i = 0; i < this->rows.size(); ++i) {
                if (this->rows[i].depth == 0 && this->rows[i].kind == LineKind::open) {
                    visit(i);
                }
            }
        }
        // The last top-level block "<type> <name>" (both compared like the engine: the type
        // exactly, the name exactly), or none.
        std::optional<std::size_t> findBlock(std::string_view type, std::string_view name) const;

        // Edits. Indices after the edited place move; callers look blocks up again after an edit.
        // Sets a direct child field of the block: the last one with this key is rewritten (its
        // indentation and trailing comment kept), or a new line goes before the block's End.
        void setField(std::size_t open, std::string_view key, std::string_view value);
        // Removes the direct child fields with this key; returns how many.
        std::size_t removeField(std::size_t open, std::string_view key);
        // Inserts lines (without line ends) at `at`, classified in the place they go.
        void insert(std::size_t at, const std::vector<std::string>& texts);
        // Removes lines [first, last).
        void erase(std::size_t first, std::size_t last);
        // Removes a block (its lines, and a blank line after it).
        void eraseBlock(std::size_t open);
        // The indentation of a block's children ("  " when it has none).
        std::string childIndent(std::size_t open) const;
        // Rewrites one line's text (classified again in its place).
        void setText(std::size_t line, std::string text);

        // The line end new lines get (the file's first one; "\n" for a new file).
        LineEnd newLineEnd() const {
            return this->lineEnd;
        }

      private:
        void reclassify();
        std::vector<Line> rows;
        LineEnd lineEnd = LineEnd::lf;
    };

    // A field line: indentation, "Key = value".
    std::string fieldText(std::string_view indent, std::string_view key, std::string_view value);
}
