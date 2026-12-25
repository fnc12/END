// TickRatePreference with a preference map made in the test: which key sets the skirmish tick rate and how its value
// is read. The owner's playtest of END 0.1.6: Zero Hour Reforged shares the user data folder and wrote GameSpeed = 100
// (its game speed in percent) into Skirmish.ini; read as the tick rate, the skirmish stepped at 100 Hz, 3.3 times the
// speed.
#include "Precompiled/PreRTS.h"  // first in every engine .cpp: the platform types the engine headers need

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Common/TickRatePreference.h"

#include <optional>
#include <string>
#include <string_view>

namespace {
    PreferenceMap makePreferenceMap(std::initializer_list<std::pair<std::string_view, std::string_view>> entries) {
        PreferenceMap preferenceMap;
        for (const auto& [key, value]: entries) {
            preferenceMap[AsciiString(std::string(key).c_str())] = AsciiString(std::string(value).c_str());
        }
        return preferenceMap;
    }
}

TEST_CASE("TickRatePreference", "[find]") {
    const TickRatePreference tickRatePreference;

    SECTION("GameSpeed (another game's percent) is not a tick rate") {
        const PreferenceMap preferenceMap = makePreferenceMap({{"GameSpeed", "100"}, {"FPS", "30"}});

        REQUIRE(tickRatePreference.find(preferenceMap) == std::nullopt);
    }

    SECTION("TickRate sets the tick rate") {
        const PreferenceMap preferenceMap = makePreferenceMap({{"TickRate", "60"}});

        REQUIRE(tickRatePreference.find(preferenceMap) == std::optional<Int>(60));
    }

    SECTION("TickRate wins over GameSpeed") {
        const PreferenceMap preferenceMap = makePreferenceMap({{"GameSpeed", "100"}, {"TickRate", "30"}});

        REQUIRE(tickRatePreference.find(preferenceMap) == std::optional<Int>(30));
    }

    SECTION("SkirmishTickRate sets the tick rate when TickRate is absent, also next to GameSpeed") {
        const bool withGameSpeed = GENERATE(false, true);
        PreferenceMap preferenceMap = makePreferenceMap({{"SkirmishTickRate", "45"}});
        if (withGameSpeed) {
            preferenceMap["GameSpeed"] = "100";
        }

        REQUIRE(tickRatePreference.find(preferenceMap) == std::optional<Int>(45));
    }

    SECTION("TickRate wins over SkirmishTickRate") {
        const PreferenceMap preferenceMap = makePreferenceMap({{"TickRate", "40"}, {"SkirmishTickRate", "45"}});

        REQUIRE(tickRatePreference.find(preferenceMap) == std::optional<Int>(40));
    }

    SECTION("no key: no tick rate") {
        const PreferenceMap preferenceMap = makePreferenceMap({{"FPS", "48"}});

        REQUIRE(tickRatePreference.find(preferenceMap) == std::nullopt);
    }

    SECTION("a value that is not a positive number: no tick rate") {
        const std::string_view value = GENERATE(std::string_view("0"), std::string_view("-5"), std::string_view("fast"));
        const PreferenceMap preferenceMap = makePreferenceMap({{"TickRate", value}});

        REQUIRE(tickRatePreference.find(preferenceMap) == std::nullopt);
    }

    SECTION("a value outside [5, 120] is clamped") {
        const auto [value, expectedTickRate] = GENERATE(std::pair<std::string_view, Int>{"2", 5},
                                                        std::pair<std::string_view, Int>{"500", 120});
        const PreferenceMap preferenceMap = makePreferenceMap({{"TickRate", value}});

        REQUIRE(tickRatePreference.find(preferenceMap) == std::optional<Int>(expectedTickRate));
    }
}
