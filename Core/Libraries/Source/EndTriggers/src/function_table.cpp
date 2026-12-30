#include "end_triggers/function_table.h"

#include "end_triggers/fixed_point.h"
#include "end_triggers/logic_frames.h"

#include "engine_help_texts.h"

#include <algorithm>
#include <array>
#include <limits>
#include <stdexcept>
#include <string>

namespace etg {

    namespace {
        // Player slots and start positions, 1-based (the engine's MAX_SLOTS).
        constexpr Range playerNumbers{1, 8};

        // DepositAmount and the oil income action: the limit the legacy OIL_DERRICK_SET_INCOME clamps
        // to (ScriptActions.cpp), so that amount * percent / 100 fits an Int.
        constexpr Range depositAmounts{0, 100000};

        constexpr std::array<Parameter, 1> everyParameters{
            Parameter{.name = "seconds",
                      .valueType = ValueType::integer,
                      .defaultText = "5",
                      // The frame count of the period fits an int32.
                      .range = Range{1, std::numeric_limits<std::int32_t>::max() / logicFramesPerSecond},
                      .constantOnly = true},
        };

        constexpr std::array<Parameter, 1> areaParameters{
            Parameter{.name = "name",
                      .valueType = ValueType::text,
                      .defaultText = "\"\"",
                      .constantOnly = true,
                      .nameKind = NameKind::area},
        };

        constexpr std::array<Parameter, 2> areaContainsParameters{
            Parameter{.name = "area", .valueType = ValueType::area, .defaultText = "area(\"\")"},
            Parameter{.name = "object", .valueType = ValueType::object, .defaultText = "event.object()"},
        };

        constexpr std::array<Parameter, 1> objectParameters{
            Parameter{.name = "object", .valueType = ValueType::object, .defaultText = "event.object()"},
        };

        constexpr std::array<Parameter, 2> kindOfParameters{
            Parameter{.name = "object", .valueType = ValueType::object, .defaultText = "event.object()"},
            Parameter{.name = "kind", .valueType = ValueType::kindOf, .defaultText = "kind_of(\"STRUCTURE\")"},
        };

        constexpr std::array<Parameter, 2> testStatusParameters{
            Parameter{.name = "object", .valueType = ValueType::object, .defaultText = "event.object()"},
            Parameter{.name = "status",
                      .valueType = ValueType::objectStatus,
                      .defaultText = "object_status(\"DESTROYED\")"},
        };

        constexpr std::array<Parameter, 1> kindOfNameParameters{
            Parameter{.name = "name",
                      .valueType = ValueType::text,
                      .defaultText = "\"STRUCTURE\"",
                      .constantOnly = true,
                      .nameKind = NameKind::kindOf},
        };

        constexpr std::array<Parameter, 1> objectStatusNameParameters{
            Parameter{.name = "name",
                      .valueType = ValueType::text,
                      .defaultText = "\"DESTROYED\"",
                      .constantOnly = true,
                      .nameKind = NameKind::objectStatus},
        };

        constexpr std::array<Parameter, 1> deathTypeNameParameters{
            Parameter{.name = "name",
                      .valueType = ValueType::text,
                      .defaultText = "\"NORMAL\"",
                      .constantOnly = true,
                      .nameKind = NameKind::deathType},
        };

        constexpr std::array<Parameter, 1> playerParameters{
            Parameter{.name = "number", .valueType = ValueType::integer, .defaultText = "1", .range = playerNumbers},
        };

        // object.set_max_health: the object and its health without its veterancy (a million is far above any object's
        // of the game: a Command Center has 5000).
        constexpr std::array<Parameter, 2> setMaxHealthParameters{
            Parameter{.name = "object", .valueType = ValueType::object, .defaultText = "event.object()"},
            Parameter{.name = "health",
                      .valueType = ValueType::integer,
                      .defaultText = "200",
                      .range = Range{1, 1000000}},
        };

        // object.set_damage_bonus: the object and its bonus in percent (-100: no damage at all).
        constexpr std::array<Parameter, 2> setDamageBonusParameters{
            Parameter{.name = "object", .valueType = ValueType::object, .defaultText = "event.object()"},
            Parameter{.name = "percent",
                      .valueType = ValueType::integer,
                      .defaultText = "10",
                      .range = Range{-100, 10000}},
        };

        // player.add_money: the player and the money, a negative amount taken away (a million is far above any
        // object's cost of the game: a Command Center costs 2000).
        constexpr std::array<Parameter, 2> addMoneyParameters{
            Parameter{.name = "player", .valueType = ValueType::player, .defaultText = "player(1)"},
            Parameter{.name = "amount",
                      .valueType = ValueType::integer,
                      .defaultText = "100",
                      .range = Range{-1000000, 1000000}},
        };

        // player.set_cash_bounty: the player and the share of a killed enemy's cost in percent (the GLA's Cash
        // Bounty gives 5, 10 or 20; 0 is none, every player's at the start).
        constexpr std::array<Parameter, 2> setCashBountyParameters{
            Parameter{.name = "player", .valueType = ValueType::player, .defaultText = "player(1)"},
            Parameter{.name = "percent", .valueType = ValueType::integer, .defaultText = "20", .range = Range{0, 1000}},
        };

        // object.item_charges: the object and an item's upgrade name (its Upgrade in the map's INI).
        constexpr std::array<Parameter, 2> itemChargesParameters{
            Parameter{.name = "object", .valueType = ValueType::object, .defaultText = "event.object()"},
            Parameter{.name = "item", .valueType = ValueType::text, .defaultText = "\"\""},
        };

        // player.take_inventory and player.give_inventory: the player who keeps the items and the hero.
        constexpr std::array<Parameter, 2> playerInventoryParameters{
            Parameter{.name = "player", .valueType = ValueType::player, .defaultText = "player(1)"},
            Parameter{.name = "object", .valueType = ValueType::object, .defaultText = "event.object()"},
        };

        // A player value (player(1), start_player(1), object.controlling_player(...)).
        constexpr std::array<Parameter, 1> playerValueParameters{
            Parameter{.name = "player", .valueType = ValueType::player, .defaultText = "player(1)"},
        };

        constexpr std::array<Parameter, 1> objectTypeParameters{
            Parameter{.name = "name",
                      .valueType = ValueType::text,
                      .defaultText = "\"\"",
                      .constantOnly = true,
                      .nameKind = NameKind::objectType},
        };

        constexpr std::array<Parameter, 2> minimumMaximumParameters{
            Parameter{.name = "first", .valueType = ValueType::integer, .defaultText = "0"},
            Parameter{.name = "second", .valueType = ValueType::integer, .defaultText = "0"},
        };

        constexpr std::array<Parameter, 3> clampParameters{
            Parameter{.name = "value", .valueType = ValueType::integer, .defaultText = "0"},
            Parameter{.name = "low", .valueType = ValueType::integer, .defaultText = "0"},
            Parameter{.name = "high", .valueType = ValueType::integer, .defaultText = "0"},
        };

        constexpr std::array<Parameter, 1> labelParameters{
            Parameter{.name = "label",
                      .valueType = ValueType::text,
                      .defaultText = "\"\"",
                      .constantOnly = true,
                      .nameKind = NameKind::label},
        };

        constexpr std::array<Parameter, 1> triggerParameters{
            Parameter{.name = "name",
                      .valueType = ValueType::text,
                      .defaultText = "\"\"",
                      .constantOnly = true,
                      .nameKind = NameKind::trigger},
        };

        constexpr std::array<Parameter, 2> setIncomeParameters{
            Parameter{.name = "type",
                      .valueType = ValueType::objectType,
                      .defaultText = "object_type(\"\")",
                      .everyType = true},
            Parameter{.name = "amount", .valueType = ValueType::integer, .defaultText = "100", .range = depositAmounts},
        };

        constexpr std::array<Parameter, 2> showIncomeParameters{
            Parameter{.name = "type",
                      .valueType = ValueType::objectType,
                      .defaultText = "object_type(\"\")",
                      .everyType = true},
            Parameter{.name = "label", .valueType = ValueType::text, .defaultText = "label(\"\")"},
        };

        constexpr std::array<Parameter, 1> hideIncomeParameters{
            Parameter{.name = "type",
                      .valueType = ValueType::objectType,
                      .defaultText = "object_type(\"\")",
                      .everyType = true},
        };

        constexpr std::array<Parameter, 1> messageParameters{
            Parameter{.name = "text", .valueType = ValueType::text, .defaultText = "label(\"\")"},
        };

        constexpr std::array<Parameter, 2> createRadarEventParameters{
            Parameter{.name = "object", .valueType = ValueType::object, .defaultText = "event.object()"},
            Parameter{.name = "type",
                      .valueType = ValueType::radarEventType,
                      .defaultText = "radar_event_type(\"INFORMATION\")"},
        };

        constexpr std::array<Parameter, 1> radarEventTypeNameParameters{
            Parameter{.name = "name",
                      .valueType = ValueType::text,
                      .defaultText = "\"INFORMATION\"",
                      .constantOnly = true,
                      .nameKind = NameKind::radarEventType},
        };

        constexpr std::array<Parameter, 1> objectNameParameters{
            Parameter{.name = "name",
                      .valueType = ValueType::text,
                      .defaultText = "\"\"",
                      .constantOnly = true,
                      .nameKind = NameKind::objectName},
        };

        constexpr std::array<Parameter, 1> waypointNameParameters{
            Parameter{.name = "name",
                      .valueType = ValueType::text,
                      .defaultText = "\"\"",
                      .constantOnly = true,
                      .nameKind = NameKind::waypointName},
        };

        constexpr std::array<Parameter, 2> distanceParameters{
            Parameter{.name = "from", .valueType = ValueType::position, .defaultText = "no_position()"},
            Parameter{.name = "to", .valueType = ValueType::position, .defaultText = "no_position()"},
        };

        constexpr std::array<Parameter, 3> createObjectParameters{
            Parameter{.name = "type", .valueType = ValueType::objectType, .defaultText = "object_type(\"\")"},
            Parameter{.name = "player", .valueType = ValueType::player, .defaultText = "player(1)"},
            Parameter{.name = "position", .valueType = ValueType::position, .defaultText = "no_position()"},
        };

        constexpr std::array<Parameter, 2> attackParameters{
            Parameter{.name = "object", .valueType = ValueType::object, .defaultText = "event.object()"},
            Parameter{.name = "target", .valueType = ValueType::object, .defaultText = "no_object()"},
        };

        constexpr std::array<Parameter, 2> moveToParameters{
            Parameter{.name = "object", .valueType = ValueType::object, .defaultText = "event.object()"},
            Parameter{.name = "position", .valueType = ValueType::position, .defaultText = "no_position()"},
        };

        constexpr std::array<Parameter, 1> sideNameParameters{
            Parameter{.name = "name",
                      .valueType = ValueType::text,
                      .defaultText = "\"America\"",
                      .constantOnly = true,
                      .nameKind = NameKind::side},
        };

        constexpr std::array<Parameter, 1> difficultyNameParameters{
            Parameter{.name = "name",
                      .valueType = ValueType::text,
                      .defaultText = "\"medium\"",
                      .constantOnly = true,
                      .nameKind = NameKind::difficulty},
        };

        constexpr std::array<Parameter, 2> twoPlayersParameters{
            Parameter{.name = "player", .valueType = ValueType::player, .defaultText = "player(1)"},
            Parameter{.name = "other", .valueType = ValueType::player, .defaultText = "player(2)"},
        };

        constexpr std::array<Parameter, 1> fixedOfIntegerParameters{
            Parameter{.name = "number",
                      .valueType = ValueType::integer,
                      .defaultText = "0",
                      .range = fixedIntegerRange},
        };

        constexpr std::array<Parameter, 1> waitParameters{
            Parameter{.name = "seconds", .valueType = ValueType::fixed, .defaultText = "1.0"},
        };

        constexpr std::array<Parameter, 2> attackMovePathParameters{
            Parameter{.name = "object", .valueType = ValueType::object, .defaultText = "event.object()"},
            Parameter{.name = "waypoint",
                      .valueType = ValueType::text,
                      .defaultText = "\"\"",
                      .constantOnly = true,
                      .nameKind = NameKind::waypointName},
        };

        constexpr std::array<Parameter, 1> angleParameters{
            Parameter{.name = "angle", .valueType = ValueType::fixed, .defaultText = "0.0"},
        };

        constexpr std::array<Parameter, 2> enableTriggerParameters{
            Parameter{.name = "trigger", .valueType = ValueType::trigger, .defaultText = "trigger(\"\")"},
            Parameter{.name = "on", .valueType = ValueType::boolean, .defaultText = "true"},
        };

        constexpr std::array<Parameter, 1> soundParameters{
            Parameter{.name = "sound", .valueType = ValueType::text, .defaultText = "\"\"", .constantOnly = true},
        };

        constexpr std::array<Parameter, 2> soundForPlayerParameters{
            Parameter{.name = "sound", .valueType = ValueType::text, .defaultText = "\"\"", .constantOnly = true},
            Parameter{.name = "player", .valueType = ValueType::player, .defaultText = "player(1)"},
        };

        constexpr std::array<Parameter, 2> soundAtParameters{
            Parameter{.name = "sound", .valueType = ValueType::text, .defaultText = "\"\"", .constantOnly = true},
            Parameter{.name = "position", .valueType = ValueType::position, .defaultText = "no_position()"},
        };

        constexpr std::array<Parameter, 1> musicParameters{
            Parameter{.name = "track", .valueType = ValueType::text, .defaultText = "\"\"", .constantOnly = true},
        };

        constexpr std::array<Parameter, 5> cameraMoveParameters{
            Parameter{.name = "player", .valueType = ValueType::player, .defaultText = "player(1)"},
            Parameter{.name = "position", .valueType = ValueType::position, .defaultText = "no_position()"},
            Parameter{.name = "seconds", .valueType = ValueType::fixed, .defaultText = "1.0"},
            Parameter{.name = "ease_in", .valueType = ValueType::fixed, .defaultText = "0.0"},
            Parameter{.name = "ease_out", .valueType = ValueType::fixed, .defaultText = "0.0"},
        };

        constexpr FunctionEntry event(std::string_view id,
                                      std::string_view category,
                                      std::string_view name,
                                      std::string_view phrase,
                                      std::string_view hint,
                                      std::span<const Parameter> parameters = {},
                                      Responses providedResponses = Responses::none) {
            FunctionEntry functionEntry;
            functionEntry.id = id;
            functionEntry.functionKind = FunctionKind::event;
            functionEntry.category = category;
            functionEntry.name = name;
            functionEntry.phrase = phrase;
            functionEntry.hint = hint;
            functionEntry.parameters = parameters;
            functionEntry.providedResponses = providedResponses;
            return functionEntry;
        }

        constexpr FunctionEntry call(std::string_view id,
                                     std::string_view category,
                                     std::string_view name,
                                     std::string_view phrase,
                                     std::string_view hint,
                                     std::span<const Parameter> parameters,
                                     ValueType returnValueType) {
            FunctionEntry functionEntry;
            functionEntry.id = id;
            functionEntry.functionKind = FunctionKind::call;
            functionEntry.category = category;
            functionEntry.name = name;
            functionEntry.phrase = phrase;
            functionEntry.hint = hint;
            functionEntry.parameters = parameters;
            functionEntry.returnValueType = returnValueType;
            return functionEntry;
        }

        constexpr FunctionEntry constantCall(FunctionEntry functionEntry, Builtin builtin = Builtin::none) {
            functionEntry.constant = true;
            functionEntry.builtin = builtin;
            return functionEntry;
        }

        constexpr FunctionEntry response(FunctionEntry functionEntry, Responses neededResponses) {
            functionEntry.neededResponses = neededResponses;
            return functionEntry;
        }

        // An engine term: its "?" help in the editor (engine_help_texts.h).
        constexpr FunctionEntry helped(FunctionEntry functionEntry, std::string_view help) {
            functionEntry.help = help;
            return functionEntry;
        }

        // A lookup that reads the game's state each time it runs, never linked at the load.
        constexpr FunctionEntry evaluatedAtRunTime(FunctionEntry functionEntry) {
            functionEntry.evaluatedAtRunTime = true;
            return functionEntry;
        }

        // A call that may also stand as an action line, its result dropped.
        constexpr FunctionEntry usableAsAction(FunctionEntry functionEntry) {
            functionEntry.usableAsAction = true;
            return functionEntry;
        }

        // An entry the trigger library computes itself (builtin.h).
        constexpr FunctionEntry computedBy(FunctionEntry functionEntry, Builtin builtin) {
            functionEntry.builtin = builtin;
            return functionEntry;
        }

        constexpr FunctionEntry action(std::string_view id,
                                       std::string_view category,
                                       std::string_view name,
                                       std::string_view phrase,
                                       std::string_view hint,
                                       std::span<const Parameter> parameters) {
            FunctionEntry functionEntry;
            functionEntry.id = id;
            functionEntry.functionKind = FunctionKind::action;
            functionEntry.category = category;
            functionEntry.name = name;
            functionEntry.phrase = phrase;
            functionEntry.hint = hint;
            functionEntry.parameters = parameters;
            return functionEntry;
        }

        // The Hormuz set (13), then the object events and conditions in the engine's terms, then the
        // radar event (13.2), then the object's player and the playable side (13.3), then the damage
        // event and its responses, then the object variables' calls, then the positions' (END-SANDWORM-PLAN.md 5.1,
        // 6.2), then the objects triggers make, then the defeat of a player (victory by the map's triggers), then the
        // orders (END-SANDWORM-PLAN.md 6.3), then the player's side, difficulty and allies, then the attack-move orders
        // (END-CORRIDORS, C11), then fixed(n) of the decimal numbers and wait (END-SANDWORM-PLAN.md 5.5), then the end of
        // a fight on an attack-move, the object's facing and its waypoint, and the angle conversions (the corridors'
        // playtest), then what one computer sees and hears: the sounds, the music instead of the background music and
        // a player's camera, then the general's levels of a hero map: the event of a level gained, its player, the
        // level, and the hero's health and damage the map's triggers set by it, then a hero map's money: money given
        // or taken, the player's money and his cash bounty, then a hero map's shop: an item bought, an item's charges,
        // and a dead hero's items kept by his player and given to the next one, then the selection of an object for its
        // player. Ids are stable forever: append new entries, never reorder or remove after release (the FunctionId is
        // the index).
        constexpr std::array<FunctionEntry, 81> functionEntries{
            computedBy(
                event("map.init", "Map", "Map initialization", "Map initialization", "Once, when the game starts."),
                Builtin::mapInitialization),
            computedBy(event("time.every",
                             "Time",
                             "Periodic event",
                             "Every {0} seconds of game time",
                             "Runs every given number of seconds.",
                             everyParameters),
                       Builtin::periodic),
            // Was unit.dies (the engine has no units, only objects, and the event's name says that the
            // death has happened): the same index, so the programs compiled from it are the same.
            helped(event("object.did_die",
                         "Object",
                         "An object did die",
                         "An object did die",
                         "Object::onDie: dead, the kill counted, still whole on the map; debris too.",
                         {},
                         Responses::object | Responses::killer | Responses::deathType | Responses::killScored),
                   objectDidDieHelp),
            helped(call("area",
                        "Area",
                        "Area by name",
                        "Area {0}",
                        "A polygon trigger of the map.",
                        areaParameters,
                        ValueType::area),
                   areaHelp),
            helped(call("area.contains",
                        "Area",
                        "Area contains object",
                        "{0} contains {1}",
                        "Whether the object's position is inside the area.",
                        areaContainsParameters,
                        ValueType::boolean),
                   areaContainsHelp),
            helped(call("object.is_structure",
                        "Object",
                        "Object is a structure",
                        "{0} is a structure",
                        "Whether the object is a structure.",
                        objectParameters,
                        ValueType::boolean),
                   kindOfHelp),
            computedBy(response(call("event.object",
                                     "Event response",
                                     "Triggering object",
                                     "Triggering object",
                                     "The object of the event being handled.",
                                     {},
                                     ValueType::object),
                                Responses::object),
                       Builtin::eventObject),
            computedBy(response(call("event.killer",
                                     "Event response",
                                     "Killer",
                                     "Killer",
                                     "The object that killed the object of object.did_die.",
                                     {},
                                     ValueType::object),
                                Responses::killer),
                       Builtin::eventKiller),
            helped(constantCall(call("start_player",
                                     "Player",
                                     "Player at start position",
                                     "Player at start position {0}",
                                     "The player who starts at the given start position.",
                                     playerParameters,
                                     ValueType::player)),
                   startPlayerHelp),
            helped(constantCall(call("player",
                                     "Player",
                                     "Player",
                                     "Player {0}",
                                     "The player of the given slot.",
                                     playerParameters,
                                     ValueType::player)),
                   playerHelp),
            helped(constantCall(
                       call("object_type",
                            "Object type",
                            "Object type by name",
                            "Object type {0}",
                            "An object type; \"\" means every type with an oil income where a parameter allows it.",
                            objectTypeParameters,
                            ValueType::objectType)),
                   objectTypeHelp),
            constantCall(call("min",
                              "Math",
                              "Minimum",
                              "Min({0}, {1})",
                              "The smaller of two integers.",
                              minimumMaximumParameters,
                              ValueType::integer),
                         Builtin::minimum),
            constantCall(call("max",
                              "Math",
                              "Maximum",
                              "Max({0}, {1})",
                              "The larger of two integers.",
                              minimumMaximumParameters,
                              ValueType::integer),
                         Builtin::maximum),
            constantCall(call("clamp",
                              "Math",
                              "Clamp",
                              "{0} clamped to {1}..{2}",
                              "min(max(value, low), high).",
                              clampParameters,
                              ValueType::integer),
                         Builtin::clamp),
            helped(constantCall(call("label",
                                     "Text",
                                     "String by label",
                                     "String {0}",
                                     "A string of the map's string table or of the game's.",
                                     labelParameters,
                                     ValueType::text),
                                Builtin::label),
                   labelHelp),
            constantCall(call("trigger",
                              "Trigger",
                              "Trigger by name",
                              "Trigger {0}",
                              "A trigger of this map.",
                              triggerParameters,
                              ValueType::trigger),
                         Builtin::trigger),
            helped(action("oil.set_income",
                          "Oil derricks",
                          "Set the income of oil derricks",
                          "Set the income of {0} to {1}",
                          "Writes DepositAmount of the type, or of every type.",
                          setIncomeParameters),
                   depositAmountHelp),
            helped(action("oil.show_income",
                          "Oil derricks",
                          "Show the oil income",
                          "Show the income of {0} as {1}",
                          "Shows the income per payout of the type on screen.",
                          showIncomeParameters),
                   incomeDisplayHelp),
            helped(action("oil.hide_income",
                          "Oil derricks",
                          "Hide the oil income",
                          "Hide the income of {0}",
                          "Removes the income display of the type.",
                          hideIncomeParameters),
                   incomeDisplayHelp),
            helped(action("message.all",
                          "Message",
                          "Message to all players",
                          "Show {0} to all players",
                          "A message line for every player.",
                          messageParameters),
                   messageHelp),
            computedBy(action("trigger.enable",
                              "Trigger",
                              "Turn a trigger on or off",
                              "Turn {0} on: {1}",
                              "Turns the trigger on or off.",
                              enableTriggerParameters),
                       Builtin::enableTrigger),
            helped(event("object.will_destroy",
                         "Object",
                         "An object will be destroyed",
                         "An object will be destroyed",
                         "GameLogic::destroyObject, first: about to leave the world, still complete.",
                         {},
                         Responses::object),
                   objectWillDestroyHelp),
            helped(event("object.did_destroy",
                         "Object",
                         "An object did get destroyed",
                         "An object did get destroyed",
                         "GameLogic::destroyObject, last: DESTROYED, deleted at the end of the frame.",
                         {},
                         Responses::object),
                   objectDidDestroyHelp),
            helped(call("object.is_kind_of",
                        "Object",
                        "Object is of a KindOf",
                        "{0} is KindOf {1}",
                        "Whether the object's type has the KindOf flag (Object::isKindOf).",
                        kindOfParameters,
                        ValueType::boolean),
                   kindOfHelp),
            helped(call("object.test_status",
                        "Object",
                        "Object has an ObjectStatus",
                        "{0} has ObjectStatus {1}",
                        "Whether the object has the status flag now (Object::testStatus).",
                        testStatusParameters,
                        ValueType::boolean),
                   objectStatusHelp),
            helped(computedBy(response(call("event.death_type",
                                            "Event response",
                                            "Death type",
                                            "Death type",
                                            "How the object of object.did_die died (its DeathType).",
                                            {},
                                            ValueType::deathType),
                                       Responses::deathType),
                              Builtin::eventDeathType),
                   deathTypeHelp),
            helped(computedBy(response(call("event.kill_scored",
                                            "Event response",
                                            "Kill scored",
                                            "Kill scored",
                                            "Whether the killer's player counted the death in its score.",
                                            {},
                                            ValueType::boolean),
                                       Responses::killScored),
                              Builtin::eventKillScored),
                   killScoredHelp),
            helped(constantCall(call("kind_of",
                                     "KindOf",
                                     "KindOf by name",
                                     "KindOf {0}",
                                     "One of the engine's KindOf flags.",
                                     kindOfNameParameters,
                                     ValueType::kindOf)),
                   kindOfHelp),
            helped(constantCall(call("object_status",
                                     "ObjectStatus",
                                     "ObjectStatus by name",
                                     "ObjectStatus {0}",
                                     "One of the engine's ObjectStatus flags.",
                                     objectStatusNameParameters,
                                     ValueType::objectStatus)),
                   objectStatusHelp),
            helped(constantCall(call("death_type",
                                     "DeathType",
                                     "DeathType by name",
                                     "DeathType {0}",
                                     "One of the engine's death types.",
                                     deathTypeNameParameters,
                                     ValueType::deathType)),
                   deathTypeHelp),
            helped(action("radar.create_event",
                          "Radar",
                          "Create a radar event",
                          "Radar event {1} at {0}",
                          "A mark on every player's radar at the object (Radar::createEvent).",
                          createRadarEventParameters),
                   radarCreateEventHelp),
            helped(constantCall(call("radar_event_type",
                                     "RadarEventType",
                                     "RadarEventType by name",
                                     "RadarEventType {0}",
                                     "One of the engine's radar event types.",
                                     radarEventTypeNameParameters,
                                     ValueType::radarEventType)),
                   radarEventTypeHelp),
            helped(call("object.controlling_player",
                        "Object",
                        "Controlling player of an object",
                        "Controlling player of {0}",
                        "The player who controls the object now (Object::getControllingPlayer).",
                        objectParameters,
                        ValueType::player),
                   controllingPlayerHelp),
            helped(call("player.is_playable_side",
                        "Player",
                        "Player is a playable side",
                        "{0} is a playable side",
                        "Whether the player plays a side, not the civilians or the neutral player "
                        "(Player::isPlayableSide).",
                        playerValueParameters,
                        ValueType::boolean),
                   playableSideHelp),
            helped(event("object.did_take_damage",
                         "Object",
                         "An object did take damage",
                         "An object did take damage",
                         "Object::attemptDamage, last: the damage lowered its health; after did_die if it killed.",
                         {},
                         Responses::object | Responses::attacker | Responses::attackingPlayer),
                   objectDidTakeDamageHelp),
            helped(computedBy(response(call("event.attacker",
                                            "Event response",
                                            "Attacker",
                                            "Attacker",
                                            "The object whose damage the object of object.did_take_damage took.",
                                            {},
                                            ValueType::object),
                                       Responses::attacker),
                              Builtin::eventAttacker),
                   attackerHelp),
            helped(computedBy(response(call("event.attacking_player",
                                            "Event response",
                                            "Attacking player",
                                            "Attacking player",
                                            "The player whose damage the object of object.did_take_damage took.",
                                            {},
                                            ValueType::player),
                                       Responses::attackingPlayer),
                              Builtin::eventAttackingPlayer),
                   attackingPlayerHelp),
            helped(constantCall(call("no_object",
                                     "Object",
                                     "No object",
                                     "No object",
                                     "The object ID that names no object: an object variable's start value.",
                                     {},
                                     ValueType::object),
                                Builtin::noObject),
                   noObjectHelp),
            helped(evaluatedAtRunTime(call("object_named",
                                           "Object",
                                           "Object by name",
                                           "Object named {0}",
                                           "The placed object of the map with that name; no object when it is gone.",
                                           objectNameParameters,
                                           ValueType::object)),
                   objectNamedHelp),
            helped(constantCall(call("no_position",
                                     "Position",
                                     "No position",
                                     "No position",
                                     "The position that is no point of any map: object.position of no object.",
                                     {},
                                     ValueType::position),
                                Builtin::noPosition),
                   noPositionHelp),
            helped(constantCall(call("waypoint",
                                     "Position",
                                     "Waypoint by name",
                                     "Waypoint {0}",
                                     "The point of a waypoint of the map, in whole world units.",
                                     waypointNameParameters,
                                     ValueType::position)),
                   waypointHelp),
            helped(call("object.position",
                        "Object",
                        "Object's position",
                        "Position of {0}",
                        "Where the object is now, in whole world units; no position for no object.",
                        objectParameters,
                        ValueType::position),
                   objectPositionHelp),
            helped(computedBy(call("distance",
                                   "Position",
                                   "Distance",
                                   "Distance from {0} to {1}",
                                   "The distance between two positions in whole world units; -1 for no position.",
                                   distanceParameters,
                                   ValueType::integer),
                              Builtin::distance),
                   distanceHelp),
            helped(usableAsAction(call("object.create",
                                       "Object",
                                       "Create an object",
                                       "Create {0} for {1} at {2}",
                                       "A new object of the type for the player, on the ground there; no object when "
                                       "it cannot be made.",
                                       createObjectParameters,
                                       ValueType::object)),
                   objectCreateHelp),
            helped(action("player.defeat",
                          "Player",
                          "Defeat a player",
                          "Defeat {0}",
                          "The player loses the game (VictoryConditions); it ends when one alliance is left.",
                          playerValueParameters),
                   defeatPlayerHelp),
            helped(action("object.attack",
                          "Object",
                          "Order an attack",
                          "{0} attacks {1}",
                          "An attack of an enemy, as a player's right click; nothing for an ally, a neutral or one "
                          "that is gone.",
                          attackParameters),
                   objectAttackHelp),
            helped(action("object.stop",
                          "Object",
                          "Order a stop",
                          "{0} stops",
                          "The object stops and stands idle, as EA's NAMED_STOP; nothing when it is gone.",
                          objectParameters),
                   objectStopHelp),
            helped(action("object.move_to",
                          "Object",
                          "Order a move",
                          "{0} moves to {1}",
                          "The object moves to the point, as EA's MOVE_NAMED_UNIT_TO; nothing for no position.",
                          moveToParameters),
                   objectMoveToHelp),
            helped(constantCall(call("side",
                                     "Player",
                                     "Side by name",
                                     "Side {0}",
                                     "The Side of a faction in PlayerTemplate.ini (America, ChinaTankGeneral, ...).",
                                     sideNameParameters,
                                     ValueType::side)),
                   sideHelp),
            helped(call("player.side",
                        "Player",
                        "Player's side",
                        "Side of {0}",
                        "The side the player plays (Player::getSide); no side for no player.",
                        playerValueParameters,
                        ValueType::side),
                   sideHelp),
            helped(constantCall(
                       call("difficulty",
                            "Player",
                            "Difficulty by name",
                            "Difficulty {0}",
                            "One of the engine's difficulties: easy, medium or hard, as the slot rules write them.",
                            difficultyNameParameters,
                            ValueType::difficulty)),
                   difficultyHelp),
            helped(call("player.difficulty",
                        "Player",
                        "Player's difficulty",
                        "Difficulty of {0}",
                        "The player's difficulty (Player::getPlayerDifficulty): a computer's is its slot's.",
                        playerValueParameters,
                        ValueType::difficulty),
                   difficultyHelp),
            helped(call("player.are_allies",
                        "Player",
                        "Players are allies",
                        "{0} and {1} are allies",
                        "Whether each player's relationship to the other is ALLIES (Player::getRelationship).",
                        twoPlayersParameters,
                        ValueType::boolean),
                   areAlliesHelp),
            helped(action("object.attack_move_to",
                          "Object",
                          "Order an attack-move",
                          "{0} attack-moves to {1}",
                          "The object goes to the point and fights the enemies it meets on the way, as a player's "
                          "attack-move; nothing for no position.",
                          moveToParameters),
                   objectAttackMoveToHelp),
            helped(action("object.attack_move_path",
                          "Object",
                          "Order an attack-move along a path",
                          "{0} attack-moves along the path from waypoint {1}",
                          "The object follows the linked waypoints from that one and fights the enemies it meets on "
                          "the way.",
                          attackMovePathParameters),
                   objectAttackMovePathHelp),
            helped(constantCall(call("fixed",
                                     "Math",
                                     "Integer as a decimal number",
                                     "{0} as a decimal number",
                                     "The integer as a fixed number: fixed(3) is 3.0.",
                                     fixedOfIntegerParameters,
                                     ValueType::fixed),
                                Builtin::fixedOfInteger),
                   fixedOfIntegerHelp),
            helped(computedBy(action("wait",
                                     "Time",
                                     "Wait",
                                     "Wait {0} seconds",
                                     "The rest of the actions run after that much game time.",
                                     waitParameters),
                              Builtin::waitSeconds),
                   waitHelp),
            helped(event("object.did_finish_fight",
                         "Object",
                         "An object did finish a fight",
                         "An object did finish a fight",
                         "An attack-move state: its fight is over, no new target, the object goes on with its order.",
                         {},
                         Responses::object),
                   objectDidFinishFightHelp),
            helped(call("object.facing_angle",
                        "Object",
                        "Object's facing angle",
                        "Facing angle of {0}",
                        "The direction the object faces now in radians (Object::getOrientation): 0 east, "
                        "counterclockwise.",
                        objectParameters,
                        ValueType::fixed),
                   objectFacingAngleHelp),
            helped(call("object.current_waypoint",
                        "Object",
                        "Object's current waypoint",
                        "Current waypoint of {0}",
                        "The waypoint of its waypoint path the object walks to now; no position when it follows none.",
                        objectParameters,
                        ValueType::position),
                   objectCurrentWaypointHelp),
            helped(computedBy(call("math.deg_to_rad",
                                   "Math",
                                   "Degrees to radians",
                                   "{0} degrees in radians",
                                   "The angle in degrees as radians.",
                                   angleParameters,
                                   ValueType::fixed),
                              Builtin::degreesToRadians),
                   angleConversionHelp),
            helped(computedBy(call("math.rad_to_deg",
                                   "Math",
                                   "Radians to degrees",
                                   "{0} radians in degrees",
                                   "The angle in radians as degrees.",
                                   angleParameters,
                                   ValueType::fixed),
                              Builtin::radiansToDegrees),
                   angleConversionHelp),
            helped(
                action(
                    "sound.play",
                    "Sound",
                    "Play a sound",
                    "Play sound {0}",
                    "Every player hears the sound (an audio event of the game or of the map), wherever his camera is.",
                    soundParameters),
                playSoundHelp),
            helped(action("sound.play_for",
                          "Sound",
                          "Play a sound for a player",
                          "Play sound {0} for {1}",
                          "Only that player hears the sound; nothing for no player.",
                          soundForPlayerParameters),
                   playSoundForPlayerHelp),
            helped(action("sound.play_at",
                          "Sound",
                          "Play a sound at a position",
                          "Play sound {0} at {1}",
                          "The sound comes from the point: loud near it, quiet or silent far from it; nothing for no "
                          "position.",
                          soundAtParameters),
                   playSoundAtHelp),
            helped(action("music.play",
                          "Music",
                          "Play music",
                          "Play music {0}",
                          "The track plays instead of the background music until music.restore().",
                          musicParameters),
                   playMusicHelp),
            helped(action("music.restore",
                          "Music",
                          "Restore the background music",
                          "Restore the background music",
                          "The game's background music again after music.play.",
                          {}),
                   restoreMusicHelp),
            helped(action("camera.move_to",
                          "Camera",
                          "Move a player's camera",
                          "Move the camera of {0} to {1} in {2} seconds (ease in {3}, ease out {4})",
                          "The player's camera glides to the point in that many seconds, as EA's camera move.",
                          cameraMoveParameters),
                   moveCameraHelp),
            helped(event("player.did_gain_level",
                         "Player",
                         "A player did gain a level",
                         "A player did gain a level",
                         "Player::setRankLevel: the general's experience reached the next level; one level at a time.",
                         {},
                         Responses::player),
                   playerDidGainLevelHelp),
            helped(computedBy(response(call("event.player",
                                            "Event response",
                                            "Triggering player",
                                            "Triggering player",
                                            "The player of the event being handled (player.did_gain_level).",
                                            {},
                                            ValueType::player),
                                       Responses::player),
                              Builtin::eventPlayer),
                   playerDidGainLevelHelp),
            helped(call("player.level",
                        "Player",
                        "Player's level",
                        "Level of {0}",
                        "The player's general's level (Player::getRankLevel), 1 at the start; 0 for no player.",
                        playerValueParameters,
                        ValueType::integer),
                   playerLevelHelp),
            helped(action("object.set_max_health",
                          "Object",
                          "Set an object's maximum health",
                          "Set the maximum health of {0} to {1}",
                          "Its health keeps its share of the maximum; its veterancy's bonus is added on top.",
                          setMaxHealthParameters),
                   objectSetMaxHealthHelp),
            helped(action("object.set_damage_bonus",
                          "Object",
                          "Set an object's damage bonus",
                          "Set the damage bonus of {0} to {1} percent",
                          "Its weapons deal that many percent more damage, beside the bonus of its veterancy.",
                          setDamageBonusParameters),
                   objectSetDamageBonusHelp),
            helped(action("player.add_money",
                          "Player",
                          "Give a player money",
                          "Give {0} {1} money",
                          "Money for the player as EA's PLAYER_GIVE_MONEY: a negative amount takes it away, down to 0.",
                          addMoneyParameters),
                   playerAddMoneyHelp),
            helped(call("player.money",
                        "Player",
                        "Player's money",
                        "Money of {0}",
                        "The money the player has (Money::countMoney); 0 for no player.",
                        playerValueParameters,
                        ValueType::integer),
                   playerMoneyHelp),
            helped(
                action(
                    "player.set_cash_bounty",
                    "Player",
                    "Set a player's cash bounty",
                    "Set the cash bounty of {0} to {1} percent",
                    "Each enemy the player's objects kill pays him that share of its cost, as the GLA's Cash Bounty.",
                    setCashBountyParameters),
                playerSetCashBountyHelp),
            helped(event("object.did_buy_item",
                         "Object",
                         "An object did buy an item",
                         "An object did buy an item",
                         "A hero got an item his player bought at a shop (MSG_PURCHASE_ITEM): the money is paid.",
                         {},
                         Responses::object),
                   objectDidBuyItemHelp),
            helped(
                call("object.item_charges",
                     "Object",
                     "Object's charges of an item",
                     "Charges of {1} of {0}",
                     "The charges left of the item in the object's inventory; 1 for a permanent item it owns, 0 when "
                     "it has none.",
                     itemChargesParameters,
                     ValueType::integer),
                objectItemChargesHelp),
            helped(action("player.take_inventory",
                          "Player",
                          "Player takes an object's items",
                          "{0} takes the items of {1}",
                          "The player keeps the object's items (a dead hero's), with their charges and cooldowns.",
                          playerInventoryParameters),
                   playerTakeInventoryHelp),
            helped(action("player.give_inventory",
                          "Player",
                          "Player gives his items to an object",
                          "{0} gives his items to {1}",
                          "The items the player keeps go to the object (the new hero), each into its slot.",
                          playerInventoryParameters),
                   playerGiveInventoryHelp),
            helped(
                action(
                    "object.select",
                    "Object",
                    "Select an object",
                    "Select {0}",
                    "The object's player has it selected, alone, as EA's OBJECT_FORCE_SELECT; nothing when it is gone.",
                    objectParameters),
                objectSelectHelp),
        };

        constexpr std::array<ValueType, 1> depositKeyValueTypes{ValueType::objectType};

        constexpr std::array<PredefinedVariableEntry, 1> predefinedVariableEntries{
            PredefinedVariableEntry{.name = "DepositAmount",
                                    .category = "Oil derricks",
                                    .displayName = "Deposit amount",
                                    .hint = "What an object of the type pays per payout, before upgrade boosts; one "
                                            "value for every player.",
                                    .valueType = ValueType::integer,
                                    .keyValueTypes = depositKeyValueTypes,
                                    .range = depositAmounts},
        };

        constexpr FunctionTable builtInTable{functionEntries, predefinedVariableEntries};
    }

    std::span<const FunctionEntry> FunctionTable::functions() const {
        return this->functionEntries;
    }

    std::span<const PredefinedVariableEntry> FunctionTable::predefinedVariables() const {
        return this->predefinedVariableEntries;
    }

    const FunctionEntry& FunctionTable::at(FunctionId functionId) const {
        if (functionId >= this->functionEntries.size()) {
            throw std::out_of_range("no function with id " + std::to_string(functionId));
        }
        return this->functionEntries[functionId];  // std::span has no at() before C++26; checked above
    }

    std::optional<FunctionId> FunctionTable::findFunction(std::string_view id) const {
        const auto found = std::find_if(this->functionEntries.begin(),
                                        this->functionEntries.end(),
                                        [id](const FunctionEntry& functionEntry) {
                                            return functionEntry.id == id;
                                        });
        if (found == this->functionEntries.end()) {
            return std::nullopt;
        }
        return static_cast<FunctionId>(found - this->functionEntries.begin());
    }

    const PredefinedVariableEntry* FunctionTable::findPredefinedVariable(std::string_view name) const {
        const auto found = std::find_if(this->predefinedVariableEntries.begin(),
                                        this->predefinedVariableEntries.end(),
                                        [name](const PredefinedVariableEntry& predefinedVariableEntry) {
                                            return predefinedVariableEntry.name == name;
                                        });
        if (found == this->predefinedVariableEntries.end()) {
            return nullptr;
        }
        return &*found;
    }

    const PredefinedVariableEntry& FunctionTable::predefinedVariableAt(std::size_t predefinedVariableIndex) const {
        if (predefinedVariableIndex >= this->predefinedVariableEntries.size()) {
            throw std::out_of_range("no predefined variable with index " + std::to_string(predefinedVariableIndex));
        }
        return this->predefinedVariableEntries[predefinedVariableIndex];  // no at() before C++26; checked above
    }

    const FunctionTable& builtInFunctionTable() {
        return builtInTable;
    }
}
