#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace end_model {

    // The game's files as a model reader sees them. Paths are lower case with '/' separators, the
    // way the game names them inside its archives ("art/w3d/avtank.w3d", "art/textures/avtank.dds").
    // The editor reads the archives itself (end_editor::GameFiles); the game reads them through its
    // own file system, so a mod's or a patch's file wins there as it does for the game's models.
    class ModelFiles {
      public:
        virtual ~ModelFiles() = default;

        virtual bool exists(std::string_view path) const = 0;

        virtual bool read(std::string_view path, std::string& out) const = 0;

        // The first `maxBytes` of a file (enough to tell what a W3D file holds).
        virtual bool readPrefix(std::string_view path, std::uint32_t maxBytes, std::string& out) const = 0;

        // Calls `visit` with every path under "art/w3d/" (stand-alone animation files are found this way).
        virtual void visitModelPaths(const std::function<void(std::string_view)>& visit) const = 0;
    };
}
