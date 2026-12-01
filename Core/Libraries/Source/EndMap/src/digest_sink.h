#pragma once

// Takes the canonical content stream once (CanonicalStream) and feeds the three digests of
// ContentDigest.

#include "end_map/content_digest.h"
#include "end_map/engine_crc.h"
#include "end_map/sha256.h"

#include <cstdint>
#include <string_view>

namespace end_map {

    class DigestSink {
      public:
        void add(std::string_view bytes);

        ContentDigest finish();

      private:
        EngineCrc engineCrc;

        Sha256 sha256;

        std::uint64_t size = 0;
    };
}
