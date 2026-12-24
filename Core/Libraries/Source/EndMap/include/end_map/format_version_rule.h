#pragma once

// The format version a map's content needs: the oldest END that can play it. A map
// that uses nothing newer stays version 1, the version every END reads, byte for byte as before; one that uses a
// newer feature is written as the version that brought it, so a build that does not know it refuses the file with
// ReadErrorKind::unsupportedVersion before anything else (the map lists show "needs a newer END", the game does not
// start it), instead of failing in the middle of a load. Versions:
// - 1: the first END map (0.1.0 to 0.1.5);
// - 2: the map's own W3D animation clips (map_files "art/w3d/<clip>.w3d") and ExtendModule in its map.ini or
//   solo.ini; first released in END 0.1.6;
// - 3: the map's slot rules and map rules (map_slots, map_rules); first released in END 0.1.7.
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

        std::int64_t requiredVersion(const MapContent& mapContent) const;

        // Sets map_info's format_version to requiredVersion and its minimum_end_version to that version's release.
        void applyTo(MapContent& mapContent) const;

        // The first END release that reads a format version, as a file of that version
        // says it (map_info.minimum_end_version): "0.1.6" for version 2, "0.1.7" for version 3; "" for version 1, whose files do not carry
        // it, and for a version this build does not know.
        std::string_view minimumEndVersion(std::int64_t formatVersion) const;

      private:
        bool hasAnimationFiles(const MapContent& mapContent) const;

        // An INI line whose first word is ExtendModule (case-insensitive, as the INI parser reads field names).
        bool usesExtendModule(std::string_view iniText) const;
    };
}
