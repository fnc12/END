#include "end_links/map_site.h"

namespace end_links {

    MapSite::MapSite(std::string_view siteUrl) : siteUrl(siteUrl) {}

    std::string MapSite::pageUrl(const MapLink& mapLink) const {
        return this->siteUrl + "/map/" + mapLink.owner + "/" + mapLink.map + "/";
    }

    std::string MapSite::manifestUrl(const MapLink& mapLink) const {
        return this->pageUrl(mapLink) + "map.json";
    }

    std::string MapSite::fileUrl(const MapManifest& mapManifest) const {
        return this->siteUrl + "/map/" + mapManifest.owner + "/" + mapManifest.map + "/" + mapManifest.file;
    }

}
