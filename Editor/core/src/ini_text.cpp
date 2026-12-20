#include "ini_text.h"

#include <algorithm>

namespace end_editor::ini {

    namespace {
        char lower(char c) {
            return c >= 'A' && c <= 'Z' ? char(c - 'A' + 'a') : c;
        }

        bool isSpace(char c) {
            return c == ' ' || c == '\t' || c == '\r' || c == '\n';
        }

        // Keywords inside an Object that open a block closed by "End" (the engine's field parse
        // tables: ThingTemplate.cpp, W3DModelDraw.cpp, AIUpdate.cpp, RadiusDecalTemplate), and the
        // module wrappers of override files (AddModule, ReplaceModule <tag>).
        constexpr std::array objectBlockKeywords = {
            std::string_view("Draw"),
            std::string_view("Body"),
            std::string_view("Behavior"),
            std::string_view("ClientUpdate"),
            std::string_view("ClientBehavior"),
            std::string_view("ArmorSet"),
            std::string_view("WeaponSet"),
            std::string_view("UnitSpecificSounds"),
            std::string_view("UnitSpecificFX"),
            std::string_view("Prerequisites"),
            std::string_view("AddModule"),
            std::string_view("ReplaceModule"),
            // END @feature fnc12 17/12/2026 ExtendModule <tag>: fields on top of a Draw module (ThingTemplate.cpp).
            std::string_view("ExtendModule"),
            std::string_view("InheritableModule"),
            std::string_view("OverrideableByLikeKind"),
            std::string_view("ConditionState"),
            std::string_view("DefaultConditionState"),
            std::string_view("TransitionState"),
            std::string_view("AttackAreaDecal"),
            std::string_view("TargetingReticleDecal"),
            std::string_view("GridDecalTemplate"),
            std::string_view("DeliveryDecal"),
        };

        // INI.cpp theTypeTable.
        constexpr std::array blockTypes = {
            std::string_view("AIData"),
            std::string_view("Animation"),
            std::string_view("Armor"),
            std::string_view("AudioEvent"),
            std::string_view("AudioSettings"),
            std::string_view("BenchProfile"),
            std::string_view("Bridge"),
            std::string_view("Campaign"),
            std::string_view("ChallengeGenerals"),
            std::string_view("CommandButton"),
            std::string_view("CommandMap"),
            std::string_view("CommandSet"),
            std::string_view("ControlBarResizer"),
            std::string_view("ControlBarScheme"),
            std::string_view("CrateData"),
            std::string_view("Credits"),
            std::string_view("DamageFX"),
            std::string_view("DialogEvent"),
            std::string_view("DrawGroupInfo"),
            std::string_view("DynamicGameLOD"),
            std::string_view("EvaEvent"),
            std::string_view("FXList"),
            std::string_view("GameData"),
            std::string_view("HeaderTemplate"),
            std::string_view("InGameUI"),
            std::string_view("LODPreset"),
            std::string_view("Language"),
            std::string_view("Locomotor"),
            std::string_view("MapCache"),
            std::string_view("MapData"),
            std::string_view("MappedImage"),
            std::string_view("MiscAudio"),
            std::string_view("ModelCameo"),
            std::string_view("Mouse"),
            std::string_view("MouseCursor"),
            std::string_view("MultiplayerColor"),
            std::string_view("MultiplayerSettings"),
            std::string_view("MultiplayerStartingMoneyChoice"),
            std::string_view("MusicTrack"),
            std::string_view("Object"),
            std::string_view("ObjectCreationList"),
            std::string_view("ObjectReskin"),
            std::string_view("OnlineChatColors"),
            std::string_view("ParticleSystem"),
            std::string_view("PlayerTemplate"),
            std::string_view("Rank"),
            std::string_view("ReallyLowMHz"),
            std::string_view("Road"),
            std::string_view("Science"),
            std::string_view("ScriptAction"),
            std::string_view("ScriptCondition"),
            std::string_view("ShellMenuScheme"),
            std::string_view("SpecialPower"),
            std::string_view("StaticGameLOD"),
            std::string_view("Terrain"),
            std::string_view("Upgrade"),
            std::string_view("Video"),
            std::string_view("WaterSet"),
            std::string_view("WaterTransparency"),
            std::string_view("Weapon"),
            std::string_view("Weather"),
            std::string_view("WindowTransition"),
        };

        // Block types written "<Type> <Name>" whose opening line at the start of a line, while a
        // block is still open, means that block's End is missing (the game would read it as a
        // field and fail; the editor starts the new block there so the rest of the file is read).
        constexpr std::array namedTypes = {
            std::string_view("Object"),
            std::string_view("ObjectReskin"),
            std::string_view("Weapon"),
            std::string_view("CommandButton"),
            std::string_view("CommandSet"),
            std::string_view("Locomotor"),
            std::string_view("SpecialPower"),
            std::string_view("Upgrade"),
            std::string_view("Armor"),
            std::string_view("FXList"),
            std::string_view("ObjectCreationList"),
            std::string_view("Science"),
            std::string_view("ModelCameo"),
        };

        template<std::size_t N>
        bool contains(const std::array<std::string_view, N>& words, std::string_view key, bool noCase) {
            return std::any_of(words.begin(), words.end(), [&](std::string_view word) {
                return noCase ? equalsNoCase(word, key) : word == key;
            });
        }

        std::string_view indentationOf(std::string_view text) {
            std::size_t n = 0;
            while (n < text.size() && (text[n] == ' ' || text[n] == '\t')) {
                ++n;
            }
            return text.substr(0, n);
        }

        // Where a line's comment starts, with the spaces before it (npos when it has none).
        std::size_t commentStart(std::string_view text) {
            const auto at = std::min(text.find(';'), text.find("//"));
            if (at == std::string_view::npos) {
                return at;
            }
            auto start = at;
            while (start > 0 && (text[start - 1] == ' ' || text[start - 1] == '\t')) {
                --start;
            }
            return start;
        }
    }

    bool equalsNoCase(std::string_view a, std::string_view b) {
        return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [](char x, char y) {
                   return lower(x) == lower(y);
               });
    }

    std::string_view trim(std::string_view s) {
        while (!s.empty() && isSpace(s.front())) {
            s.remove_prefix(1);
        }
        while (!s.empty() && isSpace(s.back())) {
            s.remove_suffix(1);
        }
        return s;
    }

    std::string_view stripComment(std::string_view line) {
        return line.substr(0, std::min(line.find(';'), line.find("//")));
    }

    void splitLine(std::string_view line, std::string_view& key, std::string_view& rest) {
        std::size_t end = 0;
        while (end < line.size() && line[end] != ' ' && line[end] != '\t' && line[end] != '=') {
            ++end;
        }
        key = line.substr(0, end);
        rest = trim(line.substr(end));
        // The game's tokenizer splits at '=' too, so "Key = = value" is "value".
        while (!rest.empty() && rest.front() == '=') {
            rest = trim(rest.substr(1));
        }
    }

    std::string_view firstWord(std::string_view s) {
        s = trim(s);
        return s.substr(0, s.find_first_of(" \t"));
    }

    std::string_view afterFirstWord(std::string_view s) {
        s = trim(s);
        const auto space = s.find_first_of(" \t");
        return space == std::string_view::npos ? std::string_view() : trim(s.substr(space));
    }

    bool isBlockType(std::string_view type) {
        return contains(blockTypes, type, false);
    }

    bool Scanner::opens(std::string_view key, std::string_view value) const {
        const auto type = this->stack.front();
        const auto depth = this->stack.size();
        if (type == "Object" || type == "ObjectReskin") {
            return contains(objectBlockKeywords, key, true) ||
                   (value.empty() && (equalsNoCase(key, "Turret") || equalsNoCase(key, "AltTurret")));
        }
        if (type == "FXList") {
            return depth == 1;  // every entry is a nugget block (ParticleSystem, Sound, ViewShake...)
        }
        if (type == "ObjectCreationList") {
            return depth == 1 || equalsNoCase(key, "DeliveryDecal");
        }
        if (type == "AIData") {
            if (depth == 1) {
                return equalsNoCase(key, "SideInfo") || equalsNoCase(key, "SkirmishBuildList");
            }
            return equalsNoCase(key, "Structure") || (key.size() == 9 && equalsNoCase(key.substr(0, 8), "SkillSet"));
        }
        if (type == "Campaign") {
            return depth == 1 && equalsNoCase(key, "Mission");
        }
        if (type == "ShellMenuScheme") {
            return equalsNoCase(key, "ImagePart") || equalsNoCase(key, "LinePart");
        }
        if (type == "ControlBarScheme") {
            return equalsNoCase(key, "ImagePart") || equalsNoCase(key, "AnimationPart");
        }
        if (type == "WindowTransition") {
            return depth == 1 && equalsNoCase(key, "Window");
        }
        return false;
    }

    LineView Scanner::classify(std::string_view text, int number, LineEnd end) {
        LineView line;
        line.number = number;
        line.text = text;
        line.end = end;
        const auto code = trim(stripComment(text));
        if (code.empty()) {
            line.kind = LineKind::text;
            line.depth = this->depth();
            return line;
        }
        splitLine(code, line.key, line.value);
        if (equalsNoCase(line.key, "End")) {
            line.kind = LineKind::close;
            if (this->stack.empty()) {
                line.stray = true;
            } else {
                this->stack.pop_back();
            }
            line.depth = this->depth();
            return line;
        }
        if (!this->stack.empty() && !line.value.empty() && indentationOf(text).empty() &&
            code.find('=') == std::string_view::npos && contains(namedTypes, line.key, false)) {
            this->stack.clear();  // the open block's End is missing
            line.stray = true;
        }
        if (this->stack.empty() || this->opens(line.key, line.value)) {
            line.kind = LineKind::open;
            line.depth = this->depth();
            this->stack.push_back(line.key);
            return line;
        }
        line.kind = LineKind::field;
        line.depth = this->depth();
        return line;
    }

    Document Document::parse(std::string_view text) {
        Document document;
        bool first = true;
        forEachLine(text, [&](const LineView& line) {
            if (first && line.end != LineEnd::none) {
                document.lineEnd = line.end;
                first = false;
            }
            document.rows.push_back(Line{line.kind, line.depth, std::string(line.text), line.end, line.stray});
        });
        return document;
    }

    std::string Document::render() const {
        std::string out;
        std::size_t size = 0;
        for (const auto& line: this->rows) {
            size += line.text.size() + 2;
        }
        out.reserve(size);
        for (const auto& line: this->rows) {
            out += line.text;
            if (line.end == LineEnd::lf) {
                out += '\n';
            } else if (line.end == LineEnd::crlf) {
                out += "\r\n";
            }
        }
        return out;
    }

    bool Document::empty() const {
        return std::all_of(this->rows.begin(), this->rows.end(), [](const Line& line) {
            return line.kind == LineKind::text;
        });
    }

    std::string_view Document::key(std::size_t line) const {
        std::string_view key, rest;
        splitLine(trim(stripComment(this->rows[line].text)), key, rest);
        return key;
    }

    std::string_view Document::value(std::size_t line) const {
        std::string_view key, rest;
        splitLine(trim(stripComment(this->rows[line].text)), key, rest);
        return rest;
    }

    std::size_t Document::blockEnd(std::size_t open) const {
        const int depth = this->rows[open].depth;
        for (std::size_t i = open + 1; i < this->rows.size(); ++i) {
            const auto& line = this->rows[i];
            // Its End, or (the End is missing) the next line at its level or above.
            if (line.stray || (line.depth <= depth && line.kind != LineKind::text)) {
                return i;
            }
        }
        return this->rows.size();
    }

    std::optional<std::size_t> Document::findChild(std::size_t open, std::string_view key) const {
        std::optional<std::size_t> found;
        this->forEachChild(open, [&](std::size_t i) {
            if (equalsNoCase(this->key(i), key)) {
                found = i;
            }
        });
        return found;
    }

    std::optional<std::size_t> Document::findBlock(std::string_view type, std::string_view name) const {
        std::optional<std::size_t> found;
        this->forEachBlock([&](std::size_t i) {
            if (this->key(i) == type && firstWord(this->value(i)) == name) {
                found = i;
            }
        });
        return found;
    }

    std::string fieldText(std::string_view indent, std::string_view key, std::string_view value) {
        std::string text;
        text.reserve(indent.size() + key.size() + value.size() + 3);
        text.append(indent).append(key).append(" = ").append(value);
        return text;
    }

    void Document::setField(std::size_t open, std::string_view key, std::string_view value) {
        if (const auto found = this->findChild(open, key)) {
            const std::string_view old = this->rows[*found].text;
            const auto comment = commentStart(old);
            const auto code = old.substr(0, comment);
            // The line as written up to its value ("  Weapon        = "), so aligned columns stay aligned.
            std::string text;
            const auto equals = code.find('=');
            if (equals != std::string_view::npos) {
                auto start = equals + 1;
                while (start < code.size() && (code[start] == ' ' || code[start] == '\t')) {
                    ++start;
                }
                text.assign(code.substr(0, start)).append(value);
            } else {
                text = fieldText(indentationOf(old), key, value);
            }
            if (comment != std::string_view::npos) {
                text.append(old.substr(comment));
            }
            this->setText(*found, std::move(text));
            return;
        }
        this->insert(this->blockEnd(open), {fieldText(this->childIndent(open), key, value)});
    }

    std::size_t Document::removeField(std::size_t open, std::string_view key) {
        std::size_t removed = 0;
        for (auto found = this->findChild(open, key); found && this->rows[*found].kind == LineKind::field;
             found = this->findChild(open, key)) {
            this->rows.erase(this->rows.begin() + std::ptrdiff_t(*found));
            ++removed;
        }
        if (removed > 0) {
            this->reclassify();
        }
        return removed;
    }

    void Document::insert(std::size_t at, const std::vector<std::string>& texts) {
        at = std::min(at, this->rows.size());
        // A file whose last line has no line end gets one before lines go after it.
        if (at == this->rows.size() && !this->rows.empty() && this->rows.back().end == LineEnd::none) {
            this->rows.back().end = this->lineEnd;
        }
        std::vector<Line> lines;
        lines.reserve(texts.size());
        for (const auto& text: texts) {
            lines.push_back(Line{LineKind::text, 0, text, this->lineEnd, false});
        }
        this->rows.insert(this->rows.begin() + std::ptrdiff_t(at),
                          std::make_move_iterator(lines.begin()),
                          std::make_move_iterator(lines.end()));
        this->reclassify();
    }

    void Document::erase(std::size_t first, std::size_t last) {
        last = std::min(last, this->rows.size());
        if (first >= last) {
            return;
        }
        this->rows.erase(this->rows.begin() + std::ptrdiff_t(first), this->rows.begin() + std::ptrdiff_t(last));
        this->reclassify();
    }

    void Document::eraseBlock(std::size_t open) {
        auto end = this->blockEnd(open);
        if (end < this->rows.size() && this->rows[end].kind == LineKind::close) {
            ++end;
        }
        if (end < this->rows.size() && this->rows[end].kind == LineKind::text && trim(this->rows[end].text).empty()) {
            ++end;
        }
        this->erase(open, end);
    }

    std::string Document::childIndent(std::size_t open) const {
        std::optional<std::string> indent;
        this->forEachChild(open, [&](std::size_t i) {
            if (!indent) {
                indent.emplace(indentationOf(this->rows[i].text));
            }
        });
        if (indent && !indent->empty()) {
            return *indent;
        }
        return std::string(indentationOf(this->rows[open].text)) + "  ";
    }

    void Document::setText(std::size_t line, std::string text) {
        this->rows[line].text = std::move(text);
        this->reclassify();
    }

    void Document::reclassify() {
        Scanner scanner;
        int number = 0;
        for (auto& row: this->rows) {
            const auto line = scanner.classify(row.text, ++number, row.end);
            row.kind = line.kind;
            row.depth = line.depth;
            row.stray = line.stray;
        }
    }
}
