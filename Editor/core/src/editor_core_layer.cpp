// The open map's own objects: its map.ini and map.str (map_layer.h), in the store.
#include "editor_core.h"

#include "overloaded.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <iterator>
#include <system_error>

namespace end_editor {

    namespace {
        bool readFile(const std::filesystem::path& path, std::string& out) {
            std::ifstream file(path, std::ios::binary);
            if (!file) {
                return false;
            }
            out.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
            return true;
        }

        std::string lower(std::string text) {
            std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) {
                return char(std::tolower(c));
            });
            return text;
        }

        // The file of that name in a folder, compared without case ("Map.ini" in some maps).
        std::optional<std::filesystem::path> findInFolder(const std::filesystem::path& folder,
                                                          const std::string& name) {
            std::error_code error;
            for (const auto& entry: std::filesystem::directory_iterator(folder, error)) {
                if (entry.is_regular_file(error) && lower(entry.path().filename().string()) == name) {
                    return entry.path();
                }
            }
            return std::nullopt;
        }

        bool writeFile(const std::filesystem::path& path, const std::string& bytes) {
            auto temporary = path;
            temporary += ".saving";
            {
                std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
                file.write(bytes.data(), std::streamsize(bytes.size()));
                if (!file) {
                    std::error_code error;
                    std::filesystem::remove(temporary, error);
                    return false;
                }
            }
            std::error_code error;
            std::filesystem::rename(temporary, path, error);
            return !error;
        }
    }

    const ObjectInfo* EditorCore::findGameObject(std::string_view templateName) const {
        const auto found = this->objectsByName.find(templateName);
        return found == this->objectsByName.end() ? nullptr : &this->objectInfos[found->second];
    }

    ObjectRow
    EditorCore::objectRow(const ObjectInfo& info, std::string_view layer, std::string_view displayText) const {
        ObjectRow row;
        row.name = info.name;
        row.definition = info.definition;
        row.parent = info.parent;
        row.side = info.side;
        row.kindOf = info.kindOf;
        row.buildable = info.buildable;
        row.editorSorting = info.editorSorting;
        row.displayName = info.displayName;
        row.model = info.model;
        row.muzzleFlashes = info.muzzleFlashes;
        row.hiddenSubObjects = info.hiddenSubObjects;
        row.sourceFile = info.sourceFile;
        row.line = info.line;
        row.layer = std::string(layer);
        row.displayText = std::string(displayText);
        row.commandSet = info.commandSet;
        row.buildCost = info.buildCost.value_or(0);
        row.buildTime = info.buildTime.value_or(1);
        row.scale = info.scale.value_or(1);
        const auto tint = info.tint.value_or(std::array<float, 3>{1, 1, 1});
        row.tintR = tint[0];
        row.tintG = tint[1];
        row.tintB = tint[2];
        row.maxHealth = info.maxHealth.value_or(0);
        row.armor = info.armor.value_or(std::string());
        this->mapChanges(info, layer, row);
        if (info.weapons) {
            const std::array<std::string*, 3> names{&row.weaponPrimary, &row.weaponSecondary, &row.weaponTertiary};
            const std::array<double*, 3> damages{&row.damagePrimary, &row.damageSecondary, &row.damageTertiary};
            for (std::size_t slot = 0; slot < 3; ++slot) {
                const auto& weapon = (*info.weapons)[slot];
                *names[slot] = weapon;
                const auto* found = weapon.empty() ? nullptr : this->layer.weapon(weapon);
                if (!found && !weapon.empty()) {  // the game opening: the layer has no game data yet
                    const auto game = this->catalog.weapons.find(weapon);
                    found = game == this->catalog.weapons.end() ? nullptr : &game->second;
                }
                if (found) {
                    *damages[slot] = found->primaryDamage.value_or(-1);
                }
            }
        }
        return row;
    }

    const CommandSetInfo* EditorCore::effectiveSet(std::string_view name) const {
        if (name.empty()) {
            return nullptr;
        }
        if (const auto* set = this->layer.commandSet(name)) {
            return set;
        }
        const auto found = this->catalog.commandSets.find(name);
        return found == this->catalog.commandSets.end() ? nullptr : &found->second;
    }

    const ObjectInfo* EditorCore::baseOf(const ObjectInfo& info, std::string_view layer) const {
        if (layer == "override") {
            return this->findGameObject(info.name);
        }
        if (layer == "copy") {
            return this->findObject(info.parent);
        }
        return nullptr;
    }

    const std::array<std::string, commandSetSlots>* EditorCore::baseSlots(const ObjectInfo& info,
                                                                          std::string_view layer) const {
        const auto* base = this->baseOf(info, layer);
        if (!base) {
            return nullptr;
        }
        // A game object's set as the game has it (an override changes it in place); a copy's
        // original's as it is on this map.
        if (layer == "override") {
            const auto found = this->catalog.commandSets.find(base->commandSet);
            return found == this->catalog.commandSets.end() ? nullptr : &found->second.slots;
        }
        const auto* set = this->effectiveSet(base->commandSet);
        return set ? &set->slots : nullptr;
    }

    void EditorCore::mapChanges(const ObjectInfo& info, std::string_view layer, ObjectRow& row) const {
        if (layer.empty()) {
            return;
        }
        const auto* base = this->baseOf(info, layer);
        const auto add = [&](std::string& list, std::string_view item) {
            list.append(list.empty() ? "" : " ").append(item);
        };
        const auto field = [&](std::string_view name, bool differs) {
            if (!base || differs) {
                add(row.mapChanged, name);
            }
        };
        const auto* baseText = base ? this->layer.text(base->displayName) : nullptr;
        const std::array<float, 3> noTint{1, 1, 1};
        field("display_name", base && row.displayText != (baseText ? *baseText : std::string()));
        field("scale", base && base->scale.value_or(1) != info.scale.value_or(1));
        field("tint", base && base->tint.value_or(noTint) != info.tint.value_or(noTint));
        field("build_cost", base && base->buildCost.value_or(0) != info.buildCost.value_or(0));
        field("build_time", base && base->buildTime.value_or(1) != info.buildTime.value_or(1));
        field("max_health", base && base->maxHealth.value_or(0) != info.maxHealth.value_or(0));
        field("armor", base && base->armor != info.armor);
        const auto* set = this->effectiveSet(info.commandSet);
        const auto* baseSet = this->baseSlots(info, layer);
        static const std::array<std::string, commandSetSlots> empty{};
        const auto& slots = set ? set->slots : empty;
        const auto& before = baseSet ? *baseSet : empty;
        for (std::size_t slot = 0; slot < commandSetSlots; ++slot) {
            if (!base ? !slots[slot].empty() : slots[slot] != before[slot]) {
                add(row.changedSlots, std::to_string(slot + 1));
            }
        }
        field("command_set", base && !row.changedSlots.empty());
    }

    std::string EditorCore::accept(commands::LayerEdit&& command) {
        if (!this->hasMap()) {
            return this->refuse("error:no_map", "Open a map first: its objects are the map's own");
        }
        this->queueBeforeModelLoading(EditLayer{std::move(command)});
        return "";
    }

    void EditorCore::loadMapLayer(const std::string& mapPath) {
        std::optional<std::string> iniText;
        std::optional<std::string> stringsText;
        this->sideFiles = MapSideFiles{};
        const auto normalized = normalizeArchivePath(mapPath);
        std::string bytes;
        using Wanted = std::pair<std::string, std::optional<std::string>*>;
        const std::array<Wanted, 5> wanted{Wanted{"map.ini", &iniText},
                                           Wanted{"map.str", &stringsText},
                                           Wanted{"solo.ini", &this->sideFiles.soloIni},
                                           Wanted{"readme.txt", &this->sideFiles.readme},
                                           Wanted{"assetusage.txt", &this->sideFiles.assetUsage}};
        if (this->files.exists(normalized)) {
            const auto slash = normalized.rfind('/');
            const auto folder = slash == std::string::npos ? std::string() : normalized.substr(0, slash + 1);
            for (const auto& [name, text]: wanted) {
                if (this->files.read(folder + name, bytes)) {
                    *text = bytes;
                }
            }
        } else {
            const auto folder = std::filesystem::path(mapPath).parent_path();
            for (const auto& [name, text]: wanted) {
                if (const auto file = findInFolder(folder, name); file && readFile(*file, bytes)) {
                    *text = bytes;
                }
            }
        }
        this->layer.load(std::move(iniText), std::move(stringsText));
    }

    std::string EditorCore::writeLayerFiles(const std::filesystem::path& target) {
        const auto folder = target.parent_path();
        const bool ours = !this->userMapsFolder.empty() && [&] {
            std::error_code error;
            const auto relative =
                std::filesystem::weakly_canonical(folder, error)
                    .lexically_relative(std::filesystem::weakly_canonical(this->userMapsFolder, error));
            return !relative.empty() && *relative.begin() != "..";
        }();
        for (const auto& [name, text]: {std::pair{std::string("map.ini"), this->layer.iniText()},
                                        std::pair{std::string("map.str"), this->layer.stringsText()}}) {
            auto existing = findInFolder(folder, name);
            if (text) {
                const auto path = existing.value_or(folder / name);
                if (!writeFile(path, *text)) {
                    return "error: saved the map, but cannot write " + path.string();
                }
            } else if (existing && ours) {
                // A map.ini left from before would change the map; the layer has none now.
                std::error_code error;
                std::filesystem::remove(*existing, error);
            }
        }
        return "";
    }

    void EditorCore::runEditLayer(const commands::LayerEdit& edit) {
        using namespace commands;
        auto& layer = this->layer;
        auto before = layer.state();
        std::string object;
        const auto result = std::visit(
            Overloaded{
                [&](const CopyObject& copy) {
                    object = copy.name;
                    auto error = layer.copy(copy.original, copy.name);
                    return std::pair{error,
                                     std::string("Copied " + copy.original + " as " + copy.name + " (this map only)")};
                },
                [&](const OverrideObject& change) {
                    object = change.name;
                    auto error = layer.override(change.name);
                    return std::pair{error, std::string(change.name + " is edited for this map")};
                },
                [&](const RemoveObject& remove) {
                    object = remove.name;
                    if (this->document) {
                        const auto placed = std::count_if(this->document->objects().begin(),
                                                          this->document->objects().end(),
                                                          [&](const auto& entry) {
                                                              return entry.id != 0 && !entry.removed &&
                                                                     entry.object.templateName == remove.name;
                                                          });
                        if (placed > 0) {
                            return std::pair{std::to_string(placed) + " objects on the map are " + remove.name +
                                                 "; delete them first",
                                             std::string()};
                        }
                    }
                    auto error = layer.remove(remove.name);
                    return std::pair{error, std::string("Deleted " + remove.name + " from this map")};
                },
                [&](const RevertObject& revert) {
                    object = revert.name;
                    auto error = layer.revert(revert.name);
                    return std::pair{error, std::string(revert.name + " is the game's again")};
                },
                [&](const SetDisplayName& set) {
                    object = set.name;
                    auto error = layer.setDisplayName(set.name, set.text);
                    return std::pair{error, std::string(set.name + ": name \"" + set.text + "\"")};
                },
                [&](const SetScale& set) {
                    object = set.name;
                    auto error = layer.setScale(set.name, set.scale);
                    return std::pair{error, std::string(set.name + ": scale " + formatNumber(set.scale))};
                },
                [&](const SetBuildCost& set) {
                    object = set.name;
                    auto error = layer.setBuildCost(set.name, set.cost);
                    return std::pair{error, std::string(set.name + ": cost " + std::to_string(set.cost))};
                },
                [&](const SetBuildTime& set) {
                    object = set.name;
                    auto error = layer.setBuildTime(set.name, set.seconds);
                    return std::pair{error, std::string(set.name + ": build time " + formatNumber(set.seconds) + " s")};
                },
                [&](const SetMaxHealth& set) {
                    object = set.name;
                    auto error = layer.setMaxHealth(set.name, set.health);
                    return std::pair{error, std::string(set.name + ": health " + formatNumber(set.health))};
                },
                [&](const SetArmor& set) {
                    object = set.name;
                    auto error = layer.setArmor(set.name, set.armor);
                    return std::pair{error, std::string(set.name + ": armor " + set.armor)};
                },
                [&](const SetTint& set) {
                    object = set.name;
                    auto error = layer.setTint(set.name, set.tint);
                    return std::pair{error, std::string(set.name + ": color tint " + formatTint(set.tint))};
                },
                [&](const SetWeaponDamage& set) {
                    object = set.name;
                    auto error = layer.setWeaponDamage(set.name, set.slot, set.damage);
                    return std::pair{error,
                                     std::string(set.name + ": " + std::string(weaponSlotNames[std::size_t(set.slot)]) +
                                                 " damage " + formatNumber(set.damage))};
                },
                [&](const SetButton& set) {
                    object = set.name;
                    auto error = layer.setButton(set.name, set.slot, set.button);
                    return std::pair{error,
                                     std::string(set.name + ": slot " + std::to_string(set.slot) + " " +
                                                 (set.button.empty() ? std::string("emptied") : set.button))};
                },
                [&](const SwapButtons& swap) {
                    object = swap.name;
                    auto error = layer.swapButtons(swap.name, swap.first, swap.second);
                    return std::pair{error,
                                     std::string(swap.name + ": slots " + std::to_string(swap.first) + " and " +
                                                 std::to_string(swap.second) + " swapped")};
                },
                [&](const CopyAbility& ability) {
                    object = ability.name;
                    auto error = layer.copyAbility(ability.name, ability.source, ability.button, ability.slot);
                    return std::pair{error,
                                     std::string(ability.name + " has " + ability.source + "'s " + ability.button)};
                },
                [&](const AddBuildButton& build) {
                    object = build.building;
                    auto error = layer.addBuildButton(build.building, build.unit, build.slot);
                    return std::pair{error, std::string(build.building + " builds " + build.unit)};
                },
                [&](const TrainUnit& train) {
                    object = train.building;
                    auto error = layer.train(train.building, train.unit);
                    return std::pair{error, std::string(train.building + " builds " + train.unit)};
                },
                [&](const AddButton& add) {
                    object = add.name;
                    auto error = layer.addButton(add.name, add.button);
                    return std::pair{error, std::string(add.name + " has " + add.button)};
                }},
            edit);
        const auto& [error, done] = result;
        const bool refused = !error.empty();
        const auto message = refused ? "error: " + error : done;
        if (refused) {
            // A refused edit changes nothing, also what it made before it found the problem.
            if (!(layer.state() == before)) {
                layer.restore(before);
            }
        } else if (this->document) {
            // One step of the map's history (map.undo goes back through it and the object edits).
            this->document->recordLayer(std::move(before), layer.state(), done);
        }
        this->publishLayer(message);
        // The checker's names are the layer's objects too.
        this->publishTriggers();
        this->editor.setNote(message, refused ? "error" : "info");
        this->updateMapEditState(message);
        this->publishEditor();
    }

    void EditorCore::restoreLayer(bool undone) {
        this->layer.restore(*this->document->lastLayer());
        if (this->layer.state().triggers != this->triggers.text()) {
            this->triggers.load(this->layer.state().triggers);
        }
        this->publishTriggers();
        const auto message = (undone ? "Undone: " : "Redone: ") + this->document->lastLayerWhat();
        this->publishLayer(message);
        this->editor.setNote(message);
    }

    void EditorCore::publishLayer(const std::string& message) {
        using namespace sqlite_orm;
        const auto& layer = this->layer;
        // Objects: the layer's, and the game rows back for objects it no longer changes.
        std::set<std::string> names;
        for (const auto& object: layer.objects()) {
            names.insert(object.name);
        }
        std::set<std::string> touched = names;
        touched.insert(this->publishedLayerObjects.begin(), this->publishedLayerObjects.end());
        for (const auto& name: touched) {
            this->storage->remove_all<ObjectRow>(where(c(&ObjectRow::name) == name));
            if (const auto* object = layer.find(name)) {
                this->storage->insert(this->objectRow(object->info, layerKindName(object->kind), object->displayText));
            } else if (const auto* info = this->findGameObject(name)) {
                const auto* text = this->catalog.strings.find(info->displayName);
                this->storage->insert(this->objectRow(*info, "", text ? std::string_view(*text) : std::string_view()));
            }
        }
        this->publishedLayerObjects = std::move(names);

        // Command sets and buttons the layer defines or changes (and the game's back).
        std::set<std::string> sets;
        for (const auto& [name, set]: layer.sets()) {
            sets.insert(name);
        }
        std::set<std::string> touchedSets = sets;
        touchedSets.insert(this->publishedLayerSets.begin(), this->publishedLayerSets.end());
        for (const auto& name: touchedSets) {
            this->storage->remove_all<CommandSetSlotRow>(where(c(&CommandSetSlotRow::setName) == name));
            const auto* set = layer.commandSet(name);
            if (!set) {
                continue;
            }
            const bool gameSet = this->catalog.commandSets.count(name) != 0;
            const auto label = !sets.count(name) ? "game" : gameSet ? "override" : "map";
            for (std::size_t slot = 0; slot < commandSetSlots; ++slot) {
                if (!set->slots[slot].empty()) {
                    this->storage->insert(CommandSetSlotRow{0, name, int(slot + 1), set->slots[slot], label});
                }
            }
        }
        this->publishedLayerSets = std::move(sets);
        std::set<std::string> buttons;
        for (const auto& [name, button]: layer.buttons()) {
            buttons.insert(name);
        }
        std::set<std::string> touchedButtons = buttons;
        touchedButtons.insert(this->publishedLayerButtons.begin(), this->publishedLayerButtons.end());
        for (const auto& name: touchedButtons) {
            this->storage->remove_all<CommandButtonRow>(where(c(&CommandButtonRow::name) == name));
            const auto* button = layer.button(name);
            if (!button) {
                continue;
            }
            const bool gameButton = this->catalog.buttons.count(name) != 0;
            const auto* text = layer.text(button->textLabel);
            this->storage->insert(CommandButtonRow{0,
                                                   name,
                                                   button->command,
                                                   button->object,
                                                   button->weaponSlot,
                                                   button->specialPower,
                                                   button->textLabel,
                                                   text ? *text : std::string(),
                                                   button->buttonImage,
                                                   !buttons.count(name) ? "game"
                                                   : gameButton         ? "override"
                                                                        : "map"});
        }
        this->publishedLayerButtons = std::move(buttons);

        this->storage->remove_all<LayerWeaponRow>();
        for (const auto& object: layer.objects()) {
            for (std::size_t slot = 0; slot < 3; ++slot) {
                const auto& weapon = object.weapons[slot];
                if (!weapon.weapon.empty()) {
                    this->storage->insert(LayerWeaponRow{0,
                                                         object.name,
                                                         std::string(weaponSlotNames[slot]),
                                                         weapon.weapon,
                                                         weapon.damage.value_or(0),
                                                         weapon.damage.has_value(),
                                                         weapon.mapWeapon});
                }
            }
        }
        this->storage->remove_all<LayerNoteRow>();
        int errors = 0, warnings = 0;
        for (const auto& note: layer.notes()) {
            (note.level == NoteLevel::error ? errors : warnings) += 1;
            this->storage->insert(LayerNoteRow{0, note.object, std::string(noteLevelName(note.level)), note.text});
        }
        // Nothing new for the clients (a map without map.ini after another one): no re-read of the objects.
        const bool changed = !touched.empty() || !touchedSets.empty() || !touchedButtons.empty() ||
                             !layer.notes().empty() || !this->publishedLayerEmpty || !layer.empty() || !message.empty();
        this->publishedLayerEmpty = layer.empty() && layer.notes().empty();
        if (!changed) {
            return;
        }
        LayerRow row;
        row.revision = ++this->revision;
        row.objectCount = int(layer.objects().size());
        row.errorCount = errors;
        row.warningCount = warnings;
        row.edited = layer.edited();
        row.iniText = layer.iniText().value_or(std::string());
        row.stringsText = layer.stringsText().value_or(std::string());
        row.message = message;
        this->storage->replace(row);
        this->storage->update_all(set(c(&StatusRow::objectsRevision) = ++this->objectsRevision),
                                  where(c(&StatusRow::id) == 1));

        // The map's objects of these templates: their scale, tint and model.
        if (this->document && !this->opening) {
            bool any = false;
            for (const auto& entry: this->document->objects()) {
                if (entry.id != 0 && !entry.removed && touched.count(entry.object.templateName)) {
                    this->writeMapObject(entry.id);
                    any = true;
                }
            }
            if (any) {
                this->updateMapEditState(message);
            }
        }
    }
}
