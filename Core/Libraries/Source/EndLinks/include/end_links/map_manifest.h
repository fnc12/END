#pragma once

#include <cstdint>
#include <string>

namespace end_links {

    // The site's description of a published map: https://endrts.com/map/<owner>/<map>/map.json
    // (website/build_site.py writes it). The game reads it to know whether its copy is current and
    // to check the file it downloads.
    struct MapManifest {
        std::string owner;

        std::string map;

        // "Straight to Hormuz".
        std::string title;

        // The map's version as the site shows it, e.g. "1.0".
        std::string version;

        // The file next to map.json, "hormuz.endmap".
        std::string file;

        // The folder and the file name in the player's Maps folder: Maps/<installName>/<installName>.endmap.
        std::string installName;

        std::uint64_t size = 0;

        // Lowercase hex.
        std::string sha256;

        bool operator==(const MapManifest&) const = default;
    };

}
