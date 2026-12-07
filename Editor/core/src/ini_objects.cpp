#include "ini_objects.h"

#include "commands.h"

#include <algorithm>
#include <cstdlib>
#include <charconv>
#include <cstdio>
#include <unordered_map>

namespace end_editor {

    using ini::equalsNoCase;
    using ini::firstWord;
    using ini::trim;

    namespace {
        bool isObjectDefinition(std::string_view keyword) {
            return keyword == "Object" || keyword == "ObjectReskin" || keyword == "ChildObject";
        }

        // Override files wrap modules in these (ThingTemplate::parseAddModule...).
        bool isModuleWrapper(std::string_view key) {
            return equalsNoCase(key, "AddModule") || equalsNoCase(key, "ReplaceModule") ||
                   equalsNoCase(key, "InheritableModule") || equalsNoCase(key, "OverrideableByLikeKind");
        }

        void appendWord(std::string& list, std::string_view word) {
            if (word.empty()) {
                return;
            }
            if (!list.empty()) {
                list += ' ';
            }
            list += word;
        }

        template<class Number>
        std::optional<Number> readNumber(std::string_view text) {
            // "20.0", "50%", "1500 ; comment" (the comment is gone already): the leading number.
            text = firstWord(text);
            while (!text.empty() && (text.back() == '%' || text.back() == ';')) {
                text.remove_suffix(1);
            }
            const auto value = commands::parseNumber(text);
            if (!value) {
                return std::nullopt;
            }
            return Number(*value);
        }

        // "KindOf = +SELECTABLE -IMMOBILE" in an override changes the copied bits
        // (KindOfMaskType's parser); without signs the list replaces them.
        void applyKindOf(std::string& kindOf, std::string_view value) {
            if (value.empty() || (value.front() != '+' && value.front() != '-')) {
                kindOf = std::string(value);
                return;
            }
            std::vector<std::string> words;
            for (auto rest = trim(std::string_view(kindOf)); !rest.empty();) {
                const auto word = firstWord(rest);
                words.emplace_back(word);
                rest = ini::afterFirstWord(rest);
            }
            for (auto rest = value; !rest.empty();) {
                const auto word = firstWord(rest);
                rest = ini::afterFirstWord(rest);
                if (word.size() < 2) {
                    continue;
                }
                const auto bit = word.substr(1);
                const auto found = std::find_if(words.begin(), words.end(), [&](const std::string& w) {
                    return equalsNoCase(w, bit);
                });
                if (word.front() == '+' && found == words.end()) {
                    words.emplace_back(bit);
                } else if (word.front() == '-' && found != words.end()) {
                    words.erase(found);
                }
            }
            kindOf.clear();
            for (const auto& word: words) {
                appendWord(kindOf, word);
            }
        }
    }

    int weaponSlotIndex(std::string_view name) {
        for (std::size_t i = 0; i < weaponSlotNames.size(); ++i) {
            if (equalsNoCase(weaponSlotNames[i], name)) {
                return int(i);
            }
        }
        return -1;
    }

    std::optional<std::array<float, 3>> parseTint(std::string_view value) {
        std::array<float, 3> tint{};
        constexpr std::array<char, 3> names = {'R', 'G', 'B'};
        for (std::size_t i = 0; i < 3; ++i) {
            const auto word = firstWord(value);
            value = ini::afterFirstWord(value);
            if (word.size() < 3 || (word[0] != names[i] && word[0] != char(names[i] - 'A' + 'a')) || word[1] != ':') {
                return std::nullopt;
            }
            const auto number = commands::parseNumber(word.substr(2));
            if (!number || *number < 0) {
                return std::nullopt;
            }
            tint[i] = float(*number);
        }
        return tint;
    }

    std::optional<std::array<float, 3>> parseCoordinates(std::string_view value) {
        std::array<float, 3> coordinates{};
        constexpr std::array<char, 3> names = {'X', 'Y', 'Z'};
        // The game's tokens: separated by spaces, tabs and colons (INI::getSepsColon).
        auto nextToken = [&value]() {
            const auto isSeparator = [](char character) {
                return character == ' ' || character == '\t' || character == ':';
            };
            while (!value.empty() && isSeparator(value.front())) {
                value.remove_prefix(1);
            }
            std::size_t length = 0;
            while (length < value.size() && !isSeparator(value[length])) {
                ++length;
            }
            const auto token = value.substr(0, length);
            value.remove_prefix(length);
            return token;
        };
        for (std::size_t i = 0; i < names.size(); ++i) {
            const auto name = nextToken();
            if (name.size() != 1 || (name.front() != names.at(i) && name.front() != char(names.at(i) - 'A' + 'a'))) {
                return std::nullopt;
            }
            const auto number = commands::parseNumber(nextToken());
            if (!number) {
                return std::nullopt;
            }
            coordinates.at(i) = float(*number);
        }
        return coordinates;
    }

    std::string formatNumber(double value) {
        char buffer[32];
        for (int precision = 1; precision <= 9; ++precision) {
            std::snprintf(buffer, sizeof buffer, "%.*f", precision, value);
            if (const auto back = commands::parseNumber(buffer); back && float(*back) == float(value)) {
                break;
            }
        }
        return buffer;
    }

    std::string formatTint(const std::array<float, 3>& tint) {
        return "R:" + formatNumber(tint[0]) + " G:" + formatNumber(tint[1]) + " B:" + formatNumber(tint[2]);
    }

    std::string_view ObjectFieldReader::module() const {
        if (this->blocks.empty()) {
            return {};
        }
        if (isModuleWrapper(this->blocks.front())) {
            return this->blocks.size() > 1 ? std::string_view(this->blocks[1]) : std::string_view();
        }
        return this->blocks.front();
    }

    void ObjectFieldReader::line(const ini::LineView& line) {
        if (line.depth == 0) {
            return;  // the object's own opening line and its End
        }
        auto& info = this->info;
        const auto key = line.key;
        const auto rest = line.value;
        if (line.kind == ini::LineKind::open) {
            this->blocks.emplace_back(key);
            const bool atModule =
                this->blocks.size() == 1 || (this->blocks.size() == 2 && isModuleWrapper(this->blocks.front()));
            // A Draw module added to an object that has its model already (AddModule in a map's block for a copied or
            // reskinned object, e.g. the ships' house colour flag) is drawn besides that model, as the engine adds it.
            const bool addedDraw = atModule && equalsNoCase(key, "Draw") && this->blocks.size() == 2 &&
                                   equalsNoCase(this->blocks.front(), "AddModule") && !info.model.empty();
            if (addedDraw) {
                this->drawDone = true;
            }
            if (atModule && equalsNoCase(key, "Draw") && this->override && !this->drawSeen && !addedDraw) {
                // The override's own Draw module: the copied model is not drawn (ReplaceModule).
                info.model.clear();
                info.muzzleFlashes.clear();
                info.hiddenSubObjects.clear();
                info.modelOffset = {};
                info.pieces.clear();
                this->drawSeen = true;
                this->drawDone = false;
                this->modelFromDefaultState = false;
            }
            if (atModule && equalsNoCase(key, "Draw") && this->drawDone) {
                this->piece.emplace();
                this->pieceHasOffset = false;
                this->pieceModelFromDefaultState = false;
            }
            if (atModule && equalsNoCase(firstWord(rest), "AutoDepositUpdate")) {
                this->inAutoDeposit = true;
                info.depositAmount = 0;
            }
            if (this->blocks.size() == 1 && (equalsNoCase(key, "WeaponSet") || equalsNoCase(key, "ArmorSet"))) {
                const bool weapons = equalsNoCase(key, "WeaponSet");
                // The first set replaces the copied ones (DefaultThingTemplate's, or the overridden object's).
                bool& seen = weapons ? this->weaponSetSeen : this->armorSetSeen;
                if (!seen) {
                    seen = true;
                    if (weapons) {
                        info.weapons.reset();
                    } else {
                        info.armor.reset();
                    }
                }
                this->setIsDefault = true;
                this->setWeapons = {};
                this->setArmor.clear();
            }
            return;
        }
        if (line.kind == ini::LineKind::close) {
            if (this->blocks.empty()) {
                return;
            }
            const auto closed = std::move(this->blocks.back());
            this->blocks.pop_back();
            if (this->blocks.empty() && equalsNoCase(closed, "WeaponSet") && this->setIsDefault) {
                info.weapons = this->setWeapons;
            } else if (this->blocks.empty() && equalsNoCase(closed, "ArmorSet") && this->setIsDefault) {
                info.armor = this->setArmor;
            }
            const bool moduleClosed =
                this->blocks.empty() || (this->blocks.size() == 1 && isModuleWrapper(this->blocks.front()));
            if (moduleClosed) {
                this->inAutoDeposit = false;
            }
            if (moduleClosed && equalsNoCase(closed, "Draw") && this->piece) {
                // A later Draw module counts when it is moved by an Offset (the shipyard's pieces).
                if (this->pieceHasOffset && !this->piece->model.empty()) {
                    info.pieces.push_back(std::move(*this->piece));
                }
                this->piece.reset();
            } else if (moduleClosed && equalsNoCase(closed, "Draw") && !info.model.empty()) {
                this->drawDone = true;  // later Draw modules count only with an Offset (above)
            }
            return;
        }
        if (line.kind != ini::LineKind::field) {
            return;
        }
        if (this->blocks.empty()) {
            if (equalsNoCase(key, "Side")) {
                info.side = rest;
            } else if (equalsNoCase(key, "KindOf")) {
                applyKindOf(info.kindOf, rest);
            } else if (equalsNoCase(key, "Buildable")) {
                info.buildable = rest;
            } else if (equalsNoCase(key, "EditorSorting")) {
                info.editorSorting = rest;
            } else if (equalsNoCase(key, "DisplayName")) {
                info.displayName = firstWord(rest);
            } else if (equalsNoCase(key, "CommandSet")) {
                info.commandSet = firstWord(rest);
            } else if (equalsNoCase(key, "ButtonImage")) {
                info.buttonImage = firstWord(rest);
            } else if (equalsNoCase(key, "BuildCost")) {
                if (auto value = readNumber<int>(rest)) {
                    info.buildCost = value;
                }
            } else if (equalsNoCase(key, "BuildTime")) {
                if (auto value = readNumber<float>(rest)) {
                    info.buildTime = value;
                }
            } else if (equalsNoCase(key, "Scale")) {
                if (auto value = readNumber<float>(rest)) {
                    info.scale = value;
                }
            } else if (equalsNoCase(key, "ColorTint")) {
                if (auto tint = parseTint(rest)) {
                    info.tint = tint;
                }
            }
            return;
        }
        if (this->blocks.size() == 1 && equalsNoCase(this->blocks.front(), "WeaponSet")) {
            if (equalsNoCase(key, "Conditions")) {
                this->setIsDefault = rest.empty() || equalsNoCase(firstWord(rest), "None");
            } else if (equalsNoCase(key, "Weapon")) {
                const auto slot = weaponSlotIndex(firstWord(rest));
                const auto weapon = firstWord(ini::afterFirstWord(rest));
                if (slot >= 0) {
                    this->setWeapons[std::size_t(slot)] =
                        equalsNoCase(weapon, "None") ? std::string() : std::string(weapon);
                }
            }
            return;
        }
        if (this->blocks.size() == 1 && equalsNoCase(this->blocks.front(), "ArmorSet")) {
            if (equalsNoCase(key, "Conditions")) {
                this->setIsDefault = rest.empty() || equalsNoCase(firstWord(rest), "None");
            } else if (equalsNoCase(key, "Armor")) {
                this->setArmor = firstWord(rest);
            }
            return;
        }
        const auto module = this->module();
        if (this->inAutoDeposit) {
            if (equalsNoCase(key, "DepositAmount")) {
                if (auto value = readNumber<int>(rest)) {
                    info.depositAmount = value;
                }
            }
            return;
        }
        if (equalsNoCase(module, "Body")) {
            if (equalsNoCase(key, "MaxHealth")) {
                if (auto value = readNumber<float>(rest)) {
                    info.maxHealth = value;
                }
            }
            return;
        }
        if (!equalsNoCase(module, "Draw")) {
            return;
        }
        const std::size_t drawLevel = isModuleWrapper(this->blocks.front()) ? 2 : 1;
        if (this->piece) {
            this->readPieceLine(key, rest, drawLevel);
            return;
        }
        if (this->drawDone) {
            return;
        }
        if (equalsNoCase(key, "Offset") && this->blocks.size() == drawLevel) {
            if (auto offset = parseCoordinates(rest)) {
                info.modelOffset = *offset;
            }
            return;
        }
        if (equalsNoCase(key, "WeaponMuzzleFlash")) {
            // "WeaponMuzzleFlash = PRIMARY TurretFX": slot, then the bone name prefix
            appendWord(info.muzzleFlashes, firstWord(ini::afterFirstWord(rest)));
        } else if (equalsNoCase(key, "HideSubObject") &&
                   (this->blocks.size() == drawLevel || equalsNoCase(this->blocks.back(), "DefaultConditionState"))) {
            for (auto names = rest; !names.empty();) {
                const auto name = firstWord(names);
                appendWord(info.hiddenSubObjects, name);
                names = ini::afterFirstWord(names);
            }
        } else if (equalsNoCase(key, "ModelName") && this->blocks.size() == drawLevel && info.model.empty()) {
            // W3DTreeDraw (trees, bushes) names its model directly, without condition states.
            info.model = std::string(firstWord(rest));
        } else if (equalsNoCase(key, "Model")) {
            const bool inDefaultState = equalsNoCase(this->blocks.back(), "DefaultConditionState");
            if (info.model.empty() || (inDefaultState && !this->modelFromDefaultState)) {
                info.model = std::string(firstWord(rest));
                this->modelFromDefaultState = inDefaultState;
            }
        }
    }

    void ObjectFieldReader::readPieceLine(std::string_view key, std::string_view rest, std::size_t drawLevel) {
        auto& piece = *this->piece;
        if (equalsNoCase(key, "Offset") && this->blocks.size() == drawLevel) {
            if (auto offset = parseCoordinates(rest)) {
                piece.offset = *offset;
                this->pieceHasOffset = true;
            }
        } else if (equalsNoCase(key, "ModelScale") && this->blocks.size() == drawLevel) {
            const std::string text(firstWord(rest));
            char* end = nullptr;
            const float scale = std::strtof(text.c_str(), &end);
            if (end != text.c_str() && scale > 0) {
                piece.modelScale = scale;
            }
        } else if (equalsNoCase(key, "HideSubObject") && equalsNoCase(this->blocks.back(), "DefaultConditionState")) {
            for (auto names = rest; !names.empty();) {
                appendWord(piece.hiddenSubObjects, firstWord(names));
                names = ini::afterFirstWord(names);
            }
        } else if (equalsNoCase(key, "Model")) {
            const bool inDefaultState = equalsNoCase(this->blocks.back(), "DefaultConditionState");
            if (piece.model.empty() || (inDefaultState && !this->pieceModelFromDefaultState)) {
                piece.model = std::string(firstWord(rest));
                this->pieceModelFromDefaultState = inDefaultState;
            }
        }
    }

    ObjectParseResult parseObjects(std::string_view text, std::string_view sourceFile) {
        ObjectParseResult result;
        std::optional<ObjectInfo> current;
        std::optional<ObjectFieldReader> reader;
        bool foreign = false;  // inside a top-level block that is not an object
        int lastLine = 0;
        auto warn = [&](int number, const std::string& message) {
            result.warnings.push_back(std::string(sourceFile) + ":" + std::to_string(number) + ": " + message);
        };
        ini::forEachLine(text, [&](const ini::LineView& line) {
            lastLine = line.number;
            if (line.kind == ini::LineKind::text) {
                return;
            }
            if (line.depth == 0 && line.kind == ini::LineKind::open) {
                if (current) {
                    warn(line.number, "object " + current->name + " has no End");
                    current.reset();
                }
                reader.reset();
                foreign = !isObjectDefinition(line.key);
                if (foreign) {
                    warn(line.number, "unexpected line outside an object: " + std::string(line.key));
                    return;
                }
                current.emplace();
                current->definition = std::string(line.key);
                current->name = std::string(firstWord(line.value));
                current->parent = std::string(firstWord(ini::afterFirstWord(line.value)));
                current->sourceFile = std::string(sourceFile);
                current->line = line.number;
                reader.emplace(*current, false);
                return;
            }
            if (line.depth == 0 && line.kind == ini::LineKind::close) {
                if (line.stray) {
                    warn(line.number, "End outside an object");
                } else if (current) {
                    reader.reset();
                    result.objects.push_back(std::move(*current));
                    current.reset();
                }
                foreign = false;
                return;
            }
            if (reader && !foreign) {
                reader->line(line);
            }
        });
        if (current) {
            warn(lastLine + 1, "file ends inside object " + current->name);
        }
        return result;
    }

    void inheritFields(ObjectInfo& object, const ObjectInfo& parent) {
        auto inherit = [](std::string& field, const std::string& from) {
            if (field.empty()) {
                field = from;
            }
        };
        auto inheritValue = [](auto& field, const auto& from) {
            if (!field) {
                field = from;
            }
        };
        inherit(object.side, parent.side);
        inherit(object.kindOf, parent.kindOf);
        inherit(object.buildable, parent.buildable);
        inherit(object.editorSorting, parent.editorSorting);
        inherit(object.displayName, parent.displayName);
        inherit(object.model, parent.model);
        inherit(object.muzzleFlashes, parent.muzzleFlashes);
        inherit(object.hiddenSubObjects, parent.hiddenSubObjects);
        if (object.pieces.empty() && object.model == parent.model) {
            object.modelOffset = parent.modelOffset;
            object.pieces = parent.pieces;
        }
        inherit(object.commandSet, parent.commandSet);
        inherit(object.buttonImage, parent.buttonImage);
        inheritValue(object.buildCost, parent.buildCost);
        inheritValue(object.buildTime, parent.buildTime);
        inheritValue(object.scale, parent.scale);
        inheritValue(object.tint, parent.tint);
        inheritValue(object.maxHealth, parent.maxHealth);
        inheritValue(object.armor, parent.armor);
        inheritValue(object.weapons, parent.weapons);
        inheritValue(object.depositAmount, parent.depositAmount);
    }

    void resolveInheritance(std::vector<ObjectInfo>& objects) {
        // Views of the names: `objects` is not resized below.
        std::unordered_map<std::string_view, std::size_t> byName;
        byName.reserve(objects.size());
        for (std::size_t i = 0; i < objects.size(); ++i) {
            byName.emplace(objects[i].name, i);
        }
        // Parents can be children themselves; resolve each chain from its root. Depth is capped so
        // a cycle in broken data cannot loop forever.
        for (auto& object: objects) {
            const ObjectInfo* parent = &object;
            for (int depth = 0; depth < 16 && !parent->parent.empty(); ++depth) {
                const auto found = byName.find(parent->parent);
                if (found == byName.end()) {
                    break;
                }
                parent = &objects[found->second];
                inheritFields(object, *parent);
            }
        }
    }
}
