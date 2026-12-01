#include "digest_sink.h"

namespace end_map {

    void DigestSink::add(std::string_view bytes) {
        this->engineCrc.add(bytes);
        this->sha256.add(bytes);
        this->size += bytes.size();
    }

    ContentDigest DigestSink::finish() {
        ContentDigest contentDigest;
        contentDigest.crc = this->engineCrc.value();
        contentDigest.size = this->size;
        contentDigest.sha256 = this->sha256.finish();
        return contentDigest;
    }
}
