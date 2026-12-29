#pragma once

// The format version a map's content needs: the oldest END that can play it. A map
// that uses nothing newer stays version 1, the version every END reads, byte for byte as before; one that uses a
// newer feature is written as the version that brought it, so a build that does not know it refuses the file with
// ReadErrorKind::unsupportedVersion before anything else (the map lists show "needs a newer END", the game does not
// start it), instead of failing in the middle of a load. Versions:
// - 1: the first END map (0.1.0 to 0.1.5);
// - 2: the map's own W3D animation clips (map_files "art/w3d/<clip>.w3d") and ExtendModule in its map.ini or
//   solo.ini; first released in END 0.1.6;
// - 3: the map's slot rules and map rules (map_slots, map_rules); first released in END 0.1.7;
// - 4: a slot's starting money (map_slots.starting_money) and the map rule general_powers; first released in END
//   0.1.7 too;
// - 5: the map rule radar (the same tables as version 4: an older build refuses the rule it does not know); first
//   released in END 0.1.7 too;
// - 6: the map's own audio files (map_files "audio/sounds/<event>.wav", "audio/music/<event>.mp3", MapAudioFileName;
//   the same tables: an older build refuses the file names it does not know); first released in END 0.1.7 too.
// ContentChecker requires map_info.format_version to be exactly requiredVersion, so one content has one file.

#include "map_content.h"

#include <cstdint>
#include <string_view>

namespace end_map {

    class FormatVersionRule {
      public:
        // The first format version with the map's own animation clips and ExtendModule.
        static constexpr std::int64_t mapAnimationsVersion = 2;

        // The first format version with the tables map_slots and map_rules.
        static constexpr std::int64_t slotRulesVersion = 3;

        // The first format version with map_slots' starting_money and the map rule general_powers.
        static constexpr std::int64_t startingMoneyAndGeneralPowersVersion = 4;

        // The first format version with the map rule radar.
        static constexpr std::int64_t radarVersion = 5;

        // The first format version with the map's own audio files.
        static constexpr std::int64_t mapAudioVersion = 6;

        std::int64_t requiredVersion(const MapContent& mapContent) const;

        // Sets map_info's format_version to requiredVersion and its minimum_end_version to that version's release.
        void applyTo(MapContent& mapContent) const;

        // The first END release that reads a format version, as a file of that version
        // says it (map_info.minimum_end_version): "0.1.6" for version 2, "0.1.7" for versions 3 to 6; "" for version 1, whose files do not carry
        // it, and for a version this build does not know.
        std::string_view minimumEndVersion(std::int64_t formatVersion) const;

      private:
        // A slot with its own starting money, or the map rule general_powers.
        bool usesStartingMoneyOrGeneralPowers(const MapContent& mapContent) const;

        // The map rule radar, with either value.
        bool usesRadar(const MapContent& mapContent) const;

        bool hasAnimationFiles(const MapContent& mapContent) const;

        bool hasAudioFiles(const MapContent& mapContent) const;

        // An INI line whose first word is ExtendModule (case-insensitive, as the INI parser reads field names).
        bool usesExtendModule(std::string_view iniText) const;
    };
}
