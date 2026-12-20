#include "minimum_end_version_column.h"

#include <algorithm>
#include <tuple>

namespace end_map {

    bool MinimumEndVersionColumn::isIn(ReadingStorage& storage) const {
        const auto columns = storage.pragma.table_xinfo("map_info");
        return std::any_of(columns.begin(), columns.end(), [](const sqlite_orm::table_xinfo& column) {
            return column.name == name;
        });
    }

    std::optional<std::string> MinimumEndVersionColumn::read(ReadingStorage& storage) const {
        using namespace sqlite_orm;
        if (!this->isIn(storage)) {
            return std::nullopt;
        }
        const auto rows =
            storage.select(columns(typeof_(&MapInfoRow::minimumEndVersion), &MapInfoRow::minimumEndVersion),
                           order_by(&MapInfoRow::id),
                           limit(1));
        if (rows.empty() || std::get<0>(rows.at(0)) != "text") {
            return std::nullopt;
        }
        std::string version = std::get<1>(rows.at(0));
        if (!this->isVersionText(version)) {
            return std::nullopt;
        }
        return version;
    }

    bool MinimumEndVersionColumn::isVersionText(std::string_view text) const {
        if (text.empty() || text.size() > maximumLength) {
            return false;
        }
        int numbers = 0;
        bool inNumber = false;
        for (const char character: text) {
            if (character >= '0' && character <= '9') {
                if (!inNumber) {
                    ++numbers;
                    inNumber = true;
                }
                continue;
            }
            if (character != '.' || !inNumber) {
                return false;
            }
            inNumber = false;
        }
        return inNumber && numbers == 3;
    }
}
