#pragma once

#include "agent/model/script_detail.h"
#include "agent/model/script_tree.h"

#include <cstdint>
#include <optional>
#include <string_view>

namespace end_editor::agent {

    // Reads the open map's scripts.
    class ScriptReader {
      public:
        virtual ~ScriptReader() = default;

        // The tree without the lines; with a `search`, only the scripts whose name, comments or
        // lines have it (and the groups that hold them).
        virtual ScriptTree scriptTree(std::string_view search) const = 0;

        // None when the map has no script or group with that id.
        virtual std::optional<ScriptDetail> scriptDetail(std::int64_t id) const = 0;
    };
}
