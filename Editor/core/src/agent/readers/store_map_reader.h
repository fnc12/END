#pragma once

#include "agent/readers/map_reader.h"
#include "storage.h"

namespace end_editor::agent {

    // MapReader over the core's store, with sqlite_orm.
    class StoreMapReader : public MapReader {
      public:
        explicit StoreMapReader(Storage& storage);

        std::vector<MapObject> mapObjects(std::string_view templateName) const override;

        std::optional<MapObjectDetail> mapObjectDetail(std::int64_t id) const override;

        std::vector<std::int64_t> selection() const override;

        std::vector<Player> players() const override;

        Layer layer() const override;

      private:
        Storage& storage;
    };
}
