#include "end_map/content_digester.h"

#include "canonical_stream.h"
#include "digest_sink.h"

namespace end_map {

    ContentDigest ContentDigester::digest(const MapContent& mapContent) const {
        DigestSink digestSink;
        const CanonicalStream canonicalStream;
        canonicalStream.write(mapContent, digestSink);
        return digestSink.finish();
    }
}
