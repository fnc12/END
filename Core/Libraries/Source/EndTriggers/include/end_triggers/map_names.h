#pragma once

#include <string_view>

namespace etg {

    // The names of the map the triggers are for: its areas, object types and string labels. This
    // default knows nothing and accepts every name (a trigger set checked on its own); a map
    // overrides it.
    class MapNames {
      public:
        virtual ~MapNames() = default;

        virtual bool hasArea(std::string_view name) const;

        virtual bool hasObjectType(std::string_view name) const;

        virtual bool hasLabel(std::string_view label) const;
    };
}
