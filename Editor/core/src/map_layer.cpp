#include "map_layer.h"

#include <algorithm>

namespace end_editor {

    using ini::equalsNoCase;
    using ini::firstWord;
    using ini::LineKind;
    using ini::trim;

    namespace {
        constexpr int maxChain = 16;  // copies of copies; a cycle in broken data stops here
        constexpr std::string_view defaultTemplate = "DefaultThingTemplate";
        constexpr std::string_view mapLabelPrefix = "MAP:";

        // Where a new block goes: after the blocks it needs, before those that need it (the game
        // looks a weapon, an object or a button up when it reads a line naming it).
        // ObjectReskin blocks go before every Object block: a reskin of an object that an earlier
        // block of the same map.ini overrides loses its own settings in the game.
        int rankOf(std::string_view type) {
            if (type == "ObjectReskin") {
                return 1;
            }
            if (type == "Object") {
                return 2;
            }
            if (type == "CommandButton") {
                return 3;
            }
            if (type == "CommandSet") {
                return 4;
            }
            return 0;
        }

        bool isModuleKey(std::string_view key) {
            return equalsNoCase(key, "Draw") || equalsNoCase(key, "Body") || equalsNoCase(key, "Behavior") ||
                   equalsNoCase(key, "ClientUpdate") || equalsNoCase(key, "ClientBehavior");
        }

        bool isWrapper(std::string_view key) {
            return equalsNoCase(key, "AddModule") || equalsNoCase(key, "ReplaceModule");
        }

        bool isBuildCommand(std::string_view command) {
            return equalsNoCase(command, "UNIT_BUILD") || equalsNoCase(command, "DOZER_CONSTRUCT");
        }

        ini::LineView viewOf(const ini::Document& document, std::size_t i) {
            const auto& line = document.lines()[i];
            ini::LineView view;
            view.number = int(i + 1);
            view.kind = line.kind;
            view.depth = line.depth;
            view.text = line.text;
            view.end = line.end;
            view.stray = line.stray;
            if (line.kind == LineKind::field || line.kind == LineKind::open || line.kind == LineKind::close) {
                ini::splitLine(trim(ini::stripComment(line.text)), view.key, view.value);
            }
            return view;
        }

        std::string joinLines(const std::vector<std::string>& lines) {
            std::string text;
            for (const auto& line: lines) {
                text.append(line).append("\n");
            }
            return text;
        }

        // Lines [open, its End] of a document.
        std::vector<std::string> linesOf(const ini::Document& document, std::size_t open) {
            std::vector<std::string> lines;
            auto end = document.blockEnd(open);
            if (end < document.size() && document.lines()[end].kind == LineKind::close) {
                ++end;
            }
            for (std::size_t i = open; i < end; ++i) {
                lines.push_back(document.lines()[i].text);
            }
            return lines;
        }

        std::string indentOf(std::string_view text) {
            std::size_t n = 0;
            while (n < text.size() && (text[n] == ' ' || text[n] == '\t')) {
                ++n;
            }
            return std::string(text.substr(0, n));
        }

        // A copied block's lines moved to another indentation (its first line's becomes `indent`).
        std::vector<std::string> reindent(std::vector<std::string> lines, const std::string& indent) {
            if (lines.empty()) {
                return lines;
            }
            const auto old = indentOf(lines.front());
            for (auto& line: lines) {
                if (line.compare(0, old.size(), old) == 0) {
                    line = indent + line.substr(old.size());
                } else {
                    line = indent + std::string(trim(line));
                }
            }
            return lines;
        }

        bool validName(std::string_view name) {
            return !name.empty() && std::all_of(name.begin(), name.end(), [](char c) {
                return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
            });
        }

        std::string slotKey(int slot) {
            return std::to_string(slot);
        }
    }

    std::string_view layerKindName(LayerKind kind) {
        switch (kind) {
            case LayerKind::copy:
                return "copy";
            case LayerKind::override:
                return "override";
            case LayerKind::own:
                return "map";
        }
        return "";
    }

    std::string_view setLayerName(SetLayer layer) {
        switch (layer) {
            case SetLayer::game:
                return "game";
            case SetLayer::override:
                return "override";
            case SetLayer::map:
                return "map";
        }
        return "";
    }

    std::string_view noteLevelName(NoteLevel level) {
        return level == NoteLevel::error ? "error" : "warning";
    }

    void MapLayer::setGame(Game game) {
        this->game = std::move(game);
        this->refresh();
    }

    void MapLayer::load(std::optional<std::string> iniText, std::optional<std::string> stringsText) {
        this->hadIni = iniText.has_value();
        this->hadStrings = stringsText.has_value();
        this->files.ini = ini::Document::parse(iniText.value_or(std::string()));
        this->files.strings = MapStrings::parse(stringsText.value_or(std::string()));
        this->files.triggers.clear();
        this->files.mapSlotRules = MapSlotRules{};
        this->saved = this->files;
        this->refresh();
    }

    void MapLayer::restore(const LayerFiles& files) {
        this->files = files;
        this->refresh();
    }

    void MapLayer::setTriggers(std::string text) {
        this->files.triggers = std::move(text);
    }

    void MapLayer::loadTriggers(std::string text) {
        this->files.triggers = text;
        this->saved.triggers = std::move(text);
    }

    void MapLayer::setSlotRules(MapSlotRules mapSlotRules) {
        this->files.mapSlotRules = std::move(mapSlotRules);
    }

    void MapLayer::loadSlotRules(MapSlotRules mapSlotRules) {
        this->files.mapSlotRules = mapSlotRules;
        this->saved.mapSlotRules = std::move(mapSlotRules);
    }

    void MapLayer::clear() {
        this->load(std::nullopt, std::nullopt);
    }

    std::optional<std::string> MapLayer::iniText() const {
        if (!this->hadIni && this->files.ini.empty()) {
            return std::nullopt;
        }
        return this->files.ini.render();
    }

    std::optional<std::string> MapLayer::stringsText() const {
        if (!this->hadStrings && this->files.strings.empty()) {
            return std::nullopt;
        }
        return this->files.strings.render();
    }

    bool MapLayer::empty() const {
        return this->files.ini.empty() && this->files.strings.empty();
    }

    const LayerObject* MapLayer::find(std::string_view name) const {
        for (const auto& object: this->layerObjects) {
            if (object.name == name) {
                return &object;
            }
        }
        return nullptr;
    }

    const ObjectInfo* MapLayer::effective(std::string_view name) const {
        const auto found = this->mapObjects.find(name);
        return found == this->mapObjects.end() ? nullptr : &found->second;
    }

    bool MapLayer::isGameObject(std::string_view name) const {
        return name != defaultTemplate && this->game.findObject && this->game.findObject(name);
    }

    const ObjectInfo* MapLayer::anyObject(std::string_view name) const {
        if (const auto* info = this->effective(name)) {
            return info;
        }
        return this->game.findObject ? this->game.findObject(name) : nullptr;
    }

    const ButtonInfo* MapLayer::button(std::string_view name) const {
        if (const auto found = this->mapButtons.find(name); found != this->mapButtons.end()) {
            return &found->second;
        }
        if (this->game.catalog) {
            if (const auto found = this->game.catalog->buttons.find(name); found != this->game.catalog->buttons.end()) {
                return &found->second;
            }
        }
        return nullptr;
    }

    const WeaponInfo* MapLayer::weapon(std::string_view name) const {
        if (const auto found = this->mapWeapons.find(name); found != this->mapWeapons.end()) {
            return &found->second;
        }
        if (this->game.catalog) {
            if (const auto found = this->game.catalog->weapons.find(name); found != this->game.catalog->weapons.end()) {
                return &found->second;
            }
        }
        return nullptr;
    }

    const CommandSetInfo* MapLayer::commandSet(std::string_view name) const {
        if (const auto found = this->mapSets.find(name); found != this->mapSets.end()) {
            return &found->second;
        }
        if (this->game.catalog) {
            if (const auto found = this->game.catalog->commandSets.find(name);
                found != this->game.catalog->commandSets.end()) {
                return &found->second;
            }
        }
        return nullptr;
    }

    const std::string* MapLayer::text(std::string_view label) const {
        if (label.empty()) {
            return nullptr;
        }
        if (const auto* text = this->files.strings.find(label)) {
            return text;
        }
        return this->game.catalog ? this->game.catalog->strings.find(label) : nullptr;
    }

    void MapLayer::walk(std::size_t open, const std::function<void(const ini::LineView&)>& visit) const {
        auto end = this->files.ini.blockEnd(open);
        if (end < this->files.ini.size() && this->files.ini.lines()[end].kind == LineKind::close) {
            ++end;
        }
        for (std::size_t i = open; i < end; ++i) {
            visit(viewOf(this->files.ini, i));
        }
    }

    void MapLayer::refresh() {
        this->layerObjects.clear();
        this->layerNotes.clear();
        this->mapObjects.clear();
        this->mapSets.clear();
        this->mapButtons.clear();
        this->mapWeapons.clear();
        this->newSets.clear();
        this->newButtons.clear();
        this->newWeapons.clear();
        const auto* catalog = this->game.catalog;
        auto note = [this](std::string object, NoteLevel level, std::string text) {
            this->layerNotes.push_back(LayerNote{std::move(object), level, std::move(text)});
        };
        const auto weaponKnown = [&](std::string_view weapon) {
            return equalsNoCase(weapon, "None") || this->mapWeapons.count(weapon) ||
                   (catalog && catalog->weapons.count(weapon));
        };
        struct Listed {
            std::string name;
            LayerKind kind;
            int line;
        };
        std::vector<Listed> listed;
        std::set<std::string, std::less<>> overridden;  // names with an Object block so far
        const auto& lines = this->files.ini.lines();
        for (std::size_t i = 0; i < lines.size(); ++i) {
            const auto& line = lines[i];
            const auto number = std::to_string(i + 1);
            if (line.depth == 0 && line.kind == LineKind::close && line.stray) {
                note("",
                     NoteLevel::error,
                     "map.ini line " + number + ": End without a block; the game stops reading map.ini there");
                continue;
            }
            if (line.depth != 0 || line.kind != LineKind::open) {
                continue;
            }
            if (line.stray) {
                note("", NoteLevel::error, "map.ini line " + number + ": the block before it has no End");
            }
            const auto type = std::string(this->files.ini.key(i));
            const auto value = this->files.ini.value(i);
            const auto name = std::string(firstWord(value));
            const auto second = std::string(firstWord(ini::afterFirstWord(value)));
            if (type == "Object" || type == "ObjectReskin") {
                if (name.empty()) {
                    note("", NoteLevel::error, "map.ini line " + number + ": " + type + " without a name");
                    continue;
                }
                ObjectInfo info;
                LayerKind kind = LayerKind::override;
                if (type == "ObjectReskin") {
                    const auto* base = this->anyObject(second);
                    if (!base) {
                        note(name,
                             NoteLevel::error,
                             "ObjectReskin " + name + " (line " + number + "): there is no object " + second +
                                 " before it; the game stops reading map.ini there");
                        continue;
                    }
                    if (overridden.count(second)) {
                        note(name,
                             NoteLevel::warning,
                             "ObjectReskin " + name + " (line " + number + ") comes after a block that changes " +
                                 second + "; the game then loses the reskin's own settings (put it first)");
                    }
                    info = *base;
                    info.definition = "ObjectReskin";
                    info.parent = second;
                    kind = this->isGameObject(name) ? LayerKind::override : LayerKind::copy;
                } else if (const auto* prior = this->anyObject(name); prior && name != defaultTemplate) {
                    info = *prior;
                    const auto known = std::find_if(listed.begin(), listed.end(), [&](const Listed& item) {
                        return item.name == name;
                    });
                    kind = known == listed.end() ? LayerKind::override : known->kind;
                } else {
                    if (this->game.findObject) {
                        if (const auto* defaults = this->game.findObject(defaultTemplate)) {
                            info = *defaults;
                        }
                    }
                    info.definition = "Object";
                    info.parent.clear();
                    kind = LayerKind::own;
                }
                if (type == "Object") {
                    overridden.insert(name);
                }
                info.name = name;
                info.sourceFile = "map.ini";
                info.line = int(i + 1);
                ObjectFieldReader reader(info, true);
                this->walk(i, [&](const ini::LineView& view) {
                    reader.line(view);
                    if (view.kind == LineKind::open && view.depth == 1 && isModuleKey(view.key)) {
                        note(name,
                             NoteLevel::error,
                             name + ": the module on line " + std::to_string(view.number) +
                                 " is not inside AddModule or ReplaceModule; the game refuses that in map.ini");
                    }
                    if (view.kind == LineKind::field && equalsNoCase(view.key, "Weapon") && view.depth == 2) {
                        const auto weapon = firstWord(ini::afterFirstWord(view.value));
                        if (!weapon.empty() && !weaponKnown(weapon)) {
                            note(name,
                                 NoteLevel::error,
                                 name + ": no weapon " + std::string(weapon) + " (line " + std::to_string(view.number) +
                                     ")");
                        }
                    }
                });
                this->mapObjects[name] = std::move(info);
                if (std::none_of(listed.begin(), listed.end(), [&](const Listed& item) {
                        return item.name == name;
                    })) {
                    listed.push_back(Listed{name, kind, int(i + 1)});
                }
            } else if (type == "CommandButton") {
                ButtonInfo button;
                if (const auto* prior = this->button(name)) {
                    button = *prior;
                } else {
                    this->newButtons.insert(name);
                }
                button.name = name;
                button.source = Source{"map.ini", int(i + 1)};
                this->walk(i, [&](const ini::LineView& view) {
                    readButtonLine(button, view);
                });
                if (isBuildCommand(button.command) && !button.object.empty() && !this->anyObject(button.object)) {
                    note("",
                         NoteLevel::error,
                         "CommandButton " + name + " builds " + button.object +
                             ", which is not defined before it (line " + number + ")");
                }
                this->mapButtons[name] = std::move(button);
            } else if (type == "CommandSet") {
                CommandSetInfo set;
                if (const auto* prior = this->commandSet(name)) {
                    set = *prior;
                } else {
                    this->newSets.insert(name);
                }
                set.name = name;
                set.source = Source{"map.ini", int(i + 1)};
                this->walk(i, [&](const ini::LineView& view) {
                    readCommandSetLine(set, view);
                    if (view.kind == LineKind::field && view.depth == 1) {
                        const auto buttonName = firstWord(view.value);
                        if (!this->button(buttonName)) {
                            note("",
                                 NoteLevel::error,
                                 "CommandSet " + name + ": no CommandButton " + std::string(buttonName) +
                                     " before line " + std::to_string(view.number) +
                                     "; the game stops reading map.ini there");
                        }
                    }
                });
                this->mapSets[name] = std::move(set);
            } else if (type == "Weapon") {
                WeaponInfo weapon;
                if (const auto found = this->mapWeapons.find(name); found != this->mapWeapons.end()) {
                    weapon = found->second;
                } else if (catalog && catalog->weapons.count(name)) {
                    weapon = catalog->weapons.find(name)->second;
                } else {
                    this->newWeapons.insert(name);
                }
                weapon.name = name;
                weapon.source = Source{"map.ini", int(i + 1)};
                this->walk(i, [&](const ini::LineView& view) {
                    readWeaponLine(weapon, view);
                });
                this->mapWeapons[name] = std::move(weapon);
            } else if (!ini::isBlockType(type)) {
                note("",
                     NoteLevel::error,
                     "map.ini line " + number + ": \"" + type +
                         "\" is not a block the game knows; it stops reading map.ini there");
            }
        }

        // Game objects whose command set this map changes.
        if (this->game.objects) {
            for (const auto& object: *this->game.objects) {
                if (object.commandSet.empty() || object.name == defaultTemplate ||
                    !this->mapSets.count(object.commandSet) || this->newSets.count(object.commandSet) ||
                    this->mapObjects.count(object.name)) {
                    continue;
                }
                this->mapObjects[object.name] = object;
                listed.push_back(Listed{object.name, LayerKind::override, 0});
            }
        }

        for (const auto& item: listed) {
            LayerObject object;
            object.name = item.name;
            object.kind = item.kind;
            object.line = item.line;
            object.info = this->mapObjects[item.name];
            const auto& info = object.info;
            if (const auto* text = this->text(info.displayName)) {
                object.displayText = *text;
            }
            const auto& name = object.name;
            if (!info.commandSet.empty()) {
                if (const auto* set = this->commandSet(info.commandSet)) {
                    object.slots = set->slots;
                    object.setLayer = this->newSets.count(info.commandSet)   ? SetLayer::map
                                      : this->mapSets.count(info.commandSet) ? SetLayer::override
                                                                             : SetLayer::game;
                } else {
                    note(name, NoteLevel::error, name + ": no CommandSet " + info.commandSet);
                }
            }
            if (info.weapons) {
                for (std::size_t slot = 0; slot < 3; ++slot) {
                    auto& weapon = object.weapons[slot];
                    weapon.weapon = (*info.weapons)[slot];
                    if (weapon.weapon.empty()) {
                        continue;
                    }
                    if (const auto found = this->mapWeapons.find(weapon.weapon); found != this->mapWeapons.end()) {
                        weapon.damage = found->second.primaryDamage;
                        weapon.mapWeapon = true;
                    } else if (catalog && catalog->weapons.count(weapon.weapon)) {
                        weapon.damage = catalog->weapons.find(weapon.weapon)->second.primaryDamage;
                    }
                }
            }
            const std::array<std::string, commandSetSlots>* gameSlots = nullptr;
            if (catalog && object.setLayer != SetLayer::map) {
                if (const auto found = catalog->commandSets.find(info.commandSet);
                    found != catalog->commandSets.end()) {
                    gameSlots = &found->second.slots;
                }
            }
            for (std::size_t slot = 0; slot < commandSetSlots; ++slot) {
                const auto& buttonName = object.slots[slot];
                if (buttonName.empty()) {
                    continue;
                }
                // Only what the map changes: the game's own sets are as the game has them.
                if (gameSlots && (*gameSlots)[slot] == buttonName) {
                    continue;
                }
                const auto* button = this->button(buttonName);
                if (!button) {
                    note(name,
                         NoteLevel::error,
                         name + ": slot " + std::to_string(slot + 1) + " has no CommandButton " + buttonName);
                    continue;
                }
                if (slot >= shownCommandSlots) {
                    note(name,
                         NoteLevel::warning,
                         name + ": slot " + std::to_string(slot + 1) + " (" + buttonName +
                             ") is not shown; the control bar has 14 buttons");
                }
                if (equalsNoCase(button->command, "FIRE_WEAPON")) {
                    const auto weaponSlot =
                        weaponSlotIndex(button->weaponSlot.empty() ? "PRIMARY" : button->weaponSlot);
                    if (weaponSlot >= 0 && object.weapons[std::size_t(weaponSlot)].weapon.empty()) {
                        note(name,
                             NoteLevel::warning,
                             name + ": " + buttonName + " fires its " +
                                 std::string(weaponSlotNames[std::size_t(weaponSlot)]) +
                                 " weapon, which its WeaponSet (Conditions = None) does not have");
                    }
                }
                if (isBuildCommand(button->command) && !button->object.empty() && !this->anyObject(button->object)) {
                    note(name,
                         NoteLevel::error,
                         name + ": " + buttonName + " builds " + button->object + ", which does not exist");
                }
            }
            if (std::any_of(object.displayText.begin(),
                            object.displayText.end(),
                            [](char c) {
                                return static_cast<unsigned char>(c) >= 0x80;
                            }) &&
                !this->files.strings.isUtf8() && this->files.strings.find(info.displayName)) {
                note(name,
                     NoteLevel::warning,
                     name + ": the game shows map.str text as Latin-1; other letters come out wrong");
            }
            this->layerObjects.push_back(std::move(object));
        }
    }

    std::string MapLayer::checkNewName(const std::string& name) const {
        if (!validName(name)) {
            return "A name is letters, digits and _ only";
        }
        if (this->anyObject(name) || this->files.ini.findBlock("ObjectReskin", name) ||
            this->files.ini.findBlock("Object", name)) {
            return "There is an object " + name + " already";
        }
        return "";
    }

    std::string MapLayer::setIni(std::string_view text) {
        this->files.ini = ini::Document::parse(text);
        return this->done();
    }

    std::string MapLayer::done() {
        this->refresh();
        return "";
    }

    std::optional<std::size_t> MapLayer::findObjectBlock(std::string_view name) const {
        if (auto block = this->files.ini.findBlock("Object", name)) {
            return block;
        }
        return this->files.ini.findBlock("ObjectReskin", name);
    }

    std::size_t MapLayer::insertBlock(int rank, std::vector<std::string> lines) {
        std::size_t at = this->files.ini.size();
        this->files.ini.forEachBlock([&](std::size_t i) {
            if (at == this->files.ini.size() && rankOf(this->files.ini.key(i)) > rank) {
                at = i;
            }
        });
        if (at < this->files.ini.size()) {
            // Before that block and the comment lines right above it.
            while (at > 0 && this->files.ini.lines()[at - 1].kind == LineKind::text &&
                   !trim(this->files.ini.lines()[at - 1].text).empty() && this->files.ini.lines()[at - 1].depth == 0) {
                --at;
            }
            lines.emplace_back();
            this->files.ini.insert(at, lines);
            return at;
        }
        std::size_t offset = 0;
        if (!this->files.ini.lines().empty() && !trim(this->files.ini.lines().back().text).empty()) {
            lines.insert(lines.begin(), std::string());
            offset = 1;
        }
        this->files.ini.insert(at, lines);
        return at + offset;
    }

    std::size_t MapLayer::ensureEditBlock(const std::string& name) {
        if (auto block = this->files.ini.findBlock("Object", name)) {
            return *block;
        }
        return this->insertBlock(2, {"Object " + name, "End"});
    }

    std::vector<std::string> MapLayer::blockLines(std::string_view type, const std::string& name) const {
        if (auto block = this->files.ini.findBlock(type, name)) {
            return linesOf(this->files.ini, *block);
        }
        if (!this->game.catalog || !this->game.files) {
            return {};
        }
        const auto& catalog = *this->game.catalog;
        if (type == "CommandButton") {
            if (auto found = catalog.buttons.find(name); found != catalog.buttons.end()) {
                return readBlockLines(*this->game.files, found->second.source);
            }
        } else if (type == "Weapon") {
            if (auto found = catalog.weapons.find(name); found != catalog.weapons.end()) {
                return readBlockLines(*this->game.files, found->second.source);
            }
        } else if (type == "CommandSet") {
            if (auto found = catalog.commandSets.find(name); found != catalog.commandSets.end()) {
                return readBlockLines(*this->game.files, found->second.source);
            }
        }
        return {};
    }

    std::vector<std::string>
    MapLayer::definitionChildren(const std::string& name, std::string_view key, int depth) const {
        std::vector<std::string> lines;
        if (depth > maxChain) {
            return lines;
        }
        // The map's blocks of the object, latest first.
        std::vector<std::size_t> blocks;
        this->files.ini.forEachBlock([&](std::size_t i) {
            if (this->files.ini.key(i) == "Object" && firstWord(this->files.ini.value(i)) == name) {
                blocks.push_back(i);
            }
        });
        for (auto block = blocks.rbegin(); block != blocks.rend(); ++block) {
            this->files.ini.forEachChild(*block, [&](std::size_t child) {
                if (this->files.ini.lines()[child].kind == LineKind::open &&
                    equalsNoCase(this->files.ini.key(child), key)) {
                    const auto childLines = linesOf(this->files.ini, child);
                    lines.insert(lines.end(), childLines.begin(), childLines.end());
                }
            });
            if (!lines.empty()) {
                return lines;
            }
        }
        if (auto reskin = this->files.ini.findBlock("ObjectReskin", name)) {
            return this->definitionChildren(std::string(firstWord(ini::afterFirstWord(this->files.ini.value(*reskin)))),
                                            key,
                                            depth + 1);
        }
        const auto* object = this->game.findObject ? this->game.findObject(name) : nullptr;
        if (!object || !this->game.files) {
            return lines;
        }
        if (!object->parent.empty()) {
            return this->definitionChildren(object->parent, key, depth + 1);  // a reskin has no sets of its own
        }
        const auto document =
            ini::Document::parse(joinLines(readBlockLines(*this->game.files, {object->sourceFile, object->line})));
        if (document.size() == 0) {
            return lines;
        }
        document.forEachChild(0, [&](std::size_t child) {
            if (document.lines()[child].kind == LineKind::open && equalsNoCase(document.key(child), key)) {
                const auto childLines = linesOf(document, child);
                lines.insert(lines.end(), childLines.begin(), childLines.end());
            }
        });
        return lines;
    }

    namespace {
        // The last Body module of an object block (directly in it, or in AddModule/ReplaceModule).
        std::optional<std::size_t> bodyOf(const ini::Document& document, std::size_t open) {
            std::optional<std::size_t> body;
            document.forEachChild(open, [&](std::size_t child) {
                if (document.lines()[child].kind != LineKind::open) {
                    return;
                }
                const auto key = document.key(child);
                if (equalsNoCase(key, "Body")) {
                    body = child;
                } else if (isWrapper(key)) {
                    document.forEachChild(child, [&](std::size_t inner) {
                        if (document.lines()[inner].kind == LineKind::open &&
                            equalsNoCase(document.key(inner), "Body")) {
                            body = inner;
                        }
                    });
                }
            });
            return body;
        }

        // Modules of an object block granting a special power (SpecialPowerTemplate = <power>).
        void powerModulesOf(const ini::Document& document,
                            std::size_t open,
                            const std::string& power,
                            std::vector<std::vector<std::string>>& out) {
            const auto visit = [&](std::size_t module) {
                if (document.lines()[module].kind != LineKind::open || !isModuleKey(document.key(module))) {
                    return;
                }
                const auto field = document.findChild(module, "SpecialPowerTemplate");
                if (field && firstWord(document.value(*field)) == power) {
                    out.push_back(linesOf(document, module));
                }
            };
            document.forEachChild(open, [&](std::size_t child) {
                if (document.lines()[child].kind == LineKind::open && isWrapper(document.key(child))) {
                    document.forEachChild(child, visit);
                } else {
                    visit(child);
                }
            });
        }
    }

    std::vector<std::string> MapLayer::definitionBody(const std::string& name, int depth) const {
        if (depth > maxChain) {
            return {};
        }
        std::optional<std::vector<std::string>> lines;
        this->files.ini.forEachBlock([&](std::size_t i) {
            if (this->files.ini.key(i) == "Object" && firstWord(this->files.ini.value(i)) == name) {
                if (const auto body = bodyOf(this->files.ini, i)) {
                    lines = linesOf(this->files.ini, *body);
                }
            }
        });
        if (lines) {
            return *lines;
        }
        if (auto reskin = this->files.ini.findBlock("ObjectReskin", name)) {
            return this->definitionBody(std::string(firstWord(ini::afterFirstWord(this->files.ini.value(*reskin)))),
                                        depth + 1);
        }
        const auto* object = this->game.findObject ? this->game.findObject(name) : nullptr;
        if (!object || !this->game.files) {
            return {};
        }
        if (!object->parent.empty()) {
            return this->definitionBody(object->parent, depth + 1);
        }
        const auto document =
            ini::Document::parse(joinLines(readBlockLines(*this->game.files, {object->sourceFile, object->line})));
        if (document.size() == 0) {
            return {};
        }
        if (const auto body = bodyOf(document, 0)) {
            return linesOf(document, *body);
        }
        return {};
    }

    std::vector<std::vector<std::string>>
    MapLayer::definitionPowerModules(const std::string& name, const std::string& power, int depth) const {
        std::vector<std::vector<std::string>> modules;
        if (depth > maxChain) {
            return modules;
        }
        this->files.ini.forEachBlock([&](std::size_t i) {
            if (this->files.ini.key(i) == "Object" && firstWord(this->files.ini.value(i)) == name) {
                powerModulesOf(this->files.ini, i, power, modules);
            }
        });
        std::string base;
        if (auto reskin = this->files.ini.findBlock("ObjectReskin", name)) {
            base = std::string(firstWord(ini::afterFirstWord(this->files.ini.value(*reskin))));
        } else if (const auto* object = this->game.findObject ? this->game.findObject(name) : nullptr) {
            if (!object->parent.empty()) {
                base = object->parent;
            } else if (this->game.files) {
                const auto document = ini::Document::parse(
                    joinLines(readBlockLines(*this->game.files, {object->sourceFile, object->line})));
                if (document.size() > 0) {
                    powerModulesOf(document, 0, power, modules);
                }
            }
        }
        if (!base.empty()) {
            auto inherited = this->definitionPowerModules(base, power, depth + 1);
            modules.insert(modules.begin(),
                           std::make_move_iterator(inherited.begin()),
                           std::make_move_iterator(inherited.end()));
        }
        return modules;
    }

    // ---- Edits ----

    std::string MapLayer::copy(const std::string& original, const std::string& name) {
        if (!this->anyObject(original)) {
            return "No object " + original;
        }
        if (auto error = this->checkNewName(name); !error.empty()) {
            return error;
        }
        this->insertBlock(1, {"ObjectReskin " + name + " " + original, "End"});
        return this->done();
    }

    std::string MapLayer::override(const std::string& name) {
        if (this->findObjectBlock(name)) {
            return "";  // already the map's
        }
        if (!this->isGameObject(name)) {
            return "No object " + name + " in the game";
        }
        this->insertBlock(2, {"Object " + name, "End"});
        return this->done();
    }

    std::string MapLayer::remove(const std::string& name) {
        const auto* object = this->find(name);
        if (!object || object->kind == LayerKind::override) {
            return name + " is not an object of this map (Revert changes a game object back)";
        }
        while (auto block = this->findObjectBlock(name)) {
            this->files.ini.eraseBlock(*block);
        }
        this->files.strings.remove(std::string(mapLabelPrefix) + name);
        this->refresh();
        this->collectGarbage();
        return this->done();
    }

    std::string MapLayer::revert(const std::string& name) {
        const auto* object = this->find(name);
        if (!object || object->kind != LayerKind::override) {
            return name + " is not a game object changed by this map";
        }
        const auto set = object->info.commandSet;
        while (auto block = this->files.ini.findBlock("Object", name)) {
            this->files.ini.eraseBlock(*block);
        }
        // Its command set as the game has it (the map's changes of it go: they were made for it).
        if (const auto* gameObject = this->game.findObject(name)) {
            if (!gameObject->commandSet.empty() && !this->newSets.count(gameObject->commandSet)) {
                while (auto block = this->files.ini.findBlock("CommandSet", gameObject->commandSet)) {
                    this->files.ini.eraseBlock(*block);
                }
            }
        }
        this->files.strings.remove(std::string(mapLabelPrefix) + name);
        this->refresh();
        this->collectGarbage();
        return this->done();
    }

    void MapLayer::collectGarbage() {
        // What the editor made for objects that are gone: their build buttons, weapon copies, command
        // sets and the buttons only those sets used. Everything is looked up again after each removal.
        for (bool removed = true; removed;) {
            removed = false;
            std::string all;  // every field value of map.ini, to find references by name
            for (const auto& line: this->files.ini.lines()) {
                if (line.kind == LineKind::field || line.kind == LineKind::open) {
                    all.append(" ").append(trim(ini::stripComment(line.text))).append(" ");
                }
            }
            const auto referenced = [&](const std::string& name, std::size_t ownBlock) {
                // Outside its own block's opening line.
                const auto own = trim(ini::stripComment(this->files.ini.lines()[ownBlock].text));
                std::size_t count = 0;
                for (std::size_t at = all.find(name); at != std::string::npos; at = all.find(name, at + 1)) {
                    const bool wordStart = at == 0 || all[at - 1] == ' ' || all[at - 1] == '=';
                    const auto after = at + name.size();
                    const bool wordEnd = after >= all.size() || all[after] == ' ';
                    if (wordStart && wordEnd) {
                        ++count;
                    }
                }
                // The block's own opening line names it once.
                return count > (own.find(name) != std::string_view::npos ? 1u : 0u);
            };
            for (const auto& name: this->newButtons) {
                const auto block = this->files.ini.findBlock("CommandButton", name);
                if (!block) {
                    continue;
                }
                const auto* button = this->button(name);
                const bool builds = button && isBuildCommand(button->command) && !button->object.empty();
                if (builds && !this->anyObject(button->object)) {
                    // Its slots go too.
                    for (std::size_t i = this->files.ini.size(); i-- > 0;) {
                        const auto& line = this->files.ini.lines()[i];
                        if (line.kind == LineKind::field && line.depth == 1 &&
                            firstWord(this->files.ini.value(i)) == name) {
                            this->files.ini.erase(i, i + 1);
                        }
                    }
                    this->files.ini.eraseBlock(*this->files.ini.findBlock("CommandButton", name));
                    removed = true;
                    break;
                }
                if (!builds && !referenced(name, *block)) {
                    this->files.ini.eraseBlock(*block);
                    removed = true;
                    break;
                }
            }
            if (!removed) {
                for (const auto& name: this->newWeapons) {
                    if (const auto block = this->files.ini.findBlock("Weapon", name);
                        block && !referenced(name, *block)) {
                        this->files.ini.eraseBlock(*block);
                        removed = true;
                        break;
                    }
                }
            }
            if (!removed) {
                for (const auto& name: this->newSets) {
                    if (const auto block = this->files.ini.findBlock("CommandSet", name);
                        block && !referenced(name, *block)) {
                        this->files.ini.eraseBlock(*block);
                        removed = true;
                        break;
                    }
                }
            }
            if (!removed) {
                // A changed game command set with no slot left.
                this->files.ini.forEachBlock([&](std::size_t i) {
                    if (removed || this->files.ini.key(i) != "CommandSet") {
                        return;
                    }
                    bool any = false;
                    this->files.ini.forEachChild(i, [&](std::size_t) {
                        any = true;
                    });
                    if (!any) {
                        this->files.ini.eraseBlock(i);
                        removed = true;
                    }
                });
            }
            if (removed) {
                this->refresh();
            }
        }
    }

    std::string MapLayer::setDisplayName(const std::string& name, const std::string& text) {
        if (!this->anyObject(name)) {
            return "No object " + name;
        }
        const auto label = std::string(mapLabelPrefix) + name;
        if (text.empty()) {
            if (auto block = this->files.ini.findBlock("Object", name)) {
                this->files.ini.removeField(*block, "DisplayName");
            }
            this->files.strings.remove(label);
            return this->done();
        }
        const auto block = this->ensureEditBlock(name);
        this->files.ini.setField(block, "DisplayName", label);
        this->files.strings.set(label, text);
        // Its build buttons say the same.
        for (const auto& [buttonName, button]: this->mapButtons) {
            if (this->newButtons.count(buttonName) && isBuildCommand(button.command) && button.object == name) {
                if (auto buttonBlock = this->files.ini.findBlock("CommandButton", buttonName)) {
                    this->files.ini.setField(*buttonBlock, "TextLabel", label);
                }
            }
        }
        return this->done();
    }

    std::string MapLayer::setString(const std::string& label, const std::string& text) {
        // A label is one line of map.str (parseMapStringFile reads the line, trimmed, as the label)
        // that the game matches against the map's byte strings: plain ASCII without spaces at its ends.
        if (label.empty()) {
            return "A string needs a label, such as MAP:MyMapName";
        }
        const bool plain = std::all_of(label.begin(), label.end(), [](char character) {
            return character > 0x20 && character < 0x7F && character != '"';
        });
        if (!plain) {
            return "A label is plain ASCII letters without spaces or quotes, such as MAP:MyMapName";
        }
        if (ini::equalsNoCase(label, "END")) {
            return "END ends an entry in map.str; it cannot be a label";
        }
        if (const auto* existing = this->files.strings.find(label); existing && *existing == text) {
            return "map.str has " + label + " with this text already";
        }
        this->files.strings.set(label, text);
        return this->done();
    }

    std::string MapLayer::removeString(const std::string& label) {
        if (!this->files.strings.remove(label)) {
            return "map.str has no " + label;
        }
        return this->done();
    }

    std::string MapLayer::setScale(const std::string& name, float scale) {
        if (!this->anyObject(name)) {
            return "No object " + name;
        }
        if (!(scale > 0)) {
            return "Scale is a number above 0";
        }
        this->files.ini.setField(this->ensureEditBlock(name), "Scale", formatNumber(scale));
        return this->done();
    }

    std::string MapLayer::setTint(const std::string& name, const std::array<float, 3>& tint) {
        if (!this->anyObject(name)) {
            return "No object " + name;
        }
        if (std::any_of(tint.begin(), tint.end(), [](float value) {
                return !(value >= 0);
            })) {
            return "A color multiplier is 0 or more";
        }
        const auto block = this->ensureEditBlock(name);
        const auto* base = this->find(name);
        const bool none = tint == std::array<float, 3>{1, 1, 1};
        if (none && !(base && base->kind == LayerKind::own) && !this->files.ini.findBlock("ObjectReskin", name)) {
            this->files.ini.removeField(block, "ColorTint");  // the game's object has none
        } else {
            this->files.ini.setField(block, "ColorTint", formatTint(tint));
        }
        return this->done();
    }

    std::string
    MapLayer::setCameo(const std::string& name, float yaw, float pitch, float zoom, const std::string& background) {
        const auto* info = this->anyObject(name);
        if (!info) {
            return "No object " + name;
        }
        if (info->model.empty()) {
            return name + " has no model to draw";
        }
        // A Draw module's Offset is in the object's space, which its Scale scales; the picture's is the model's.
        const float scale = info->scale.value_or(1.0f) > 0 ? info->scale.value_or(1.0f) : 1.0f;
        const auto modelLine = [&](const std::string& model, const std::array<float, 3>& offset, float modelScale) {
            std::string line = "  Model = " + model;
            if (offset != std::array<float, 3>{}) {
                line += " X:" + formatNumber(offset.at(0) / scale) + " Y:" + formatNumber(offset.at(1) / scale) +
                        " Z:" + formatNumber(offset.at(2) / scale);
            }
            if (modelScale != 1.0f) {
                line += " Scale:" + formatNumber(modelScale);
            }
            return line;
        };
        std::vector<std::string> models{modelLine(info->model, info->modelOffset, 1.0f)};
        for (const auto& piece: info->pieces) {
            models.push_back(modelLine(piece.model, piece.offset, piece.modelScale));
        }
        for (const auto& [kind, size]: {std::pair{std::string("Button"), std::string("X:60 Y:48")},
                                        std::pair{std::string("Portrait"), std::string("X:120 Y:96")}}) {
            const std::string imageName = name + kind;
            if (const auto existing = this->files.ini.findBlock("ModelCameo", imageName)) {
                this->files.ini.eraseBlock(*existing);
            }
            std::vector<std::string> lines{"ModelCameo " + imageName};
            lines.insert(lines.end(), models.begin(), models.end());
            if (!info->hiddenSubObjects.empty()) {
                lines.push_back("  HideSubObject = " + info->hiddenSubObjects);
            }
            lines.push_back("  Size = " + size);
            lines.push_back("  Yaw = " + formatNumber(yaw));
            lines.push_back("  Pitch = " + formatNumber(pitch));
            lines.push_back("  Zoom = " + formatNumber(zoom));
            lines.push_back("  Background = " + background);
            lines.push_back("End");
            this->insertBlock(0, std::move(lines));  // before the objects and buttons that name the image
        }
        const auto block = this->ensureEditBlock(name);
        this->files.ini.setField(block, "ButtonImage", name + "Button");
        this->files.ini.setField(*this->files.ini.findBlock("Object", name), "SelectPortrait", name + "Portrait");
        std::vector<std::string> buttons;
        for (const auto& [buttonName, button]: this->mapButtons) {
            if (isBuildCommand(button.command) && button.object == name) {
                buttons.push_back(buttonName);
            }
        }
        for (const auto& buttonName: buttons) {
            if (const auto buttonBlock = this->files.ini.findBlock("CommandButton", buttonName)) {
                this->files.ini.setField(*buttonBlock, "ButtonImage", name + "Button");
            }
        }
        return this->done();
    }

    std::string MapLayer::setBuildCost(const std::string& name, int cost) {
        if (!this->anyObject(name)) {
            return "No object " + name;
        }
        if (cost < 0 || cost > 65535) {
            return "BuildCost is a whole number from 0 to 65535";
        }
        this->files.ini.setField(this->ensureEditBlock(name), "BuildCost", std::to_string(cost));
        return this->done();
    }

    std::string MapLayer::setBuildTime(const std::string& name, float seconds) {
        if (!this->anyObject(name)) {
            return "No object " + name;
        }
        if (!(seconds >= 0)) {
            return "BuildTime is 0 seconds or more";
        }
        this->files.ini.setField(this->ensureEditBlock(name), "BuildTime", formatNumber(seconds));
        return this->done();
    }

    std::string MapLayer::setMaxHealth(const std::string& name, float health) {
        if (!this->anyObject(name)) {
            return "No object " + name;
        }
        if (!(health > 0)) {
            return "Health is a number above 0";
        }
        auto block = this->ensureEditBlock(name);
        auto body = bodyOf(this->files.ini, block);
        if (!body) {
            auto lines = this->definitionBody(name);
            if (lines.empty()) {
                return name + " has no Body module to change";
            }
            // ReplaceModule <its tag> with a copy under a new tag (the game wants a new one).
            const auto header = trim(ini::stripComment(lines.front()));
            std::string_view key, rest;
            ini::splitLine(header, key, rest);
            const auto type = std::string(firstWord(rest));  // copies: the lines move below
            const auto tag = std::string(firstWord(ini::afterFirstWord(rest)));
            if (tag.empty()) {
                return name + "'s Body module has no tag";
            }
            const auto indent = this->files.ini.childIndent(block);
            auto moved = reindent(std::move(lines), indent + "  ");
            moved.front() = indent + "  Body = " + std::string(type) + " " + std::string(tag) + "_Map";
            moved.insert(moved.begin(), indent + "ReplaceModule " + std::string(tag));
            moved.push_back(indent + "End");
            this->files.ini.insert(this->files.ini.blockEnd(block), moved);
            block = *this->files.ini.findBlock("Object", name);
            body = bodyOf(this->files.ini, block);
            if (!body) {
                return name + ": the Body module could not be copied";
            }
        }
        const auto old = this->files.ini.findChild(*body, "MaxHealth");
        const auto initial = this->files.ini.findChild(*body, "InitialHealth");
        const bool sameInitial =
            !initial || (old && firstWord(this->files.ini.value(*old)) == firstWord(this->files.ini.value(*initial)));
        const auto value = formatNumber(health);
        this->files.ini.setField(*body, "MaxHealth", value);
        if (sameInitial) {
            block = *this->files.ini.findBlock("Object", name);
            this->files.ini.setField(*bodyOf(this->files.ini, block), "InitialHealth", value);
        }
        return this->done();
    }

    std::size_t MapLayer::ensureSets(const std::string& name, std::string_view key) {
        auto block = this->ensureEditBlock(name);
        if (!this->files.ini.findChild(block, key)) {
            auto lines = this->definitionChildren(name, key);
            if (!lines.empty()) {
                // Set by set, each moved to the block's indentation.
                const auto indent = this->files.ini.childIndent(block);
                const auto document = ini::Document::parse(joinLines(lines));
                std::vector<std::string> moved;
                document.forEachBlock([&](std::size_t set) {
                    auto setLines = reindent(linesOf(document, set), indent);
                    moved.insert(moved.end(), setLines.begin(), setLines.end());
                });
                this->files.ini.insert(this->files.ini.blockEnd(block), moved);
                block = *this->files.ini.findBlock("Object", name);
            }
        }
        std::optional<std::size_t> found;
        this->files.ini.forEachChild(block, [&](std::size_t child) {
            if (this->files.ini.lines()[child].kind != LineKind::open ||
                !equalsNoCase(this->files.ini.key(child), key)) {
                return;
            }
            const auto conditions = this->files.ini.findChild(child, "Conditions");
            if (!conditions || equalsNoCase(firstWord(this->files.ini.value(*conditions)), "None")) {
                found = child;
            }
        });
        if (found) {
            return *found;
        }
        const auto indent = this->files.ini.childIndent(block);
        const auto at = this->files.ini.blockEnd(block);
        this->files.ini.insert(at, {indent + std::string(key), indent + "  Conditions = None", indent + "End"});
        return at;
    }

    void MapLayer::setSlotField(std::size_t set, std::string_view key, std::string_view slot, const std::string& rest) {
        std::optional<std::size_t> line;
        this->files.ini.forEachChild(set, [&](std::size_t child) {
            if (equalsNoCase(this->files.ini.key(child), key) &&
                equalsNoCase(firstWord(this->files.ini.value(child)), slot)) {
                line = child;
            }
        });
        const auto value = std::string(slot) + " " + rest;
        if (line) {
            this->files.ini.setText(*line, ini::fieldText(indentOf(this->files.ini.lines()[*line].text), key, value));
        } else {
            this->files.ini.insert(this->files.ini.blockEnd(set),
                                   {ini::fieldText(this->files.ini.childIndent(set), key, value)});
        }
    }

    std::string MapLayer::setArmor(const std::string& name, const std::string& armor) {
        if (!this->anyObject(name)) {
            return "No object " + name;
        }
        const auto* catalog = this->game.catalog;
        const bool known =
            (catalog && std::find(catalog->armors.begin(), catalog->armors.end(), armor) != catalog->armors.end()) ||
            this->files.ini.findBlock("Armor", armor);
        if (!known) {
            return "No Armor " + armor + " in Armor.ini";
        }
        const auto set = this->ensureSets(name, "ArmorSet");
        this->files.ini.setField(set, "Armor", armor);
        return this->done();
    }

    std::string MapLayer::setWeaponDamage(const std::string& name, int slot, float damage) {
        const auto* info = this->anyObject(name);
        if (!info) {
            return "No object " + name;
        }
        if (slot < 0 || slot > 2) {
            return "The weapon slot is PRIMARY, SECONDARY or TERTIARY";
        }
        if (!(damage >= 0)) {
            return "Damage is 0 or more";
        }
        const auto slotName = std::string(weaponSlotNames[std::size_t(slot)]);
        const auto weapon = info->weapons ? (*info->weapons)[std::size_t(slot)] : std::string();
        if (weapon.empty()) {
            return name + " has no " + slotName + " weapon";
        }
        // Its own copy of the weapon (named after it), so other objects keep theirs.
        const auto suffix = "_" + name;
        const bool own = this->newWeapons.count(weapon) &&
                         (weapon.size() > suffix.size() &&
                          weapon.compare(weapon.size() - suffix.size(), suffix.size(), suffix) == 0);
        std::string target = weapon;
        if (!own) {
            target = weapon + suffix;
            if (!this->files.ini.findBlock("Weapon", target)) {
                auto lines = this->blockLines("Weapon", weapon);
                if (lines.empty()) {
                    return "The weapon " + weapon + " is not in the game data";
                }
                lines.front() = "Weapon " + target;
                this->insertBlock(0, std::move(lines));
            }
            const auto set = this->ensureSets(name, "WeaponSet");
            this->setSlotField(set, "Weapon", slotName, target);
        }
        this->files.ini.setField(*this->files.ini.findBlock("Weapon", target), "PrimaryDamage", formatNumber(damage));
        return this->done();
    }

    int MapLayer::firstFreeSlot(const std::array<std::string, commandSetSlots>& slots, int last) const {
        for (int slot = 1; slot <= last; ++slot) {
            if (slots[std::size_t(slot - 1)].empty()) {
                return slot;
            }
        }
        return 0;
    }

    std::string MapLayer::setSlots(const std::string& name, const std::array<std::string, commandSetSlots>& slots) {
        const auto* info = this->anyObject(name);
        if (!info) {
            return "No object " + name;
        }
        for (const auto& buttonName: slots) {
            if (!buttonName.empty() && !this->button(buttonName)) {
                return "No CommandButton " + buttonName;
            }
        }
        const auto setName = info->commandSet;
        const auto* layerObject = this->find(name);
        const bool mapObject = layerObject && layerObject->kind != LayerKind::override;
        const CommandSetInfo* gameSet = nullptr;
        if (this->game.catalog && !setName.empty()) {
            if (auto found = this->game.catalog->commandSets.find(setName);
                found != this->game.catalog->commandSets.end()) {
                gameSet = &found->second;
            }
        }
        if (!setName.empty() && this->newSets.count(setName)) {
            // The map's own set: written as it is.
            auto block = *this->files.ini.findBlock("CommandSet", setName);
            const auto current = this->mapSets.find(setName)->second.slots;
            for (int slot = 1; slot <= int(commandSetSlots); ++slot) {
                const auto& wanted = slots[std::size_t(slot - 1)];
                if (wanted == current[std::size_t(slot - 1)]) {
                    continue;
                }
                if (wanted.empty()) {
                    this->files.ini.removeField(block, slotKey(slot));
                } else {
                    this->files.ini.setField(block, slotKey(slot), wanted);
                }
                block = *this->files.ini.findBlock("CommandSet", setName);
            }
            return this->done();
        }
        bool clearsGameSlot = false;
        if (gameSet) {
            for (std::size_t slot = 0; slot < commandSetSlots; ++slot) {
                clearsGameSlot = clearsGameSlot || (slots[slot].empty() && !gameSet->slots[slot].empty());
            }
        }
        if (mapObject || !gameSet || clearsGameSlot) {
            // A set of its own: a map object shares no set with the game's objects, and a changed game
            // set cannot empty a slot the game fills.
            std::string newName = name + "CommandSet";
            while (this->commandSet(newName) && !this->newSets.count(newName)) {
                newName += "_Map";
            }
            if (auto existing = this->files.ini.findBlock("CommandSet", newName)) {
                this->files.ini.eraseBlock(*existing);
            }
            std::vector<std::string> lines{"CommandSet " + newName};
            for (int slot = 1; slot <= int(commandSetSlots); ++slot) {
                if (!slots[std::size_t(slot - 1)].empty()) {
                    lines.push_back("  " + slotKey(slot) + " = " + slots[std::size_t(slot - 1)]);
                }
            }
            lines.emplace_back("End");
            this->insertBlock(4, std::move(lines));
            this->files.ini.setField(this->ensureEditBlock(name), "CommandSet", newName);
            return this->done();
        }
        // The game's set, changed for this map: only the slots that differ from the game's.
        auto block = this->files.ini.findBlock("CommandSet", setName);
        if (!block) {
            block = this->insertBlock(4, {"CommandSet " + setName, "End"});
        }
        for (int slot = 1; slot <= int(commandSetSlots); ++slot) {
            const auto& wanted = slots[std::size_t(slot - 1)];
            if (wanted == gameSet->slots[std::size_t(slot - 1)]) {
                this->files.ini.removeField(*block, slotKey(slot));
            } else {
                this->files.ini.setField(*block, slotKey(slot), wanted);
            }
            block = this->files.ini.findBlock("CommandSet", setName);
        }
        bool any = false;
        this->files.ini.forEachChild(*block, [&](std::size_t) {
            any = true;
        });
        if (!any) {
            this->files.ini.eraseBlock(*block);
        }
        // An "Edit for This Map" block left empty: the changed set is the object's change.
        if (auto object = this->files.ini.findBlock("Object", name)) {
            bool fields = false;
            this->files.ini.forEachChild(*object, [&](std::size_t) {
                fields = true;
            });
            if (!fields && any) {
                this->files.ini.eraseBlock(*object);
            }
        }
        return this->done();
    }

    std::string MapLayer::setButton(const std::string& name, int slot, const std::string& buttonName) {
        if (slot < 1 || slot > int(commandSetSlots)) {
            return "A command set slot is 1 to 18";
        }
        const auto* info = this->anyObject(name);
        if (!info) {
            return "No object " + name;
        }
        std::array<std::string, commandSetSlots> slots{};
        if (const auto* set = this->commandSet(info->commandSet)) {
            slots = set->slots;
        }
        slots[std::size_t(slot - 1)] = buttonName;
        return this->setSlots(name, slots);
    }

    std::string MapLayer::swapButtons(const std::string& name, int first, int second) {
        if (first < 1 || first > int(commandSetSlots) || second < 1 || second > int(commandSetSlots)) {
            return "A command set slot is 1 to 18";
        }
        const auto* info = this->anyObject(name);
        if (!info) {
            return "No object " + name;
        }
        std::array<std::string, commandSetSlots> slots{};
        if (const auto* set = this->commandSet(info->commandSet)) {
            slots = set->slots;
        }
        std::swap(slots[std::size_t(first - 1)], slots[std::size_t(second - 1)]);
        return this->setSlots(name, slots);
    }

    std::string
    MapLayer::copyAbility(const std::string& name, const std::string& source, const std::string& buttonName, int slot) {
        const auto* info = this->anyObject(name);
        const auto* from = this->anyObject(source);
        if (!info) {
            return "No object " + name;
        }
        if (!from) {
            return "No object " + source;
        }
        const auto* sourceButton = this->button(buttonName);
        if (!sourceButton) {
            return "No CommandButton " + buttonName;
        }
        const ButtonInfo button = *sourceButton;
        std::array<std::string, commandSetSlots> slots{};
        if (const auto* set = this->commandSet(info->commandSet)) {
            slots = set->slots;
        }
        if (slot == 0) {
            slot = this->firstFreeSlot(slots, int(shownCommandSlots));
            if (slot == 0) {
                return name + "'s command set is full (14 buttons)";
            }
        }
        std::string placed = button.name;
        if (equalsNoCase(button.command, "FIRE_WEAPON")) {
            const auto fromSlot = weaponSlotIndex(button.weaponSlot.empty() ? "PRIMARY" : button.weaponSlot);
            const auto weapon =
                from->weapons && fromSlot >= 0 ? (*from->weapons)[std::size_t(fromSlot)] : std::string();
            if (weapon.empty()) {
                return source + " has no " + button.weaponSlot + " weapon for " + button.name;
            }
            const auto targetWeapons = info->weapons.value_or(std::array<std::string, 3>{});
            int toSlot = -1;
            for (int i = 0; i < 3 && toSlot < 0; ++i) {
                if (targetWeapons[std::size_t(i)] == weapon) {
                    toSlot = i;
                }
            }
            for (int i = 0; i < 3 && toSlot < 0; ++i) {
                if (targetWeapons[std::size_t(i)].empty()) {
                    toSlot = i;
                }
            }
            if (toSlot < 0) {
                return name + " has no free weapon slot (PRIMARY, SECONDARY and TERTIARY are taken)";
            }
            const auto toSlotName = std::string(weaponSlotNames[std::size_t(toSlot)]);
            const auto fromSlotName = std::string(weaponSlotNames[std::size_t(fromSlot)]);
            if (targetWeapons[std::size_t(toSlot)] != weapon) {
                const auto set = this->ensureSets(name, "WeaponSet");
                this->setSlotField(set, "Weapon", toSlotName, weapon);
                // How the source picks that weapon (AutoChooseSources), for the new slot.
                const auto sourceSets = ini::Document::parse(joinLines(this->definitionChildren(source, "WeaponSet")));
                std::optional<std::string> choose;
                sourceSets.forEachBlock([&](std::size_t sourceSet) {
                    const auto conditions = sourceSets.findChild(sourceSet, "Conditions");
                    if (conditions && !equalsNoCase(firstWord(sourceSets.value(*conditions)), "None")) {
                        return;
                    }
                    sourceSets.forEachChild(sourceSet, [&](std::size_t line) {
                        if (equalsNoCase(sourceSets.key(line), "AutoChooseSources") &&
                            equalsNoCase(firstWord(sourceSets.value(line)), fromSlotName)) {
                            choose = std::string(ini::afterFirstWord(sourceSets.value(line)));
                        }
                    });
                });
                if (choose) {
                    const auto weaponSet = this->ensureSets(name, "WeaponSet");
                    this->setSlotField(weaponSet, "AutoChooseSources", toSlotName, *choose);
                }
            }
            if (toSlot != fromSlot) {
                // The button fires the slot it names: a copy that names the new one.
                placed = button.name + "_" + toSlotName;
                if (!this->button(placed)) {
                    auto lines = this->blockLines("CommandButton", button.name);
                    if (lines.empty()) {
                        return "The button " + button.name + " is not in the game data";
                    }
                    lines.front() = "CommandButton " + placed;
                    const auto at = this->insertBlock(3, std::move(lines));
                    this->files.ini.setField(at, "WeaponSlot", toSlotName);
                }
            }
        } else if (!button.specialPower.empty()) {
            // The modules that give the object the power (SpecialAbility, its update...), unless it has them.
            if (this->definitionPowerModules(name, button.specialPower).empty()) {
                auto modules = this->definitionPowerModules(source, button.specialPower);
                if (modules.empty()) {
                    return source + " has no module with the special power " + button.specialPower;
                }
                auto block = this->ensureEditBlock(name);
                const auto indent = this->files.ini.childIndent(block);
                std::vector<std::string> lines{indent + "AddModule"};
                for (auto& module: modules) {
                    auto moved = reindent(std::move(module), indent + "  ");
                    // A tag of its own: the object may use the source's tag for something else.
                    std::string_view key, rest;
                    ini::splitLine(trim(ini::stripComment(moved.front())), key, rest);
                    moved.front() = indent + "  " + std::string(key) + " = " + std::string(firstWord(rest)) + " " +
                                    std::string(firstWord(ini::afterFirstWord(rest))) + "_" + source;
                    lines.insert(lines.end(), moved.begin(), moved.end());
                }
                lines.push_back(indent + "End");
                this->files.ini.insert(this->files.ini.blockEnd(block), lines);
            }
        }
        this->refresh();
        const auto* updated = this->anyObject(name);
        if (const auto* set = this->commandSet(updated->commandSet)) {
            slots = set->slots;
        }
        slots[std::size_t(slot - 1)] = placed;
        return this->setSlots(name, slots);
    }

    std::string MapLayer::addBuildButton(const std::string& building, const std::string& unit, int slot) {
        const auto* buildingInfo = this->anyObject(building);
        const auto* unitInfo = this->anyObject(unit);
        if (!buildingInfo) {
            return "No object " + building;
        }
        if (!unitInfo) {
            return "No object " + unit;
        }
        const auto builds = [&](const ButtonInfo& button, std::string_view object) {
            return isBuildCommand(button.command) && button.object == object;
        };
        std::string buttonName;
        for (const auto& [name, button]: this->mapButtons) {
            if (buttonName.empty() && builds(button, unit)) {
                buttonName = name;
            }
        }
        if (buttonName.empty() && this->game.catalog) {
            for (const auto& [name, button]: this->game.catalog->buttons) {
                if (buttonName.empty() && builds(button, unit) && !this->mapButtons.count(name)) {
                    buttonName = name;
                }
            }
        }
        if (buttonName.empty()) {
            // Made from the original's build button (a copy's), else a plain one.
            std::string original;
            for (auto* object = unitInfo; object && !object->parent.empty() && original.empty();) {
                const auto parent = object->parent;
                if (const auto* parentButton = [&]() -> const ButtonInfo* {
                        for (const auto& [name, button]: this->mapButtons) {
                            if (builds(button, parent)) {
                                return &button;
                            }
                        }
                        if (this->game.catalog) {
                            for (const auto& [name, button]: this->game.catalog->buttons) {
                                if (builds(button, parent)) {
                                    return &button;
                                }
                            }
                        }
                        return nullptr;
                    }()) {
                    original = parentButton->name;
                }
                object = this->anyObject(parent);
                if (object == unitInfo) {
                    break;
                }
            }
            buttonName = "Command_Construct" + unit;
            std::vector<std::string> lines;
            if (!original.empty()) {
                lines = this->blockLines("CommandButton", original);
            }
            const bool structure = unitInfo->kindOf.find("STRUCTURE") != std::string::npos;
            if (lines.empty()) {
                lines = {"CommandButton " + buttonName,
                         std::string("  Command = ") + (structure ? "DOZER_CONSTRUCT" : "UNIT_BUILD"),
                         "  Object = " + unit,
                         "  ButtonBorderType = BUILD",
                         "End"};
            }
            lines.front() = "CommandButton " + buttonName;
            const auto at = this->insertBlock(3, std::move(lines));
            this->files.ini.setField(at, "Object", unit);
            const auto label = unitInfo->displayName;
            if (!label.empty()) {
                this->files.ini.setField(*this->files.ini.findBlock("CommandButton", buttonName), "TextLabel", label);
            }
            if (!unitInfo->buttonImage.empty() &&
                !this->files.ini.findChild(*this->files.ini.findBlock("CommandButton", buttonName), "ButtonImage")) {
                this->files.ini.setField(*this->files.ini.findBlock("CommandButton", buttonName),
                                         "ButtonImage",
                                         unitInfo->buttonImage);
            }
            this->refresh();
        }
        std::array<std::string, commandSetSlots> slots{};
        if (const auto* set = this->commandSet(this->anyObject(building)->commandSet)) {
            slots = set->slots;
        }
        if (std::find(slots.begin(), slots.end(), buttonName) != slots.end()) {
            return this->done();  // it is there already
        }
        if (slot == 0) {
            // Buildings keep 13 and 14 for the rally point and Sell.
            slot = this->firstFreeSlot(slots, 12);
            if (slot == 0) {
                slot = this->firstFreeSlot(slots, int(shownCommandSlots));
            }
            if (slot == 0) {
                return building + "'s command set is full (14 buttons)";
            }
        }
        slots[std::size_t(slot - 1)] = buttonName;
        return this->setSlots(building, slots);
    }

    std::string MapLayer::checkFreeSlot(const std::string& name,
                                        std::array<std::string, commandSetSlots>& slots) const {
        const auto* info = this->anyObject(name);
        if (!info) {
            return "No object " + name;
        }
        slots = {};
        if (const auto* set = this->commandSet(info->commandSet)) {
            slots = set->slots;
        }
        if (this->firstFreeSlot(slots, int(shownCommandSlots)) == 0) {
            return name + " has no free button: all " + std::to_string(shownCommandSlots) +
                   " slots of its command set are taken (empty one first)";
        }
        return "";
    }

    std::string MapLayer::train(const std::string& building, const std::string& unit) {
        std::array<std::string, commandSetSlots> slots{};
        if (auto error = this->checkFreeSlot(building, slots); !error.empty()) {
            return error;
        }
        if (!this->anyObject(unit)) {
            return "No object " + unit;
        }
        for (std::size_t slot = 0; slot < commandSetSlots; ++slot) {
            const auto* button = slots[slot].empty() ? nullptr : this->button(slots[slot]);
            if (button && isBuildCommand(button->command) && button->object == unit) {
                return building + " builds " + unit + " already (slot " + std::to_string(slot + 1) + ")";
            }
        }
        return this->addBuildButton(building, unit, 0);
    }

    std::string MapLayer::addButton(const std::string& name, const std::string& buttonName) {
        std::array<std::string, commandSetSlots> slots{};
        if (auto error = this->checkFreeSlot(name, slots); !error.empty()) {
            return error;
        }
        if (!this->button(buttonName)) {
            return "No CommandButton " + buttonName;
        }
        if (const auto at = std::find(slots.begin(), slots.end(), buttonName); at != slots.end()) {
            return name + " has " + buttonName + " already (slot " + std::to_string(at - slots.begin() + 1) + ")";
        }
        auto slot = this->firstFreeSlot(slots, 12);
        if (slot == 0) {
            slot = this->firstFreeSlot(slots, int(shownCommandSlots));
        }
        slots[std::size_t(slot - 1)] = buttonName;
        return this->setSlots(name, slots);
    }
}
