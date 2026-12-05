#pragma once

#include "ini_text.h"
#include "model_piece.h"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_editor {

    // The weapon slots of a WeaponSet (WeaponSlotType).
    inline constexpr std::array<std::string_view, 3> weaponSlotNames = {"PRIMARY", "SECONDARY", "TERTIARY"};
    // The slot's index, or -1.
    int weaponSlotIndex(std::string_view name);

    // One object template from Data/INI/Object (a unit, building, prop...) or a map's map.ini, with
    // the fields the editor lists and edits. Fields the INI does not set stay empty (unset).
    struct ObjectInfo {
        std::string name;
        std::string definition;  // "Object", "ObjectReskin" or "ChildObject"
        std::string parent;  // template this one copies (ObjectReskin, ChildObject)
        std::string side;
        std::string kindOf;
        std::string buildable;
        std::string editorSorting;
        std::string displayName;  // label for the string table, e.g. "OBJECT:Ranger"
        std::string model;  // W3D model of the first Draw module (default condition state first)
        // What that Draw module keeps hidden when idle, space separated: the WeaponMuzzleFlash
        // names (bones "<name>01", "<name>02"... show only while firing) and the default state's
        // HideSubObject names.
        std::string muzzleFlashes;
        std::string hiddenSubObjects;
        // The first Draw module's Offset (END's W3DModelDraw field), and the later Draw modules that have one: the
        // game draws them all, each moved by its offset (later modules without one, such as tread or upgrade
        // draws, are not read).
        std::array<float, 3> modelOffset{};
        std::vector<ModelPiece> pieces;
        std::string commandSet;
        std::string buttonImage;
        std::optional<int> buildCost;
        std::optional<float> buildTime;
        std::optional<float> scale;
        // ColorTint = R:<r> G:<g> B:<b>: multipliers of the model's lit color (1 each: none).
        std::optional<std::array<float, 3>> tint;
        std::optional<float> maxHealth;  // the Body module's MaxHealth
        std::optional<std::string> armor;  // the Armor of the ArmorSet with Conditions = None
        // The WeaponSet with Conditions = None: PRIMARY, SECONDARY, TERTIARY ("" empty slots).
        std::optional<std::array<std::string, 3>> weapons;
        // An AutoDepositUpdate module's DepositAmount (0 when the module does not set it): what the
        // object pays per payout; none without the module (END-TRIGGERS-DESIGN.md 8.2).
        std::optional<int> depositAmount;
        std::string sourceFile;
        int line = 0;
    };

    // Reads an object's lines into its fields, one line at a time (the lines of an Object or
    // ObjectReskin block, its opening line first). Game data and map.ini use the same reader. In an
    // override (a map's "Object X" over an object that exists, which the game copies first), the
    // block's first WeaponSet replaces the copied weapon sets, its first ArmorSet the armor sets
    // and a Draw module the model, as ThingTemplate's parsers do for a copied template.
    class ObjectFieldReader {
      public:
        ObjectFieldReader(ObjectInfo& info, bool override) : info(info), override(override) {}
        void line(const ini::LineView& line);

      private:
        // The module block a nested line is in (the first block below the object that is not one
        // of the override wrappers AddModule, ReplaceModule...), "" none.
        std::string_view module() const;
        // A line of a later Draw module (this->piece): its Offset, model and the default state's hidden parts.
        void readPieceLine(std::string_view key, std::string_view rest, std::size_t drawLevel);
        ObjectInfo& info;
        bool override = false;
        // The keys of the open blocks below the object (short: kept in the strings themselves).
        std::vector<std::string> blocks;
        bool modelFromDefaultState = false;
        bool drawDone = false;  // the Draw module that gave the model is finished
        // A later Draw module being read: its model and hidden parts, and its Offset when it has one.
        std::optional<ModelPiece> piece;
        bool pieceHasOffset = false;
        bool pieceModelFromDefaultState = false;
        bool drawSeen = false;  // an override's Draw module replaced the copied model
        bool weaponSetSeen = false, armorSetSeen = false;
        bool inAutoDeposit = false;  // inside an AutoDepositUpdate module
        // The set being read: its conditions are None (or not given).
        bool setIsDefault = true;
        std::array<std::string, 3> setWeapons;
        std::string setArmor;
    };

    struct ObjectParseResult {
        std::vector<ObjectInfo> objects;
        std::vector<std::string> warnings;
    };

    // Reads the top-level Object / ObjectReskin / ChildObject blocks of an INI text.
    ObjectParseResult parseObjects(std::string_view text, std::string_view sourceFile);

    // Fills empty fields of ObjectReskin / ChildObject entries from their parents.
    void resolveInheritance(std::vector<ObjectInfo>& objects);
    // Fills the unset fields of `object` from `parent` (what the game's copy gives a reskin).
    void inheritFields(ObjectInfo& object, const ObjectInfo& parent);

    // "R:1.0 G:0.4 B:0.4" (ThingTemplate::parseColorTint), none when malformed.
    std::optional<std::array<float, 3>> parseTint(std::string_view value);
    // "X:-120 Y:50.0 Z:-6" (INI::parseCoord3D: X, Y and Z each followed by a number, colons and spaces between),
    // none when malformed.
    std::optional<std::array<float, 3>> parseCoordinates(std::string_view value);
    std::string formatTint(const std::array<float, 3>& tint);
    // A number as the INI writes it ("2.0", "0.35", "1500"): the shortest form that reads back.
    std::string formatNumber(double value);
}
