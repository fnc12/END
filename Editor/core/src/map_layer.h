#pragma once

#include "game_catalog.h"
#include "ini_objects.h"
#include "ini_text.h"
#include "layer_files.h"
#include "map_strings.h"

#include <array>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // How a map object relates to the game's objects:
    //   copy:     a new object of this map, made from another one ("ObjectReskin <name> <original>",
    //             then an "Object <name>" block with the map's changes);
    //   override: a game object the map changes ("Object <name>" with only the changed fields, or
    //             its command set changed by the map);
    //   own:      an object only this map defines in full (a map.ini written by hand: "Object X"
    //             with its modules in AddModule).
    enum class LayerKind { copy, override, own };
    std::string_view layerKindName(LayerKind kind);  // "copy" | "override" | "map"

    // Where an object's command set comes from: the game's, the game's changed by this map, or one
    // this map defines.
    enum class SetLayer { game, override, map };
    std::string_view setLayerName(SetLayer layer);  // "game" | "override" | "map"

    enum class NoteLevel { error, warning };
    std::string_view noteLevelName(NoteLevel level);

    struct LayerNote {
        std::string object;  // the map object it is about, "" the file
        NoteLevel level = NoteLevel::warning;
        std::string text;
    };

    struct LayerWeapon {
        std::string weapon;  // "" empty slot
        std::optional<float> damage;  // PrimaryDamage
        bool mapWeapon = false;  // a Weapon this map defines (a copy the editor made, or the map's own)
    };

    // A map object with what it is after the map's blocks are applied (the game data's values
    // where the map changes nothing).
    struct LayerObject {
        std::string name;
        LayerKind kind = LayerKind::override;
        ObjectInfo info;
        std::string displayText;  // what the game shows for its DisplayName ("" unknown)
        std::array<std::string, commandSetSlots> slots;  // its command set's buttons
        SetLayer setLayer = SetLayer::game;
        std::array<LayerWeapon, 3> weapons;
        int line = 0;  // its first block in map.ini, 1-based (0: only its command set is changed)
    };

    // A map's own layer of objects: its map.ini (+ map.str), which the game reads over its own INI
    // before the map starts (GameLogic.cpp, INI_LOAD_CREATE_OVERRIDES) and sends to the other
    // players with the map. The core keeps the files line for line (ini::Document, MapStrings): a
    // map.ini written by hand renders back byte for byte, blocks the editor does not know stay as
    // written, and an edit changes only its own lines. What the objects are is worked out again
    // from the files after every edit, block by block in file order, the way the game applies them
    // (refresh()).
    //
    // Edits return "" when done or what is wrong (the note the user sees); a refused edit changes
    // nothing.
    class MapLayer {
      public:
        // The game data the layer is applied over.
        struct Game {
            const GameFiles* files = nullptr;
            const GameCatalog* catalog = nullptr;
            // A game object by name (without case), nullptr when none.
            std::function<const ObjectInfo*(std::string_view)> findObject;
            // Every game object.
            const std::vector<ObjectInfo>* objects = nullptr;
        };

        void setGame(Game game);
        // A map's files (text, or nothing when the map has none).
        void load(std::optional<std::string> ini, std::optional<std::string> strings);
        void clear();

        // What to write next to the map: none when the layer has nothing (and the map had no file).
        std::optional<std::string> iniText() const;
        std::optional<std::string> stringsText() const;
        // The files differ from what was loaded or saved.
        bool edited() const {
            return this->files != this->saved;
        }
        void markSaved() {
            this->saved = this->files;
        }
        // The files as they are now, and back to such a state (an undo or redo of the map's history:
        // map_document.h). A restored state renders exactly the text it had.
        const LayerFiles& state() const {
            return this->files;
        }
        void restore(const LayerFiles& files);
        bool empty() const;
        // The trigger set's text: as an edit left it, or as the map was opened or saved with it.
        void setTriggers(std::string text);
        void loadTriggers(std::string text);
        // The map's slot rules: as an edit left them, or as the map was opened or saved with them.
        void setSlotRules(MapSlotRules mapSlotRules);
        void loadSlotRules(MapSlotRules mapSlotRules);

        // The objects of this map, in map.ini order (overridden command sets last).
        const std::vector<LayerObject>& objects() const {
            return this->layerObjects;
        }
        const LayerObject* find(std::string_view name) const;
        // What a template is on this map: a map object, else nullptr (then the game's).
        const ObjectInfo* effective(std::string_view name) const;
        // Problems found in the files and the objects.
        const std::vector<LayerNote>& notes() const {
            return this->layerNotes;
        }
        // Command sets and buttons this map defines or changes, as they are on this map.
        const std::map<std::string, CommandSetInfo, std::less<>>& sets() const {
            return this->mapSets;
        }
        const std::map<std::string, ButtonInfo, std::less<>>& buttons() const {
            return this->mapButtons;
        }
        // A button as it is on this map (the map's, else the game's), nullptr when none.
        const ButtonInfo* button(std::string_view name) const;
        // A weapon as it is on this map (the map's, else the game's), nullptr when none.
        const WeaponInfo* weapon(std::string_view name) const;
        // A command set as it is on this map, nullptr when none.
        const CommandSetInfo* commandSet(std::string_view name) const;
        // The text of a label on this map (map.str, else the game's string table), nullptr.
        const std::string* text(std::string_view label) const;

        // Edits (copy-on-write: a game object's definition is copied into map.ini on its first change).
        std::string copy(const std::string& original, const std::string& name);
        std::string override(const std::string& name);
        std::string remove(const std::string& name);  // a copy or the map's own object
        std::string revert(const std::string& name);  // an override: back to the game's object
        std::string setDisplayName(const std::string& name, const std::string& text);
        // An entry of map.str added or its text changed; removed. Labels are compared without case.
        std::string setString(const std::string& label, const std::string& text);
        std::string removeString(const std::string& label);
        // The whole map.ini replaced by this text (its lines kept as written).
        std::string setIni(std::string_view text);
        std::string setScale(const std::string& name, float scale);
        std::string setTint(const std::string& name, const std::array<float, 3>& tint);
        std::string setBuildCost(const std::string& name, int cost);
        std::string setBuildTime(const std::string& name, float seconds);
        std::string setMaxHealth(const std::string& name, float health);
        std::string setArmor(const std::string& name, const std::string& armor);
        // A map-local copy of the weapon in that slot, with this PrimaryDamage.
        std::string setWeaponDamage(const std::string& name, int slot, float damage);
        // Slot 1..18 of the object's command set ("" empties it).
        std::string setButton(const std::string& name, int slot, const std::string& button);
        std::string swapButtons(const std::string& name, int first, int second);
        // A button of another object with what it needs: a FIRE_WEAPON button brings its weapon (into
        // a free weapon slot; the button is copied when the slot differs), a special power button the
        // modules that grant the power. Slot 0: the first free one.
        std::string
        copyAbility(const std::string& name, const std::string& source, const std::string& button, int slot);
        // The unit's build button (made from its original's for a copy) into a building's command
        // set. Slot 0: the first free one.
        std::string addBuildButton(const std::string& building, const std::string& unit, int slot);
        // The command set's "+" (slots 1-12 first: buildings keep 13 and 14 for the rally point and
        // Sell). train: the unit's build button; addButton: any command button as it is. Refused
        // when the set has it already or has no free slot.
        std::string train(const std::string& building, const std::string& unit);
        std::string addButton(const std::string& name, const std::string& button);
        // The object's button image and portrait drawn from its models: ModelCameo blocks <name>Button (60 x 48) and
        // <name>Portrait (120 x 96) of its Draw modules' models (with their Offset and ModelScale), the object's
        // ButtonImage and SelectPortrait, and the ButtonImage of the map's build buttons of it.
        std::string
        setCameo(const std::string& name, float yaw, float pitch, float zoom, const std::string& background);

        // The template name a copy may get: letters, digits and '_', not taken.
        std::string checkNewName(const std::string& name) const;

      private:
        struct Definition;  // where an object's sets and modules are written
        void refresh();
        void walk(std::size_t open, const std::function<void(const ini::LineView&)>& visit) const;
        std::size_t ensureEditBlock(const std::string& name);
        std::size_t insertBlock(int rank, std::vector<std::string> lines);
        std::optional<std::size_t> findObjectBlock(std::string_view name) const;
        // The child blocks of an object's definition with this key (WeaponSet, ArmorSet) where its
        // values come from: the map's latest block that has them, else its original's.
        std::vector<std::string> definitionChildren(const std::string& name, std::string_view key, int depth = 0) const;
        // The object's Body module as written where it comes from, its tag; empty when none.
        std::vector<std::string> definitionBody(const std::string& name, int depth = 0) const;
        // Modules of an object whose SpecialPowerTemplate is `power`.
        std::vector<std::vector<std::string>>
        definitionPowerModules(const std::string& name, const std::string& power, int depth = 0) const;
        // The lines of a definition's top-level block: from map.ini, else the game's file.
        std::vector<std::string> blockLines(std::string_view type, const std::string& name) const;
        // Copies the object's sets of this kind into its edit block when it has none of its own;
        // returns the index of the set with Conditions = None in the block (made when missing).
        std::size_t ensureSets(const std::string& name, std::string_view key);
        // A field of a set line "<key> = <slot> <rest>" for one slot.
        void setSlotField(std::size_t set, std::string_view key, std::string_view slot, const std::string& rest);
        std::string setSlots(const std::string& name, const std::array<std::string, commandSetSlots>& slots);
        void collectGarbage();
        int firstFreeSlot(const std::array<std::string, commandSetSlots>& slots, int last) const;
        // The slots of an object's command set, and "" or why "+" cannot add a button to it.
        std::string checkFreeSlot(const std::string& name, std::array<std::string, commandSetSlots>& slots) const;
        bool isGameObject(std::string_view name) const;
        const ObjectInfo* anyObject(std::string_view name) const;
        std::string done();

        Game game;
        LayerFiles files, saved;  // now, and as loaded or saved
        bool hadIni = false, hadStrings = false;

        // Worked out by refresh().
        std::vector<LayerObject> layerObjects;
        std::vector<LayerNote> layerNotes;
        std::map<std::string, ObjectInfo, std::less<>> mapObjects;  // copies, own objects, overrides
        std::map<std::string, CommandSetInfo, std::less<>> mapSets;
        std::map<std::string, ButtonInfo, std::less<>> mapButtons;
        std::map<std::string, WeaponInfo, std::less<>> mapWeapons;
        std::set<std::string, std::less<>> newSets, newButtons, newWeapons;  // not in the game data
    };
}
