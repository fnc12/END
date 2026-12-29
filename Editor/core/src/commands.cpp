#include "commands.h"

#include "command_argument_codec.h"
#include "map_audio/map_audio_command_parser.h"
#include "map_file_format.h"
#include "new_map/new_map_command_parser.h"
#include "overloaded.h"
#include "polygons/polygon_trigger_command_parser.h"
#include "slot_rules/slot_rules_command_parser.h"
#include "triggers/trigger_command_parser.h"
#include "heights/height_command_parser.h"
#include "passability/passability_command_parser.h"
#include "textures/texture_command_parser.h"
#include "water/water_command_parser.h"

#include <array>
#include <charconv>
#include <cmath>

// libc++ before LLVM 20's runtime (macOS before 26; the editor runs on macOS 14) has no floating-point
// std::from_chars: parseNumber reads with the C locale's strtod_l there.
#if defined(_LIBCPP_VERSION) && !_LIBCPP_AVAILABILITY_HAS_FROM_CHARS_FLOATING_POINT
#define END_EDITOR_NO_FLOATING_FROM_CHARS 1
#include <cerrno>
#include <cstdlib>
#include <string>
#include <xlocale.h>
#endif

namespace end_editor::commands {

    namespace {
        using Parsed = std::variant<Command, Error>;

        Parsed edit(Edit value) {
            return Command{std::move(value)};
        }
        Parsed play(PlaySetting value) {
            return Command{std::move(value)};
        }
        Parsed fail(const char* code) {
            return Error{code, {}};
        }
        Parsed fail(const char* code, std::string note) {
            return Error{code, std::move(note)};
        }
        // The map editor's errors: the code and a note naming the command.
        Parsed missing(std::string_view name) {
            return fail("error:missing_argument", std::string(name) + ": missing argument");
        }
        Parsed notANumber(std::string_view name) {
            return fail("error:bad_argument", std::string(name) + ": not a number");
        }

        // A leading '+' is read like the C locale's stream does; std::from_chars takes only '-'.
        std::string_view withoutPlus(std::string_view text) {
            if (text.size() > 1 && text.front() == '+' && text[1] != '-' && text[1] != '+') {
                text.remove_prefix(1);
            }
            return text;
        }

        template<class Integer>
        std::optional<Integer> parseInteger(std::string_view text) {
            text = withoutPlus(text);
            Integer value = 0;
            const auto end = text.data() + text.size();
            const auto [last, error] = std::from_chars(text.data(), end, value);
            if (text.empty() || error != std::errc() || last != end) {
                return std::nullopt;
            }
            return value;
        }

        // Both empty (the cursor is off the map: nullopt) or two numbers. False when malformed.
        bool parsePoint(std::string_view x, std::string_view y, std::optional<Point>& point) {
            if (x.empty() && y.empty()) {
                point.reset();
                return true;
            }
            const auto px = parseNumber(x), py = parseNumber(y);
            if (!px || !py) {
                return false;
            }
            point = Point{float(*px), float(*py)};
            return true;
        }

        // "1,5,3": object ids (positive); empty parts are skipped, "" is none. False when malformed.
        bool parseIds(std::string_view text, Ids& ids) {
            std::size_t start = 0;
            while (start <= text.size()) {
                auto comma = text.find(',', start);
                if (comma == std::string_view::npos) {
                    comma = text.size();
                }
                if (comma > start) {
                    const auto id = parseInteger<std::int64_t>(text.substr(start, comma - start));
                    if (!id || *id <= 0) {
                        return false;
                    }
                    ids.push_back(*id);
                }
                start = comma + 1;
            }
            return true;
        }

        bool parseModifiers(std::string_view text, Modifiers& modifiers) {
            std::size_t start = 0;
            while (start <= text.size()) {
                auto comma = text.find(',', start);
                if (comma == std::string_view::npos) {
                    comma = text.size();
                }
                const auto key = text.substr(start, comma - start);
                if (key == "shift") {
                    modifiers.shift = true;
                } else if (key == "alt") {
                    modifiers.alt = true;
                } else if (key == "cmd") {
                    modifiers.cmd = true;
                } else if (!key.empty()) {
                    return false;
                }
                start = comma + 1;
            }
            return true;
        }

        Parsed badIds(std::string_view name) {
            return fail("error:bad_argument", std::string(name) + ": not a list of object ids");
        }

        // "<key>\t<bool|int|real|string|unicode>\t<value>": a Dict value (selection.property,
        // map.world_info.set).
        std::variant<DictValue, Error> parseDictValue(std::string_view name, const CommandArguments& arguments) {
            if (arguments.size() < 3 || arguments[0].empty()) {
                return std::get<Error>(missing(name));
            }
            const auto type = arguments[1], text = arguments[2];
            DictValue value{std::string(arguments[0]), {}};
            bool valid = true;
            if (type == "bool") {
                valid = text == "true" || text == "false" || text == "1" || text == "0";
                value.data = text == "true" || text == "1";
            } else if (type == "int") {
                const auto number = parseInteger<std::int32_t>(text);
                valid = number.has_value();
                value.data = number.value_or(0);
            } else if (type == "real") {
                const auto number = parseNumber(text);
                valid = number.has_value();
                value.data = float(number.value_or(0));
            } else if (type == "string") {
                value.data = AsciiText{std::string(text)};
            } else if (type == "unicode") {
                value.data = UnicodeText{std::string(text)};
            } else {
                return Error{"error:bad_argument", std::string(name) + ": unknown type " + std::string(type)};
            }
            if (!valid) {
                return Error{"error:bad_argument",
                             value.key + ": \"" + std::string(text) + "\" is not a " +
                                 (type == "bool" ? "yes/no value" : "number")};
            }
            return value;
        }

        Parsed parseProperty(std::string_view name, const CommandArguments& arguments) {
            auto parsed = parseDictValue(name, arguments);
            if (auto* error = std::get_if<Error>(&parsed)) {
                return std::move(*error);
            }
            return edit(SetProperty{std::get<DictValue>(std::move(parsed))});
        }

        // "map.world_info.set\t<key>\t<type>\t<value>", "map.world_info.unset\t<key>".
        Parsed parseWorldInfo(std::string_view name, const CommandArguments& arguments) {
            if (name == "map.world_info.unset") {
                if (arguments[0].empty()) {
                    return missing(name);
                }
                return edit(UnsetWorldInfo{std::string(arguments[0])});
            }
            auto parsed = parseDictValue(name, arguments);
            if (auto* error = std::get_if<Error>(&parsed)) {
                return std::move(*error);
            }
            return edit(SetWorldInfo{std::get<DictValue>(std::move(parsed))});
        }

        Parsed parsePlaySetting(std::string_view name, const CommandArguments& arguments) {
            const auto argument = arguments[0];
            if (name == "play.app") {
                return play(SetPlayApp{std::string(argument)});
            }
            if (name == "play.faction") {
                if (argument.empty()) {
                    return fail("error:missing_argument", "play.faction: missing argument");
                }
                return play(SetPlayFaction{std::string(argument)});
            }
            if (name == "play.color") {
                if (argument.empty()) {
                    return fail("error:missing_argument", "play.color: missing argument");
                }
                return play(SetPlayColor{std::string(argument)});
            }
            if (name == "play.ai" || name == "play.start") {
                const auto number = parseInteger<int>(argument);
                if (!number || *number < 0 || *number > 7) {
                    return fail("error:bad_argument", std::string(name) + ": a whole number from 0 to 7");
                }
                return name == "play.ai" ? play(SetPlayAiCount{*number}) : play(SetPlayStart{*number});
            }
            if (name == "play.difficulty") {
                if (argument != "easy" && argument != "medium" && argument != "hard") {
                    return fail("error:bad_argument", "play.difficulty: easy, medium or hard");
                }
                return play(SetPlayDifficulty{std::string(argument)});
            }
            if (name == "play.stop") {
                return play(StopPlay{});
            }
            return fail("error:unknown_command");
        }

        Parsed parseSaveAs(const CommandArguments& arguments) {
            const auto name = arguments[0];
            if (name.find_first_not_of(" .") == std::string_view::npos) {
                return fail("error:missing_argument", "Type a name for the map");
            }
            if (name.find_first_of("/\\:") != std::string_view::npos) {
                return fail("error:bad_argument", "A map name cannot have / \\ or : in it");
            }
            if (!arguments[1].empty() && arguments[1] != "replace") {
                return fail("error:bad_argument", "map.save_as: the second argument is \"replace\" or nothing");
            }
            return Command{SaveMapAs{std::string(name), arguments[1] == "replace"}};
        }

        // The editor's commands: map.*, edit.*, placement.*, selection.*, waypoint.link, note.clear, view.side.
        Parsed parseEdit(std::string_view name, const CommandArguments& arguments) {
            std::optional<Point> at;
            if (name == "map.place") {
                if (arguments.size() < 5 || arguments[0].empty()) {
                    return missing(name);
                }
                const auto x = parseNumber(arguments[1]), y = parseNumber(arguments[2]),
                           angle = parseNumber(arguments[3]);
                if (!x || !y || !angle) {
                    return notANumber(name);
                }
                return edit(PlaceObject{std::string(arguments[0]),
                                        float(*x),
                                        float(*y),
                                        float(*angle),
                                        std::string(arguments[4])});
            }
            if (name == "map.move" || name == "map.rotate" || name == "map.delete") {
                // The id, then as many numbers as the edit takes.
                const std::size_t numbers = name == "map.move" ? 2 : name == "map.rotate" ? 1 : 0;
                if (arguments.size() < numbers + 1 || arguments[0].empty()) {
                    return missing(name);
                }
                const auto id = parseInteger<std::int64_t>(arguments[0]);
                const auto first = parseNumber(arguments[1]), second = parseNumber(arguments[2]);
                if (!id || (numbers > 0 && !first) || (numbers > 1 && !second)) {
                    return notANumber(name);
                }
                if (name == "map.move") {
                    return edit(MoveObject{*id, float(*first), float(*second)});
                }
                if (name == "map.rotate") {
                    return edit(RotateObject{*id, float(*first)});
                }
                return edit(DeleteObject{*id});
            }
            if (name == "map.undo") {
                return edit(Undo{});
            }
            if (name == "map.redo") {
                return edit(Redo{});
            }
            if (name == "map.press") {
                Press press;
                if (!parsePoint(arguments[0], arguments[1], press.at)) {
                    return notANumber(name);
                }
                if (!parseModifiers(arguments[2], press.modifiers)) {
                    return fail("error:bad_argument",
                                std::string(name) + ": unknown modifier in \"" + std::string(arguments[2]) + "\"");
                }
                if (!parseIds(arguments[3], press.hits)) {
                    return badIds(name);
                }
                if (!arguments[4].empty()) {
                    const auto radius = parseNumber(arguments[4]);
                    if (!radius || *radius < 0) {
                        return fail("error:bad_argument", std::string(name) + ": the pick radius is a number from 0");
                    }
                    press.pickRadius = float(*radius);
                }
                return edit(std::move(press));
            }
            if (name == "map.drag") {
                if (!parsePoint(arguments[0], arguments[1], at)) {
                    return notANumber(name);
                }
                return edit(Drag{at});
            }
            if (name == "map.release") {
                Release release;
                if (!parseIds(arguments[0], release.band)) {
                    return badIds(name);
                }
                return edit(std::move(release));
            }
            if (name == "map.click_right") {
                RightClick click;
                if (!parsePoint(arguments[0], arguments[1], click.at)) {
                    return notANumber(name);
                }
                if (!parseIds(arguments[2], click.hits)) {
                    return badIds(name);
                }
                if (!arguments[3].empty()) {
                    const auto radius = parseNumber(arguments[3]);
                    if (!radius || *radius < 0) {
                        return fail("error:bad_argument", std::string(name) + ": the pick radius is a number from 0");
                    }
                    click.pickRadius = float(*radius);
                }
                return edit(std::move(click));
            }
            if (name == "edit.delete") {
                return edit(DeleteSelection{});
            }
            if (name == "edit.copy") {
                return edit(Copy{});
            }
            if (name == "edit.paste") {
                if (!parsePoint(arguments[0], arguments[1], at)) {
                    return notANumber(name);
                }
                return edit(Paste{at});
            }
            if (name == "edit.duplicate") {
                return edit(Duplicate{});
            }
            if (name == "edit.cancel") {
                return edit(Cancel{});
            }
            if (name == "edit.select_all") {
                return edit(SelectAll{});
            }
            if (name == "placement.object") {
                return edit(UseObjectTool{});
            }
            if (name == "placement.waypoint") {
                return edit(UseWaypointTool{});
            }
            if (name == "placement.road" || name == "placement.bridge") {
                return edit(UseRoadTool{name == "placement.bridge", std::string(arguments[0])});
            }
            if (name == "placement.pick") {
                return edit(ShowPicker{});
            }
            if (name == "placement.cancel") {
                return edit(CancelPlacement{});
            }
            if (name == "note.clear") {
                return edit(ClearNote{});
            }
            if (name == "selection.set") {
                SetSelection selection;
                if (!parseIds(arguments[0], selection.ids)) {
                    return badIds(name);
                }
                return edit(std::move(selection));
            }
            if (name == "waypoint.link") {
                return edit(LinkWaypoints{});
            }
            if (name == "view.side") {
                return edit(ShowSide{std::string(arguments[0])});
            }
            if (name == "selection.property") {
                return parseProperty(name, arguments);
            }
            // One text argument the command needs.
            if (name == "placement.template" || name == "placement.owner" || name == "selection.owner" ||
                name == "selection.unset") {
                if (arguments[0].empty()) {
                    return missing(name);
                }
                std::string text(arguments[0]);
                if (name == "placement.template") {
                    return edit(ChooseTemplate{std::move(text)});
                }
                if (name == "placement.owner") {
                    return edit(SetPlacementOwner{std::move(text)});
                }
                if (name == "selection.owner") {
                    return edit(SetOwner{std::move(text)});
                }
                return edit(UnsetProperty{std::move(text)});
            }
            // One number argument the command needs.
            if (name == "edit.rotate" || name == "placement.angle" || name == "selection.height" ||
                name == "selection.angle") {
                if (arguments[0].empty()) {
                    return missing(name);
                }
                const auto number = parseNumber(arguments[0]);
                if (!number) {
                    return notANumber(name);
                }
                const double value = *number;
                if (name == "edit.rotate") {
                    return edit(RotateSelection{value});
                }
                if (name == "placement.angle") {
                    return edit(SetPlacementAngle{value});
                }
                if (name == "selection.height") {
                    return edit(SetHeight{float(value)});
                }
                return edit(SetAngle{value});
            }
            return fail("error:unknown_command");
        }

        Parsed layer(LayerEdit value) {
            return Command{std::move(value)};
        }

        // "map.str.set\t<label>\t<text>", "map.str.delete\t<label>": the map's string file. The text is
        // the rest of the command (tabs too).
        Parsed parseMapString(std::string_view name, const CommandArguments& arguments) {
            if (arguments[0].empty()) {
                return missing(name);
            }
            if (name == "map.str.set") {
                if (arguments.size() < 2) {
                    return missing(name);
                }
                return layer(SetMapString{std::string(arguments[0]), arguments.rest(1)});
            }
            return layer(DeleteMapString{std::string(arguments[0])});
        }

        // "mapobj.*": the open map's own objects.
        Parsed parseLayerEdit(std::string_view name, const CommandArguments& arguments) {
            const auto object = std::string(arguments[0]);
            if (object.empty()) {
                return missing(name);
            }
            const auto slotNumber = [](std::string_view text) -> std::optional<int> {
                const auto slot = parseInteger<int>(text);
                if (!slot || *slot < 1 || *slot > 18) {
                    return std::nullopt;
                }
                return slot;
            };
            const auto badSlot = [&] {
                return fail("error:bad_argument", std::string(name) + ": a command set slot is 1 to 18");
            };
            if (name == "mapobj.copy") {
                if (arguments[1].empty()) {
                    return missing(name);
                }
                return layer(CopyObject{object, std::string(arguments[1])});
            }
            if (name == "mapobj.override") {
                return layer(OverrideObject{object});
            }
            if (name == "mapobj.delete") {
                return layer(RemoveObject{object});
            }
            if (name == "mapobj.revert") {
                return layer(RevertObject{object});
            }
            if (name == "mapobj.set") {
                const auto field = arguments[1];
                const auto text = arguments[2];
                if (field.empty() || arguments.size() < 3) {
                    return missing(name);
                }
                if (field == "display_name") {
                    return layer(SetDisplayName{object, std::string(text)});
                }
                if (field == "armor") {
                    if (text.empty()) {
                        return missing(name);
                    }
                    return layer(SetArmor{object, std::string(text)});
                }
                const auto number = parseNumber(text);
                if (!number) {
                    return notANumber(name);
                }
                if (field == "scale") {
                    if (*number <= 0) {
                        return fail("error:bad_argument", "Scale is a number above 0");
                    }
                    return layer(SetScale{object, float(*number)});
                }
                if (field == "build_cost") {
                    const auto cost = parseInteger<int>(text);
                    if (!cost || *cost < 0 || *cost > 65535) {
                        return fail("error:bad_argument", "BuildCost is a whole number from 0 to 65535");
                    }
                    return layer(SetBuildCost{object, *cost});
                }
                if (field == "build_time") {
                    if (*number < 0) {
                        return fail("error:bad_argument", "BuildTime is 0 seconds or more");
                    }
                    return layer(SetBuildTime{object, float(*number)});
                }
                if (field == "max_health") {
                    if (*number <= 0) {
                        return fail("error:bad_argument", "Health is a number above 0");
                    }
                    return layer(SetMaxHealth{object, float(*number)});
                }
                return fail("error:bad_argument", std::string(name) + ": unknown field " + std::string(field));
            }
            if (name == "mapobj.cameo") {
                SetCameo cameo{object};
                std::array<float*, 3> numbers{&cameo.yaw, &cameo.pitch, &cameo.zoom};
                for (std::size_t i = 0; i < numbers.size(); ++i) {
                    if (arguments.size() <= i + 1 || arguments[i + 1].empty()) {
                        break;
                    }
                    const auto value = parseNumber(arguments[i + 1]);
                    if (!value) {
                        return notANumber(name);
                    }
                    *numbers.at(i) = float(*value);
                }
                if (!(cameo.zoom > 0)) {
                    return fail("error:bad_argument", "Zoom is a number above 0");
                }
                if (arguments.size() > 4 && !arguments[4].empty()) {
                    cameo.background = std::string(arguments[4]);
                    if (cameo.background != "Water" && cameo.background != "Ground" && cameo.background != "None") {
                        return fail("error:bad_argument", "Background is Water, Ground or None");
                    }
                }
                return layer(std::move(cameo));
            }
            if (name == "mapobj.tint") {
                if (arguments.size() < 4) {
                    return missing(name);
                }
                SetTint tint{object, {}};
                for (std::size_t i = 0; i < 3; ++i) {
                    const auto value = parseNumber(arguments[i + 1]);
                    if (!value) {
                        return notANumber(name);
                    }
                    if (*value < 0) {
                        return fail("error:bad_argument", "A color multiplier is 0 or more");
                    }
                    tint.tint[i] = float(*value);
                }
                return layer(std::move(tint));
            }
            if (name == "mapobj.damage") {
                if (arguments.size() < 3) {
                    return missing(name);
                }
                const auto slot = arguments[1];
                const int index = slot == "PRIMARY" ? 0 : slot == "SECONDARY" ? 1 : slot == "TERTIARY" ? 2 : -1;
                if (index < 0) {
                    return fail("error:bad_argument", "The weapon slot is PRIMARY, SECONDARY or TERTIARY");
                }
                const auto damage = parseNumber(arguments[2]);
                if (!damage) {
                    return notANumber(name);
                }
                if (*damage < 0) {
                    return fail("error:bad_argument", "Damage is 0 or more");
                }
                return layer(SetWeaponDamage{object, index, float(*damage)});
            }
            if (name == "mapobj.button") {
                const auto slot = slotNumber(arguments[1]);
                if (!slot) {
                    return badSlot();
                }
                return layer(SetButton{object, *slot, std::string(arguments[2])});
            }
            if (name == "mapobj.swap") {
                const auto first = slotNumber(arguments[1]), second = slotNumber(arguments[2]);
                if (!first || !second) {
                    return badSlot();
                }
                return layer(SwapButtons{object, *first, *second});
            }
            if (name == "mapobj.ability" || name == "mapobj.build") {
                const bool ability = name == "mapobj.ability";
                const std::size_t slotArgument = ability ? 3 : 2;
                if (arguments[1].empty() || (ability && arguments[2].empty())) {
                    return missing(name);
                }
                int slot = 0;
                if (!arguments[slotArgument].empty()) {
                    const auto number = slotNumber(arguments[slotArgument]);
                    if (!number) {
                        return badSlot();
                    }
                    slot = *number;
                }
                if (ability) {
                    return layer(CopyAbility{object, std::string(arguments[1]), std::string(arguments[2]), slot});
                }
                return layer(AddBuildButton{object, std::string(arguments[1]), slot});
            }
            if (name == "mapobj.train" || name == "mapobj.add") {
                if (arguments[1].empty()) {
                    return missing(name);
                }
                if (name == "mapobj.train") {
                    return layer(TrainUnit{object, std::string(arguments[1])});
                }
                return layer(AddButton{object, std::string(arguments[1])});
            }
            return fail("error:unknown_command");
        }

        bool startsWith(std::string_view text, std::string_view prefix) {
            return text.substr(0, prefix.size()) == prefix;
        }
    }

#if END_EDITOR_NO_FLOATING_FROM_CHARS
    namespace {
        // The form std::from_chars reads in its general format: an optional '-', digits with at most one '.' (one
        // digit at least), an optional exponent. No spaces, no hexadecimal, no inf or nan.
        bool isDecimalNumber(std::string_view text) {
            std::size_t position = 0;
            const auto digits = [&text, &position]() {
                const auto start = position;
                while (position < text.size() && text[position] >= '0' && text[position] <= '9') {
                    ++position;
                }
                return position - start;
            };
            if (position < text.size() && text[position] == '-') {
                ++position;
            }
            auto mantissaDigits = digits();
            if (position < text.size() && text[position] == '.') {
                ++position;
                mantissaDigits += digits();
            }
            if (mantissaDigits == 0) {
                return false;
            }
            if (position < text.size() && (text[position] == 'e' || text[position] == 'E')) {
                ++position;
                if (position < text.size() && (text[position] == '+' || text[position] == '-')) {
                    ++position;
                }
                if (digits() == 0) {
                    return false;
                }
            }
            return position == text.size();
        }
    }
#endif

    std::optional<double> parseNumber(std::string_view text) {
        text = withoutPlus(text);
#if END_EDITOR_NO_FLOATING_FROM_CHARS
        if (!isDecimalNumber(text)) {
            return std::nullopt;
        }
        static const locale_t cLocale = newlocale(LC_ALL_MASK, "C", nullptr);
        const std::string copy(text);
        char* last = nullptr;
        errno = 0;
        const double value = strtod_l(copy.c_str(), &last, cLocale);
        if (errno == ERANGE || last != copy.c_str() + copy.size() || !std::isfinite(value)) {
            return std::nullopt;
        }
#else
        double value = 0;
        const auto end = text.data() + text.size();
        const auto [last, error] = std::from_chars(text.data(), end, value);
        if (text.empty() || error != std::errc() || last != end || !std::isfinite(value)) {
            return std::nullopt;
        }
#endif
        return value;
    }

    bool needsMap(const Edit& edit) {
        return std::visit(Overloaded{[](const UseObjectTool&) {
                                         return false;
                                     },
                                     [](const PolygonTriggerEdit& polygonTriggerEdit) {
                                         // The layer and the tool work without a map, like the placement tool.
                                         return !std::holds_alternative<ShowPolygonTriggers>(polygonTriggerEdit) &&
                                                !std::holds_alternative<UsePolygonTriggerTool>(polygonTriggerEdit);
                                     },
                                     [](const WaterEdit& waterEdit) {
                                         // The water tool and its settings too.
                                         return !std::holds_alternative<UseWaterTool>(waterEdit) &&
                                                !std::holds_alternative<ChooseWaterToolMode>(waterEdit) &&
                                                !std::holds_alternative<SetWaterToolHeight>(waterEdit);
                                     },
                                     [](const HeightEdit& heightEdit) {
                                         // The height tools and their settings too; the shape commands need one.
                                         return std::holds_alternative<ShapeHeight>(heightEdit) ||
                                                std::holds_alternative<ShapeSmooth>(heightEdit) ||
                                                std::holds_alternative<RampTerrain>(heightEdit) ||
                                                std::holds_alternative<GridHeights>(heightEdit);
                                     },
                                     [](const TextureEdit& textureEdit) {
                                         // The texture tools and the texture to paint with too.
                                         return !std::holds_alternative<UseTextureTool>(textureEdit) &&
                                                !std::holds_alternative<SetTexture>(textureEdit);
                                     },
                                     [](const PassabilityEdit& passabilityEdit) {
                                         // The tool, its mode and the overlay too; the shape command needs one.
                                         return std::holds_alternative<PaintPassability>(passabilityEdit);
                                     },
                                     [](const ChooseTemplate&) {
                                         return false;
                                     },
                                     [](const UseWaypointTool&) {
                                         return false;
                                     },
                                     [](const UseRoadTool&) {
                                         return false;
                                     },
                                     [](const SetPlacementOwner&) {
                                         return false;
                                     },
                                     [](const SetPlacementAngle&) {
                                         return false;
                                     },
                                     [](const ShowPicker&) {
                                         return false;
                                     },
                                     [](const CancelPlacement&) {
                                         return false;
                                     },
                                     [](const ClearNote&) {
                                         return false;
                                     },
                                     [](const ShowSide&) {
                                         // The view's filter, like the polygon triggers' layer.
                                         return false;
                                     },
                                     [](const auto&) {
                                         return true;
                                     }},
                          edit);
    }

    std::variant<Command, Error> parse(std::string_view text) {
        // One line: a line break inside an argument is written \n (CommandArgumentCodec).
        if (text.find_first_of("\r\n") != std::string_view::npos) {
            return fail("error:bad_argument",
                        "A command is one line: write a line break in an argument as \\n (a tab as \\t, a "
                        "backslash as \\\\)");
        }
        const auto tab = text.find('\t');
        const auto name = text.substr(0, tab);
        CommandArguments arguments;
        if (tab != std::string_view::npos) {
            auto decoded = CommandArgumentCodec().decode(text.substr(tab + 1));
            if (auto* error = std::get_if<Error>(&decoded)) {
                return std::move(*error);
            }
            arguments = std::get<CommandArguments>(std::move(decoded));
        }

        if (name == "game.open") {
            if (arguments[0].empty()) {
                return fail("error:missing_argument");
            }
            std::optional<std::string> base;
            if (!arguments[1].empty()) {
                base.emplace(arguments[1]);
            }
            return Command{OpenGame{std::string(arguments[0]), std::move(base)}};
        }
        if (name == "model.open") {
            if (arguments[0].empty()) {
                return fail("error:missing_argument");
            }
            return Command{OpenModel{std::string(arguments[0]), std::string(arguments[1]), std::string(arguments[2])}};
        }
        if (name == "model.animation") {
            return Command{PlayAnimation{std::string(arguments[0])}};
        }
        if (name == "map.open") {
            if (arguments[0].empty()) {
                return fail("error:missing_argument");
            }
            return Command{OpenMap{std::string(arguments[0])}};
        }
        if (name == "maps.user") {
            return Command{SetUserMaps{std::string(arguments[0])}};
        }
        if (name == "end.game") {
            return Command{SetEndGame{std::string(arguments[0])}};
        }
        if (name == "map.save") {
            if (arguments[0].empty()) {
                return fail("error:missing_argument");
            }
            // Save writes an END map, like .doc becomes .docx: an EA .map is read, never written.
            if (mapFileFormatOf(std::filesystem::path(std::string(arguments[0]))) != MapFileFormat::end) {
                return fail("error:bad_argument",
                            "map.save writes an END map: the file name ends in .endmap (an EA .map is only "
                            "opened, never written)");
            }
            return Command{SaveMap{std::string(arguments[0])}};
        }
        if (name == "map.save_as") {
            return parseSaveAs(arguments);
        }
        if (name == "map.play") {
            return Command{PlayMap{}};
        }
        if (name == "play.read_log") {
            if (arguments[0].empty()) {
                return fail("error:missing_argument", "play.read_log: missing path");
            }
            return Command{ReadPlayLog{std::string(arguments[0])}};
        }
        if (startsWith(name, "play.")) {
            return parsePlaySetting(name, arguments);
        }
        if (name == "agent.start") {
            StartAgent start;
            if (!arguments[0].empty()) {
                const auto port = parseInteger<std::uint16_t>(arguments[0]);
                if (!port) {
                    return fail("error:bad_argument");
                }
                start.port = *port;
            }
            return Command{AgentControl{start}};
        }
        if (name == "agent.stop") {
            return Command{AgentControl{StopAgent{}}};
        }
        if (startsWith(name, "mapobj.")) {
            return parseLayerEdit(name, arguments);
        }
        if (name == "map.str.set" || name == "map.str.delete") {
            return parseMapString(name, arguments);
        }
        if (name == "scripts.import") {
            if (arguments[0].empty()) {
                return fail("error:missing_argument", "scripts.import: missing the script file (.scb)");
            }
            return edit(ImportScripts{std::string(arguments[0]), std::string(arguments[1])});
        }
        if (name == "map.ini.set") {
            // The whole file is one argument ("" empties it), the rest of the line like map.str.set's text.
            if (arguments.size() < 1) {
                return missing(name);
            }
            return layer(SetMapIni{arguments.rest(0)});
        }
        if (name == "map.world_info.set" || name == "map.world_info.unset") {
            return parseWorldInfo(name, arguments);
        }
        if (const PolygonTriggerCommandParser polygonTriggerCommandParser; polygonTriggerCommandParser.handles(name)) {
            auto parsed = polygonTriggerCommandParser.parse(name, arguments);
            if (auto* error = std::get_if<Error>(&parsed)) {
                return std::move(*error);
            }
            return edit(Edit{std::get<PolygonTriggerEdit>(std::move(parsed))});
        }
        if (const HeightCommandParser heightCommandParser; heightCommandParser.handles(name, arguments)) {
            auto parsed = heightCommandParser.parse(name, arguments);
            if (auto* error = std::get_if<Error>(&parsed)) {
                return std::move(*error);
            }
            return edit(Edit{std::get<HeightEdit>(std::move(parsed))});
        }
        if (const TextureCommandParser textureCommandParser; textureCommandParser.handles(name, arguments)) {
            auto parsed = textureCommandParser.parse(name, arguments);
            if (auto* error = std::get_if<Error>(&parsed)) {
                return std::move(*error);
            }
            return edit(Edit{std::get<TextureEdit>(std::move(parsed))});
        }
        if (const PassabilityCommandParser passabilityCommandParser;
            passabilityCommandParser.handles(name, arguments)) {
            auto parsed = passabilityCommandParser.parse(name, arguments);
            if (auto* error = std::get_if<Error>(&parsed)) {
                return std::move(*error);
            }
            return edit(Edit{std::get<PassabilityEdit>(std::move(parsed))});
        }
        if (const WaterCommandParser waterCommandParser; waterCommandParser.handles(name)) {
            auto parsed = waterCommandParser.parse(name, arguments);
            if (auto* error = std::get_if<Error>(&parsed)) {
                return std::move(*error);
            }
            return edit(Edit{std::get<WaterEdit>(std::move(parsed))});
        }
        if (const NewMapCommandParser newMapCommandParser; newMapCommandParser.handles(name)) {
            if (name == "map.new") {
                auto parsed = newMapCommandParser.parseNewMap(arguments);
                if (auto* error = std::get_if<Error>(&parsed)) {
                    return std::move(*error);
                }
                return Command{std::get<NewMap>(std::move(parsed))};
            }
            auto parsed = newMapCommandParser.parseStartPositionEdit(name, arguments);
            if (auto* error = std::get_if<Error>(&parsed)) {
                return std::move(*error);
            }
            return edit(Edit{std::get<StartPositionEdit>(std::move(parsed))});
        }
        if (startsWith(name, "triggers.")) {
            const TriggerCommandParser triggerCommandParser;
            auto parsed = triggerCommandParser.parse(name, arguments);
            if (auto* error = std::get_if<Error>(&parsed)) {
                return std::move(*error);
            }
            return Command{std::get<TriggerEdit>(std::move(parsed))};
        }
        if (const SlotRulesCommandParser slotRulesCommandParser; slotRulesCommandParser.handles(name)) {
            auto parsed = slotRulesCommandParser.parse(name, arguments);
            if (auto* error = std::get_if<Error>(&parsed)) {
                return std::move(*error);
            }
            return Command{std::get<SlotRulesEdit>(std::move(parsed))};
        }
        if (const MapAudioCommandParser mapAudioCommandParser; mapAudioCommandParser.handles(name)) {
            auto parsed = mapAudioCommandParser.parse(name, arguments);
            if (auto* error = std::get_if<Error>(&parsed)) {
                return std::move(*error);
            }
            return Command{std::get<MapAudioEdit>(std::move(parsed))};
        }
        if (startsWith(name, "map.") || startsWith(name, "edit.") || startsWith(name, "selection.") ||
            startsWith(name, "placement.") || name == "waypoint.link" || name == "note.clear" || name == "view.side") {
            return parseEdit(name, arguments);
        }
        return fail("error:unknown_command");
    }
}
