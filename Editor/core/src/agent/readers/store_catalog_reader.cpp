#include "agent/readers/store_catalog_reader.h"

#include <string>

namespace end_editor::agent {

    StoreCatalogReader::StoreCatalogReader(Storage& storage) : storage(storage) {}

    std::vector<MapEntry> StoreCatalogReader::maps(std::string_view search) const {
        using namespace sqlite_orm;
        const auto pattern = "%" + std::string(search) + "%";  // LIKE: ASCII letters without case
        std::vector<MapEntry> mapEntries;
        for (auto& mapListRow: this->storage.iterate<MapListRow>(
                 where(like(&MapListRow::path, pattern) || like(&MapListRow::name, pattern)),
                 order_by(&MapListRow::path))) {
            mapEntries.push_back(
                MapEntry{std::move(mapListRow.path), std::move(mapListRow.name), std::move(mapListRow.source)});
        }
        return mapEntries;
    }

    std::vector<TemplateEntry> StoreCatalogReader::templates(std::string_view search) const {
        using namespace sqlite_orm;
        const auto pattern = "%" + std::string(search) + "%";
        std::vector<TemplateEntry> templateEntries;
        for (auto& objectRow:
             this->storage.iterate<ObjectRow>(where(like(&ObjectRow::name, pattern)), order_by(&ObjectRow::name))) {
            templateEntries.push_back(TemplateEntry{std::move(objectRow.name),
                                                    std::move(objectRow.side),
                                                    std::move(objectRow.kindOf),
                                                    std::move(objectRow.editorSorting),
                                                    std::move(objectRow.buildable),
                                                    std::move(objectRow.model)});
        }
        return templateEntries;
    }
}
