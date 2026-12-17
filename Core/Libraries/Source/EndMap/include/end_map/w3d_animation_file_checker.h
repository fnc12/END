#pragma once

// END @feature fnc12 17/12/2026 What a map's animation clip (MapAssetFileName) must be, checked by ContentChecker: a
// map file comes from other players, and the game's W3D loader trusts its input. The file is one or more top level
// W3D chunks, each an animation (W3D_CHUNK_ANIMATION 0x200 or W3D_CHUNK_COMPRESSED_ANIMATION 0x280, the layout of
// Core/Libraries/Source/WWVegas/WW3D2/w3d_file.h) that starts with its header chunk (0x201 / 0x281) and whose sub
// chunks fill it exactly; the header's animation name is the clip name (case aside), because the engine finds
// "<skeleton>.<clip>" by loading <clip>.w3d and looking up the name the file gives. No mesh, hierarchy or other
// chunk: a map adds motions to the game's skeletons, not models.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace end_map {

    class W3dAnimationFileChecker {
      public:
        // The first rule the bytes break, or nothing.
        std::optional<std::string> check(std::string_view clipName, const std::vector<char>& bytes) const;

      private:
        // The chunk at offset: its type and the size of its data; false when the header does not fit before end or
        // its data runs past end.
        bool readChunkHeader(const std::vector<char>& bytes,
                             std::size_t offset,
                             std::size_t end,
                             std::uint32_t& type,
                             std::size_t& dataSize) const;

        std::uint32_t readUnsigned32(const std::vector<char>& bytes, std::size_t offset) const;
    };
}
