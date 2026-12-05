#pragma once

#include "agent/readers/catalog_reader.h"
#include "storage.h"

namespace end_editor::agent {

    // CatalogReader over the core's store, with sqlite_orm.
    class StoreCatalogReader : public CatalogReader {
      public:
        explicit StoreCatalogReader(Storage& storage);

        std::vector<MapEntry> maps(std::string_view search) const override;

        std::vector<TemplateEntry> templates(std::string_view search) const override;

        std::vector<TerrainTexture> terrainTextures(std::string_view search) const override;

        std::optional<TerrainTextureUsage> terrainTextureUsage() const override;

        std::optional<NewMapDefaults> newMapDefaults() const override;

      private:
        Storage& storage;
    };
}
