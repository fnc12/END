#pragma once

#include "agent/model/map_entry.h"
#include "agent/model/new_map_defaults.h"
#include "agent/model/terrain_texture.h"
#include "agent/model/terrain_texture_usage.h"
#include "agent/model/template_entry.h"

#include <optional>
#include <string_view>
#include <vector>

namespace end_editor::agent {

    // Reads what the opened game lists: its maps, object templates and terrain textures, and the new map defaults.
    class CatalogReader {
      public:
        virtual ~CatalogReader() = default;

        // The maps whose path or name has `search` (ASCII letters without case), by path.
        virtual std::vector<MapEntry> maps(std::string_view search) const = 0;

        // The templates whose name has `search`, by name.
        virtual std::vector<TemplateEntry> templates(std::string_view search) const = 0;

        // The Terrain.ini types whose name or class has `search`, in Terrain.ini's order.
        virtual std::vector<TerrainTexture> terrainTextures(std::string_view search) const = 0;

        // How much of the engine's texture limits the open map takes; none without a map.
        virtual std::optional<TerrainTextureUsage> terrainTextureUsage() const = 0;

        // What map.new starts with and allows; none before a game is open.
        virtual std::optional<NewMapDefaults> newMapDefaults() const = 0;
    };
}
