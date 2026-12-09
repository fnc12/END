#pragma once

#include "end_links/map_link.h"
#include "end_links/map_manifest.h"

#include <string>
#include <string_view>

namespace end_links {

    // Where the site keeps a map: <site>/map/<owner>/<map>/ is its page, map.json and the file next to it.
    class MapSite {
      public:
        explicit MapSite(std::string_view siteUrl = "https://endrts.com");

        std::string pageUrl(const MapLink& mapLink) const;

        std::string manifestUrl(const MapLink& mapLink) const;

        std::string fileUrl(const MapManifest& mapManifest) const;

      private:
        std::string siteUrl;
    };

}
