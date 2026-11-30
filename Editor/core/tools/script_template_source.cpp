#include "script_template_source.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>

namespace end_editor_tools {

    namespace {
        bool readFile(const std::filesystem::path& path, std::string& text) {
            std::ifstream file(path, std::ios::binary);
            if (!file) {
                return false;
            }
            text.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
            // A checkout with core.autocrlf (GitHub's Windows runner) has \r\n: the tables are the same.
            text.erase(std::remove(text.begin(), text.end(), '\r'), text.end());
            return true;
        }

        // The text with its comments replaced by spaces; string and character literals stay.
        std::string withoutComments(const std::string& text) {
            std::string result;
            result.reserve(text.size());
            for (std::size_t i = 0; i < text.size(); ++i) {
                const char c = text[i];
                if (c == '/' && i + 1 < text.size() && text[i + 1] == '/') {
                    while (i < text.size() && text[i] != '\n') {
                        ++i;
                    }
                    result.push_back('\n');
                } else if (c == '/' && i + 1 < text.size() && text[i + 1] == '*') {
                    i += 2;
                    while (i + 1 < text.size() && !(text[i] == '*' && text[i + 1] == '/')) {
                        ++i;
                    }
                    ++i;
                    result.push_back(' ');
                } else if (c == '"' || c == '\'') {
                    result.push_back(c);
                    for (++i; i < text.size() && text[i] != c; ++i) {
                        if (text[i] == '\\' && i + 1 < text.size()) {
                            result.push_back(text[i++]);
                        }
                        result.push_back(text[i]);
                    }
                    if (i < text.size()) {
                        result.push_back(c);
                    }
                } else {
                    result.push_back(c);
                }
            }
            return result;
        }

        // Where the block that opens at `open` (a '{') closes, skipping literals.
        std::size_t closingBrace(const std::string& text, std::size_t open) {
            int depth = 0;
            for (std::size_t i = open; i < text.size(); ++i) {
                const char c = text[i];
                if (c == '"' || c == '\'') {
                    for (++i; i < text.size() && text[i] != c; ++i) {
                        if (text[i] == '\\') {
                            ++i;
                        }
                    }
                } else if (c == '{') {
                    ++depth;
                } else if (c == '}' && --depth == 0) {
                    return i;
                }
            }
            return std::string::npos;
        }

        // The enumerators of `enum <name> { ... NUM_ITEMS }`, which count from 0 one by one.
        bool readEnum(const std::string& text,
                      const std::string& name,
                      std::vector<std::string>& values,
                      std::string& error) {
            std::smatch match;
            if (!std::regex_search(text, match, std::regex("enum\\s+" + name + "\\s*\\{"))) {
                error = "Scripts.h: no enum " + name;
                return false;
            }
            const auto open = std::size_t(match.position(0) + match.length(0) - 1);
            const auto close = closingBrace(text, open);
            if (close == std::string::npos) {
                error = "Scripts.h: enum " + name + " does not end";
                return false;
            }
            const std::string body = text.substr(open + 1, close - open - 1);
            static const std::regex item("^\\s*([A-Za-z_][A-Za-z0-9_]*)\\s*(?:=\\s*([0-9]+)\\s*)?$");
            std::size_t start = 0;
            while (start <= body.size()) {
                auto end = body.find(',', start);
                if (end == std::string::npos) {
                    end = body.size();
                }
                const std::string part = body.substr(start, end - start);
                start = end + 1;
                if (part.find_first_not_of(" \t\r\n") == std::string::npos) {
                    continue;
                }
                std::smatch parts;
                if (!std::regex_match(part, parts, item)) {
                    error = "Scripts.h: enum " + name + " has an enumerator the reader does not know: " + part;
                    return false;
                }
                if (parts[1] == "NUM_ITEMS") {
                    return true;
                }
                if (parts[2].matched && std::stoul(parts[2]) != values.size()) {
                    error = "Scripts.h: enum " + name + " does not count up from 0 at " + std::string(parts[1]);
                    return false;
                }
                values.push_back(parts[1]);
            }
            error = "Scripts.h: enum " + name + " has no NUM_ITEMS";
            return false;
        }

        // The value of adjacent string literals ("a" "b"), escapes resolved.
        std::string literalValue(const std::string& literals) {
            std::string value;
            bool inside = false;
            for (std::size_t i = 0; i < literals.size(); ++i) {
                const char c = literals[i];
                if (!inside) {
                    inside = c == '"';
                    continue;
                }
                if (c == '"') {
                    inside = false;
                } else if (c == '\\' && i + 1 < literals.size()) {
                    const char next = literals[++i];
                    value.push_back(next == 'n' ? '\n' : next == 't' ? '\t' : next == 'r' ? '\r' : next);
                } else {
                    value.push_back(c);
                }
            }
            return value;
        }

        // A string as a C++ literal.
        std::string quoted(const std::string& value) {
            std::string result = "\"";
            for (const char c: value) {
                switch (c) {
                    case '"':
                        result += "\\\"";
                        break;
                    case '\\':
                        result += "\\\\";
                        break;
                    case '\n':
                        result += "\\n";
                        break;
                    case '\t':
                        result += "\\t";
                        break;
                    case '\r':
                        result += "\\r";
                        break;
                    default:
                        if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) >= 0x7F) {
                            char octal[8];
                            std::snprintf(octal, sizeof(octal), "\\%03o", unsigned(static_cast<unsigned char>(c)));
                            result += octal;
                        } else {
                            result.push_back(c);
                        }
                }
            }
            return result + "\"";
        }

        void renderList(std::string& out,
                        const char* comment,
                        const char* array,
                        const std::vector<std::string>& types,
                        const std::vector<SourceTemplate>& templates) {
            out += "\n// ";
            out += comment;
            out += "\nconstexpr ScriptTemplate ";
            out += array;
            out += "[] = {\n";
            for (std::size_t i = 0; i < templates.size(); ++i) {
                const auto& t = templates[i];
                out += "// " + std::to_string(i) + " " + types[i] + "\n";
                out += "{" + quoted(t.internalName) + ", " + quoted(t.uiName) + ", " + std::to_string(t.numParameters) +
                       ", {";
                std::size_t parameters = std::size_t(std::max(t.numParameters, 0));
                for (std::size_t p = 0; p < t.parameters.size(); ++p) {
                    if (!t.parameters[p].empty()) {
                        parameters = std::max(parameters, p + 1);
                    }
                }
                for (std::size_t p = 0; p < parameters && p < t.parameters.size(); ++p) {
                    out += p > 0 ? ", " : "";
                    out += "P::" + (t.parameters[p].empty() ? std::string("INT") : t.parameters[p]);
                }
                out += "}, " + std::to_string(t.numUiStrings) + ", {";
                std::size_t strings = std::size_t(std::max(t.numUiStrings, 0));
                for (std::size_t s = 0; s < t.uiStrings.size(); ++s) {
                    if (!t.uiStrings[s].empty()) {
                        strings = std::max(strings, s + 1);
                    }
                }
                for (std::size_t s = 0; s < strings && s < t.uiStrings.size(); ++s) {
                    out += s > 0 ? ", " : "";
                    out += quoted(t.uiStrings[s]);
                }
                out += "}},\n";
            }
            out += "};\n";
        }

        const char* const header =
            "// Generated by `end-editor-cli --script-templates <repository>` from the engine's\n"
            "// GeneralsMD/Code/GameEngine/Include/GameLogic/Scripts.h and\n"
            "// GeneralsMD/Code/GameEngine/Source/GameLogic/ScriptEngine/ScriptEngine.cpp (ScriptEngine::init).\n"
            "// Do not edit: a core test compares it with what those files say now.\n";
    }

    bool
    readScriptTemplateSources(const std::filesystem::path& repository, SourceTemplates& result, std::string& error) {
        result = SourceTemplates{};
        std::string headerText, engineText;
        if (!readFile(repository / scriptsHeaderPath, headerText)) {
            error = "cannot read " + (repository / scriptsHeaderPath).string();
            return false;
        }
        if (!readFile(repository / scriptEnginePath, engineText)) {
            error = "cannot read " + (repository / scriptEnginePath).string();
            return false;
        }
        headerText = withoutComments(headerText);
        engineText = withoutComments(engineText);
        if (!readEnum(headerText, "ParameterType", result.parameterTypes, error) ||
            !readEnum(headerText, "ConditionType", result.conditionTypes, error) ||
            !readEnum(headerText, "ScriptActionType", result.actionTypes, error)) {
            return false;
        }
        result.conditions.resize(result.conditionTypes.size());
        result.actions.resize(result.actionTypes.size());

        std::map<std::string, std::size_t> conditionIndex, actionIndex, parameterIndex;
        for (std::size_t i = 0; i < result.conditionTypes.size(); ++i) {
            conditionIndex[result.conditionTypes[i]] = i;
        }
        for (std::size_t i = 0; i < result.actionTypes.size(); ++i) {
            actionIndex[result.actionTypes[i]] = i;
        }
        for (std::size_t i = 0; i < result.parameterTypes.size(); ++i) {
            parameterIndex[result.parameterTypes[i]] = i;
        }

        const auto init = engineText.find("void ScriptEngine::init()");
        const auto open = init == std::string::npos ? init : engineText.find('{', init);
        const auto close = open == std::string::npos ? open : closingBrace(engineText, open);
        if (close == std::string::npos) {
            error = "ScriptEngine.cpp: no ScriptEngine::init()";
            return false;
        }

        static const std::regex select("^(?:Template\\s*\\*\\s*)?curTemplate\\s*=\\s*&\\s*m_(action|condition)"
                                       "Templates\\s*\\[\\s*(ScriptAction|Condition)\\s*::\\s*(\\w+)\\s*\\]$");
        static const std::regex text(
            "^curTemplate\\s*->\\s*m_(internalName|uiName)\\s*=\\s*((?:\"(?:[^\"\\\\]|\\\\.)*\"\\s*)+)$");
        static const std::regex count("^curTemplate\\s*->\\s*m_(numParameters|numUiStrings)\\s*=\\s*([0-9]+)$");
        static const std::regex parameter(
            "^curTemplate\\s*->\\s*m_parameters\\s*\\[\\s*([0-9]+)\\s*\\]\\s*=\\s*Parameter\\s*::\\s*(\\w+)$");
        static const std::regex uiString(
            "^curTemplate\\s*->\\s*m_uiStrings\\s*\\[\\s*([0-9]+)\\s*\\]\\s*=\\s*((?:\"(?:[^\"\\\\]|\\\\.)*\"\\s*)+)$");

        SourceTemplate* current = nullptr;
        std::string statement;
        int templateCount = 0;
        const auto finish = [&]() -> bool {
            const auto first = statement.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) {
                statement.clear();
                return true;
            }
            const auto last = statement.find_last_not_of(" \t\r\n");
            const std::string s = statement.substr(first, last - first + 1);
            statement.clear();
            if (s.find("curTemplate") == std::string::npos) {
                return true;
            }
            std::smatch m;
            if (std::regex_match(s, m, select)) {
                const bool action = m[1] == "action";
                if (action != (m[2] == "ScriptAction")) {
                    error = "ScriptEngine.cpp: a template of the wrong list: " + s;
                    return false;
                }
                auto& index = action ? actionIndex : conditionIndex;
                const auto found = index.find(m[3]);
                if (found == index.end()) {
                    error = "ScriptEngine.cpp: a template of no enumerator: " + s;
                    return false;
                }
                current = &(action ? result.actions : result.conditions)[found->second];
                ++templateCount;
                return true;
            }
            if (current == nullptr) {
                error = "ScriptEngine.cpp: a field set before a template is chosen: " + s;
                return false;
            }
            if (std::regex_match(s, m, text)) {
                (m[1] == "internalName" ? current->internalName : current->uiName) = literalValue(m[2]);
            } else if (std::regex_match(s, m, count)) {
                (m[1] == "numParameters" ? current->numParameters : current->numUiStrings) = std::stoi(m[2]);
            } else if (std::regex_match(s, m, parameter)) {
                const auto at = std::stoul(m[1]);
                if (at >= current->parameters.size() || parameterIndex.count(m[2]) == 0) {
                    error = "ScriptEngine.cpp: a parameter the reader does not know: " + s;
                    return false;
                }
                current->parameters[at] = m[2];
            } else if (std::regex_match(s, m, uiString)) {
                const auto at = std::stoul(m[1]);
                if (at >= current->uiStrings.size()) {
                    error = "ScriptEngine.cpp: a ui string past MAX_PARMS: " + s;
                    return false;
                }
                current->uiStrings[at] = literalValue(m[2]);
            } else {
                error = "ScriptEngine.cpp: a template statement the reader does not know: " + s;
                return false;
            }
            return true;
        };
        for (std::size_t i = open + 1; i < close; ++i) {
            const char c = engineText[i];
            if (c == '"' || c == '\'') {
                statement.push_back(c);
                for (++i; i < close && engineText[i] != c; ++i) {
                    if (engineText[i] == '\\') {
                        statement.push_back(engineText[i++]);
                    }
                    statement.push_back(engineText[i]);
                }
                statement.push_back(c);
            } else if (c == ';' || c == '{' || c == '}') {
                if (!finish()) {
                    return false;
                }
            } else {
                statement.push_back(c);
            }
        }
        if (!finish()) {
            return false;
        }
        if (templateCount == 0) {
            error = "ScriptEngine.cpp: ScriptEngine::init() sets no templates";
            return false;
        }
        return true;
    }

    std::string renderParameterTypes(const SourceTemplates& templates) {
        std::string out = header;
        out += "// Parameter::ParameterType, in order: the enumerators of end_editor::ScriptParameterType.\n";
        for (const auto& name: templates.parameterTypes) {
            out += "END_EDITOR_PARAMETER_TYPE(" + name + ")\n";
        }
        return out;
    }

    std::string renderTemplates(const SourceTemplates& templates) {
        std::string out = header;
        out += "// {internal name, ui name, parameter count, parameter types, ui string count, ui strings}, one per\n"
               "// type in the order of the engine's enums (P is end_editor::ScriptParameterType).\n";
        renderList(out,
                   "Condition::ConditionType",
                   "conditionTemplateData",
                   templates.conditionTypes,
                   templates.conditions);
        renderList(out,
                   "ScriptAction::ScriptActionType",
                   "actionTemplateData",
                   templates.actionTypes,
                   templates.actions);
        return out;
    }
}
