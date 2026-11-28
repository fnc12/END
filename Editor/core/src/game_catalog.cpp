#include "game_catalog.h"

#include "commands.h"

#include <charconv>

namespace end_editor {

    using ini::equalsNoCase;
    using ini::firstWord;

    namespace {
        std::optional<float> number(std::string_view text) {
            const auto value = commands::parseNumber(firstWord(text));
            return value ? std::optional<float>(float(*value)) : std::nullopt;
        }

        // Calls visit(type, name, lines...) per top-level block: open(type, name, line number),
        // then line(view) for each line inside it.
        template<class Open, class Line>
        void forEachBlock(std::string_view text, Open&& open, Line&& line) {
            bool inside = false;
            ini::forEachLine(text, [&](const ini::LineView& view) {
                if (view.depth == 0 && view.kind == ini::LineKind::open) {
                    inside = open(view.key, firstWord(view.value), view.number);
                    return;
                }
                if (view.depth == 0 && view.kind == ini::LineKind::close) {
                    inside = false;
                    return;
                }
                if (inside) {
                    line(view);
                }
            });
        }
    }

    void readButtonLine(ButtonInfo& button, const ini::LineView& line) {
        if (line.kind != ini::LineKind::field || line.depth != 1) {
            return;
        }
        const auto key = line.key;
        const auto value = std::string(firstWord(line.value));
        if (equalsNoCase(key, "Command")) {
            button.command = value;
        } else if (equalsNoCase(key, "Object")) {
            button.object = value;
        } else if (equalsNoCase(key, "WeaponSlot")) {
            button.weaponSlot = value;
        } else if (equalsNoCase(key, "SpecialPower")) {
            button.specialPower = value;
        } else if (equalsNoCase(key, "Upgrade")) {
            button.upgrade = equalsNoCase(value, "None") ? std::string() : value;
        } else if (equalsNoCase(key, "TextLabel")) {
            button.textLabel = value;
        } else if (equalsNoCase(key, "ButtonImage")) {
            button.buttonImage = value;
        } else if (equalsNoCase(key, "DescriptLabel")) {
            button.descriptLabel = value;
        }
    }

    void readCommandSetLine(CommandSetInfo& set, const ini::LineView& line) {
        if (line.kind != ini::LineKind::field || line.depth != 1) {
            return;
        }
        int slot = 0;
        const auto key = line.key;
        const auto [end, error] = std::from_chars(key.data(), key.data() + key.size(), slot);
        if (error == std::errc() && end == key.data() + key.size() && slot >= 1 && slot <= int(commandSetSlots)) {
            set.slots[std::size_t(slot - 1)] = std::string(firstWord(line.value));
        }
    }

    void readWeaponLine(WeaponInfo& weapon, const ini::LineView& line) {
        if (line.kind != ini::LineKind::field || line.depth != 1) {
            return;
        }
        if (equalsNoCase(line.key, "PrimaryDamage")) {
            weapon.primaryDamage = number(line.value);
        } else if (equalsNoCase(line.key, "SecondaryDamage")) {
            weapon.secondaryDamage = number(line.value);
        }
    }

    void GameCatalog::clear() {
        this->buttons.clear();
        this->commandSets.clear();
        this->weapons.clear();
        this->armors.clear();
        this->specialPowers.clear();
        this->upgrades.clear();
        this->strings.clear();
    }

    void GameCatalog::read(const GameFiles& files, std::vector<std::string>& warnings) {
        this->clear();
        std::string text;  // one buffer for every file
        const auto read = [&](const char* path) {
            if (!files.read(path, text)) {
                return false;
            }
            return true;
        };
        for (const auto* path: {"data/ini/default/commandbutton.ini", "data/ini/commandbutton.ini"}) {
            if (!read(path)) {
                continue;
            }
            ButtonInfo* current = nullptr;
            forEachBlock(
                text,
                [&](std::string_view type, std::string_view name, int line) {
                    if (type != "CommandButton") {
                        return false;
                    }
                    auto& button = this->buttons[std::string(name)];
                    button = ButtonInfo{};
                    button.name = std::string(name);
                    button.source = Source{path, line};
                    current = &button;
                    return true;
                },
                [&](const ini::LineView& line) {
                    readButtonLine(*current, line);
                });
        }
        if (read("data/ini/commandset.ini")) {
            CommandSetInfo* current = nullptr;
            forEachBlock(
                text,
                [&](std::string_view type, std::string_view name, int line) {
                    if (type != "CommandSet") {
                        return false;
                    }
                    auto& set = this->commandSets[std::string(name)];
                    set = CommandSetInfo{};
                    set.name = std::string(name);
                    set.source = Source{"data/ini/commandset.ini", line};
                    current = &set;
                    return true;
                },
                [&](const ini::LineView& line) {
                    readCommandSetLine(*current, line);
                });
        } else {
            warnings.push_back("data/ini/commandset.ini: cannot read");
        }
        for (const auto* path: {"data/ini/default/weapon.ini", "data/ini/weapon.ini"}) {
            if (!read(path)) {
                continue;
            }
            WeaponInfo* current = nullptr;
            forEachBlock(
                text,
                [&](std::string_view type, std::string_view name, int line) {
                    if (type != "Weapon") {
                        return false;
                    }
                    auto& weapon = this->weapons[std::string(name)];
                    weapon = WeaponInfo{};
                    weapon.name = std::string(name);
                    weapon.source = Source{path, line};
                    current = &weapon;
                    return true;
                },
                [&](const ini::LineView& line) {
                    readWeaponLine(*current, line);
                });
        }
        // Only the names of these.
        const auto names = [&](const char* path, std::string_view type, std::vector<std::string>& out) {
            if (!read(path)) {
                return;
            }
            forEachBlock(
                text,
                [&](std::string_view blockType, std::string_view name, int) {
                    if (blockType == type) {
                        out.emplace_back(name);
                    }
                    return false;
                },
                [](const ini::LineView&) {});
        };
        names("data/ini/default/armor.ini", "Armor", this->armors);
        names("data/ini/armor.ini", "Armor", this->armors);
        names("data/ini/default/specialpower.ini", "SpecialPower", this->specialPowers);
        names("data/ini/specialpower.ini", "SpecialPower", this->specialPowers);
        names("data/ini/default/upgrade.ini", "Upgrade", this->upgrades);
        names("data/ini/upgrade.ini", "Upgrade", this->upgrades);
        if (read("data/english/generals.csf")) {
            this->strings.read(text);
        }
    }

    std::vector<std::string> readBlockLines(const GameFiles& files, const Source& source) {
        std::vector<std::string> lines;
        std::string text;
        if (source.file.empty() || !files.read(source.file, text)) {
            return lines;
        }
        bool inside = false;
        ini::forEachLine(text, [&](const ini::LineView& line) {
            if (line.number == source.line) {
                inside = line.kind == ini::LineKind::open && line.depth == 0;
            } else if (inside && line.depth == 0 && line.kind == ini::LineKind::open) {
                inside = false;  // the block had no End
            }
            if (!inside) {
                return;
            }
            lines.emplace_back(line.text);
            if (line.depth == 0 && line.kind == ini::LineKind::close) {
                inside = false;
            }
        });
        return lines;
    }
}
