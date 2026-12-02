#pragma once

#include "agent/model/map_entry.h"
#include "agent/model/template_entry.h"

#include <string_view>
#include <vector>

namespace end_editor::agent {

    // Reads what the opened game lists: its maps and object templates.
    class CatalogReader {
      public:
        virtual ~CatalogReader() = default;

        // The maps whose path or name has `search` (ASCII letters without case), by path.
        virtual std::vector<MapEntry> maps(std::string_view search) const = 0;

        // The templates whose name has `search`, by name.
        virtual std::vector<TemplateEntry> templates(std::string_view search) const = 0;
    };
}
